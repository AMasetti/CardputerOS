/*
 * XIP cache. See xip.h for the idea and docs/memory.md for the design.
 *
 * Flash layout of the region (everything after the last partition of the running table):
 *
 *   sector 0            region header ("CXRG"), written once after the region was found blank
 *   then, one after another, slots of   [ 4 KB header "CXIP" | code padded to 4 KB ]
 *
 * The header of a slot is written last, so a slot interrupted by a reset is simply not there. The
 * log is append only; when it is full everything is dropped (apps are converted again on their
 * next launch, from the .elf on the SD card), so there is no garbage collection to get wrong.
 *
 * The code of a slot is stored already relocated: every absolute address in it points either into
 * the code window (where the OS mapped the region) or into the data block the app will have. The
 * data block comes from the heap, so its address is not ours to choose: it is recorded in the
 * slot, and a launch whose block lands elsewhere simply uses the RAM loader (counted as "dmiss").
 */
#include "xip.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mmu_map.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "nvs.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *TAG = "xip";

#define SEC 4096u
#define MAGIC_SLOT 0x50495843u /* "CXIP" */
#define MAGIC_REGION 0x47525843u /* "CXRG" */
#define MAX_ENT 40
#define RB_N 170
#define CONV_BUDGET 8 /* conversions per boot, so a data address that keeps moving cannot wear the flash */

typedef struct {
    uint32_t magic, total, code_size, win, data_base, data_size, fsize, mtime, code_crc;
    char name[24], ver[12];
    uint32_t crc; /* of every field above */
} xhdr_t;

typedef struct {
    uint32_t magic, version, base, size, crc;
} rghdr_t;

typedef struct {
    xhdr_t h;
    uint32_t off;  /* slot offset inside the region */
    uint8_t streak; /* consecutive launches whose data block moved */
} xent_t;

static cpos_xip_info_t s_info;
static xent_t s_ent[MAX_ENT];
static int s_n;
static uint32_t s_tail;   /* offset of the next free slot */
static const uint8_t *s_win;
static int s_budget = CONV_BUDGET;

static uint32_t round_up(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }

static int xrd(FILE *f, long off, void *dst, size_t n) {
    if (fseek(f, off, SEEK_SET) != 0) return -1;
    return fread(dst, 1, n, f) == n ? 0 : -1;
}

/* ---- settings (NVS namespace "os") ------------------------------------------------------ */
static uint8_t nv_get8(const char *k, uint8_t def) {
    nvs_handle_t h;
    uint8_t v = def;
    if (nvs_open("os", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, k, &v);
        nvs_close(h);
    }
    return v;
}

static void nv_set8(const char *k, uint8_t v) {
    nvs_handle_t h;
    if (nvs_open("os", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, k, v);
        nvs_commit(h);
        nvs_close(h);
    }
}

#define BAD_MAX 120
static void bad_load(char *out) {
    out[0] = 0;
    nvs_handle_t h;
    size_t n = BAD_MAX;
    if (nvs_open("os", NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_str(h, "xipbad", out, &n) != ESP_OK) out[0] = 0;
        nvs_close(h);
    }
}

static bool bad_has(const char *name) {
    char b[BAD_MAX + 1];
    bad_load(b);
    size_t l = strlen(name);
    for (char *p = b; *p;) {
        char *e = strchr(p, ',');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (n == l && !strncmp(p, name, l)) return true;
        if (!e) break;
        p = e + 1;
    }
    return false;
}

static void bad_add(const char *name) {
    char b[BAD_MAX + 1];
    bad_load(b);
    if (bad_has(name) || strlen(b) + strlen(name) + 2 > BAD_MAX) return;
    if (b[0]) strlcat(b, ",", sizeof(b));
    strlcat(b, name, sizeof(b));
    nvs_handle_t h;
    if (nvs_open("os", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, "xipbad", b);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void bad_clear(void) {
    nvs_handle_t h;
    if (nvs_open("os", NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_key(h, "xipbad");
        nvs_commit(h);
        nvs_close(h);
    }
}

bool cpos_xip_enabled(void) { return s_info.region && nv_get8("xip", 1) == 1; }
void cpos_xip_set_enabled(bool on) { nv_set8("xip", on ? 1 : 0); }

/* ---- region ------------------------------------------------------------------------------ */
static uint32_t hdr_crc(const xhdr_t *h) { return esp_rom_crc32_le(0, (const uint8_t *)h, offsetof(xhdr_t, crc)); }

static void scan(void) {
    s_n = 0;
    s_info.used = 0;
    uint32_t off = SEC;
    while (off + 2 * SEC <= s_info.size && s_n < MAX_ENT) {
        xhdr_t h;
        if (esp_flash_read(NULL, &h, s_info.base + off, sizeof(h)) != ESP_OK) break;
        if (h.magic != MAGIC_SLOT || h.crc != hdr_crc(&h) || h.total < 2 * SEC || h.total % SEC || off + h.total > s_info.size) break;
        s_ent[s_n].h = h;
        s_ent[s_n].off = off;
        s_ent[s_n].streak = 0;
        s_n++;
        off += h.total;
    }
    s_tail = off;
    s_info.used = off;
    s_info.napps = s_n;
}

static bool region_blank(void) {
    uint8_t b[32];
    for (uint32_t o = 0; o < s_info.size; o += SEC) {
        if (esp_flash_read(NULL, b, s_info.base + o, sizeof(b)) != ESP_OK) return false;
        for (unsigned i = 0; i < sizeof(b); i++)
            if (b[i] != 0xFF) return false;
    }
    return true;
}

void cpos_xip_init(void) {
    memset(&s_info, 0, sizeof(s_info));
    s_info.why = "not initialised";
    uint32_t flash = 0;
    if (esp_flash_get_size(NULL, &flash) != ESP_OK || !flash) { s_info.why = "flash size unknown"; return; }
    uint32_t end = 0;
    for (esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, NULL); it; it = esp_partition_next(it)) {
        const esp_partition_t *p = esp_partition_get(it);
        if (p->address + p->size > end) end = p->address + p->size;
    }
    uint32_t base = round_up(end, 0x10000);
    if (base + 0x20000 > flash) { s_info.why = "no free flash"; return; }
    uint32_t size = (flash - base) & ~0xFFFFu;
    if (size > 0x200000) size = 0x200000;
    s_info.base = base;
    s_info.size = size;

    /* the region must be ours: our header, or blank flash that we then claim. Anything else is
     * somebody's data and stays untouched. */
    rghdr_t rg;
    bool ours = esp_flash_read(NULL, &rg, base, sizeof(rg)) == ESP_OK && rg.magic == MAGIC_REGION && rg.version == 1 && rg.base == base &&
                rg.crc == esp_rom_crc32_le(0, (const uint8_t *)&rg, offsetof(rghdr_t, crc));
    if (!ours) {
        if (!region_blank()) { s_info.why = "flash region in use"; ESP_LOGW(TAG, "flash 0x%x..0x%x holds other data, XIP off", (unsigned)base, (unsigned)(base + size)); return; }
        rg = (rghdr_t){MAGIC_REGION, 1, base, size, 0};
        rg.crc = esp_rom_crc32_le(0, (const uint8_t *)&rg, offsetof(rghdr_t, crc));
        if (esp_flash_erase_region(NULL, base, SEC) != ESP_OK || esp_flash_write(NULL, &rg, base, sizeof(rg)) != ESP_OK) { s_info.why = "cannot claim region"; return; }
    }

    void *win = NULL;
    esp_err_t e = esp_mmu_map(base, size, MMU_TARGET_FLASH0, MMU_MEM_CAP_EXEC | MMU_MEM_CAP_32BIT, 0, &win);
    if (e != ESP_OK || !win) { s_info.why = "mmu map failed"; ESP_LOGW(TAG, "esp_mmu_map: %s", esp_err_to_name(e)); return; }
    s_win = win;
    s_info.win = (uint32_t)win;
    scan();
    s_info.region = true;
    s_info.why = "ok";
    ESP_LOGI(TAG, "region 0x%x+0x%x mapped at %p, %d cached app(s), %u KB used", (unsigned)base, (unsigned)size, win, s_n, (unsigned)(s_info.used / 1024));
}

void cpos_xip_info(cpos_xip_info_t *out) { *out = s_info; }

static void wipe(void) {
    esp_flash_erase_region(NULL, s_info.base + SEC, SEC);
    s_n = 0;
    s_tail = SEC;
    s_info.used = SEC;
    s_info.napps = 0;
    s_info.wipes++;
    ESP_LOGW(TAG, "cache full: dropped");
}

void cpos_xip_clear(void) {
    if (s_info.region) wipe();
    bad_clear();
    nv_set8("xipfail", 0);
    nv_set8("xip", 1);
}

int cpos_xip_list(char *out, size_t n) {
    out[0] = 0;
    for (int i = 0; i < s_n; i++) {
        char l[64];
        snprintf(l, sizeof(l), "%.20s %s  %uK\n", s_ent[i].h.name, s_ent[i].h.ver, (unsigned)((s_ent[i].h.code_size + 1023) / 1024));
        strlcat(out, l, n);
    }
    char b[BAD_MAX + 1];
    bad_load(b);
    if (b[0]) {
        strlcat(out, "RAM only: ", n);
        strlcat(out, b, n);
        strlcat(out, "\n", n);
    }
    return s_n;
}

static xent_t *find(const char *name, const char *ver, uint32_t fsize, uint32_t mtime) {
    for (int i = s_n - 1; i >= 0; i--) {
        xhdr_t *h = &s_ent[i].h;
        if (!strncmp(h->name, name, sizeof(h->name)) && !strncmp(h->ver, ver, sizeof(h->ver)) && h->fsize == fsize && h->mtime == mtime) return &s_ent[i];
    }
    return NULL;
}

/* ---- building a slot --------------------------------------------------------------------- */
typedef struct {
    FILE *f;
    uint32_t off, size, pos, n, i;
    Elf32_Rela_t *buf;
} rela_t;

static int rela_peek(rela_t *r, Elf32_Rela_t *out) {
    if (r->i >= r->n) {
        if (r->pos >= r->size) return 0;
        uint32_t b = r->size - r->pos;
        if (b > RB_N * sizeof(Elf32_Rela_t)) b = RB_N * sizeof(Elf32_Rela_t);
        b -= b % sizeof(Elf32_Rela_t);
        if (!b) return 0;
        if (xrd(r->f, r->off + r->pos, r->buf, b)) return -1;
        r->pos += b;
        r->n = b / sizeof(Elf32_Rela_t);
        r->i = 0;
    }
    *out = r->buf[r->i];
    return 1;
}

/* the RELA section that applies to .text (the only one with relocations inside the code) */
static int text_rela(FILE *f, const Elf32_Ehdr_t *eh, Elf32_Shdr_t *rela, int *found) {
    Elf32_Shdr_t str;
    *found = 0;
    if (xrd(f, eh->e_shoff + eh->e_shstrndx * sizeof(str), &str, sizeof(str))) return -1;
    int text_idx = -1;
    for (int i = 0; i < eh->e_shnum; i++) {
        Elf32_Shdr_t sh;
        char nm[8];
        if (xrd(f, eh->e_shoff + i * sizeof(sh), &sh, sizeof(sh))) return -1;
        if (xrd(f, str.sh_offset + sh.sh_name, nm, sizeof(nm)) == 0 && memcmp(nm, ".text", 6) == 0) { text_idx = i; break; }
    }
    if (text_idx < 0) return -1;
    for (int i = 0; i < eh->e_shnum; i++) {
        Elf32_Shdr_t sh;
        if (xrd(f, eh->e_shoff + i * sizeof(sh), &sh, sizeof(sh))) return -1;
        if (sh.sh_type == SHT_RELA && (int)sh.sh_info == text_idx) {
            if (*found) return -1; /* more than one: not handled */
            *rela = sh;
            *found = 1;
        }
    }
    return 0;
}

static int build(FILE *f, const Elf32_Ehdr_t *eh, const Elf32_Phdr_t *code, const Elf32_Phdr_t *data, const char *name, const char *ver,
                 uint32_t fsize, uint32_t mtime, uint32_t D, uint32_t *code_addr) {
    uint32_t csz = round_up(code->p_memsz, 4), dsz = round_up(data->p_memsz, 4);
    uint32_t need = SEC + round_up(csz, SEC);
    if (s_tail + need + SEC > s_info.size) wipe();
    if (s_tail + need + SEC > s_info.size) { snprintf(s_info.last_err, sizeof(s_info.last_err), "too big"); return -1; }
    uint32_t slot = s_tail;
    uint32_t caddr = s_info.win + slot + SEC;

    Elf32_Shdr_t rs = {0};
    int have_rela = 0;
    if (text_rela(f, eh, &rs, &have_rela)) { snprintf(s_info.last_err, sizeof(s_info.last_err), "relocs"); return -1; }

    uint8_t *sec = heap_caps_malloc(SEC, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    Elf32_Rela_t *rb = malloc(RB_N * sizeof(Elf32_Rela_t));
    int rc = -1;
    const char *why = "ok";
    if (!sec || !rb) { why = "no memory"; goto out; }
    rela_t rl = {.f = f, .off = rs.sh_offset, .size = have_rela ? rs.sh_size : 0, .buf = rb};

    if (esp_flash_erase_region(NULL, s_info.base + slot, need + (slot + need + SEC <= s_info.size ? SEC : 0)) != ESP_OK) { why = "erase"; goto out; }

    uint32_t crc = 0, last = 0, nreloc = 0;
    for (uint32_t o = 0; o < csz; o += SEC) {
        memset(sec, 0, SEC);
        if (o < code->p_filesz) {
            uint32_t n = code->p_filesz - o < SEC ? code->p_filesz - o : SEC;
            if (xrd(f, code->p_offset + o, sec, n)) { why = "read"; goto out; }
        }
        for (;;) {
            Elf32_Rela_t r;
            int g = rela_peek(&rl, &r);
            if (g < 0) { why = "read relocs"; goto out; }
            if (g == 0) break;
            uint32_t w = r.r_offset;
            if ((r.r_info & 0xFF) != R_XTENSA_32 || w < code->p_vaddr || w + 4 > code->p_vaddr + code->p_memsz) { rl.i++; continue; }
            uint32_t co = w - code->p_vaddr;
            if ((co & 3) || co < last) { why = "relocs not sorted"; goto out; }
            last = co;
            if (co >= o + SEC) break; /* belongs to a later sector */
            uint32_t *p = (uint32_t *)(sec + (co - o));
            uint32_t v = *p;
            if (v >= code->p_vaddr && v < code->p_vaddr + code->p_memsz + 4) v = v - code->p_vaddr + caddr;
            else if (v >= data->p_vaddr && v < data->p_vaddr + data->p_memsz + 4) v = v - data->p_vaddr + D;
            *p = v;
            rl.i++;
            nreloc++;
        }
        crc = esp_rom_crc32_le(crc, sec, SEC);
        if (esp_flash_write(NULL, sec, s_info.base + slot + SEC + o, SEC) != ESP_OK) { why = "write"; goto out; }
    }
    /* read the code back and check it before the header makes the slot exist */
    uint32_t crc2 = 0;
    for (uint32_t o = 0; o < csz; o += SEC) {
        if (esp_flash_read(NULL, sec, s_info.base + slot + SEC + o, SEC) != ESP_OK) { why = "read back"; goto out; }
        crc2 = esp_rom_crc32_le(crc2, sec, SEC);
    }
    if (crc2 != crc) { why = "verify"; goto out; }

    xhdr_t h;
    memset(&h, 0, sizeof(h));
    h.magic = MAGIC_SLOT;
    h.total = need;
    h.code_size = csz;
    h.win = s_info.win;
    h.data_base = D;
    h.data_size = dsz;
    h.fsize = fsize;
    h.mtime = mtime;
    h.code_crc = crc;
    strlcpy(h.name, name, sizeof(h.name));
    strlcpy(h.ver, ver, sizeof(h.ver));
    h.crc = hdr_crc(&h);
    if (esp_flash_write(NULL, &h, s_info.base + slot, sizeof(h)) != ESP_OK) { why = "header"; goto out; }
    if (s_n < MAX_ENT) {
        s_ent[s_n].h = h;
        s_ent[s_n].off = slot;
        s_ent[s_n].streak = 0;
        s_n++;
    } else { wipe(); goto out; }
    s_tail = slot + need;
    s_info.used = s_tail;
    s_info.napps = s_n;
    s_info.convs++;
    *code_addr = caddr;
    ESP_LOGI(TAG, "%s %s -> flash 0x%x, code %uB, %u relocs, data at 0x%x", name, ver, (unsigned)(s_info.base + slot), (unsigned)csz, (unsigned)nreloc, (unsigned)D);
    rc = 0;
out:
    if (rc) {
        s_info.fails++;
        snprintf(s_info.last_err, sizeof(s_info.last_err), "%s", why);
        ESP_LOGW(TAG, "%s: convert failed: %s", name, why);
    }
    free(sec);
    free(rb);
    return rc;
}

/* find the slot for this app and data address, building it when needed. force: ignore the per-boot budget */
static int ensure(FILE *f, const Elf32_Ehdr_t *eh, const Elf32_Phdr_t *code, const Elf32_Phdr_t *data, const char *path, const char *name,
                  const char *ver, uint32_t D, bool force, uint32_t *code_addr) {
    struct stat st;
    if (stat(path, &st) != 0) return -1;
    uint32_t fsize = (uint32_t)st.st_size, mtime = (uint32_t)st.st_mtime;
    xent_t *e = find(name, ver, fsize, mtime);
    if (e && e->h.code_size == round_up(code->p_memsz, 4) && e->h.win == s_info.win) {
        if (e->h.data_base == D) {
            e->streak = 0;
            *code_addr = s_info.win + e->off + SEC;
            s_info.hits++;
            return 0;
        }
        s_info.dmiss++;
        if (!force && ++e->streak < 3) return -1; /* once or twice is noise; a third time rebuilds for the new address */
    } else {
        s_info.misses++;
    }
    if (!force) {
        if (s_budget <= 0) return -1;
        s_budget--;
    }
    return build(f, eh, code, data, name, ver, fsize, mtime, D, code_addr);
}

int cpos_xip_attach(FILE *f, const Elf32_Ehdr_t *eh, const Elf32_Phdr_t *code, const Elf32_Phdr_t *data, const char *path, void *data_base,
                    cpos_image_t *img) {
    if (!cpos_xip_enabled() || !data_base || !data->p_memsz) return -1;
    char name[24], ver[12];
    strlcpy(name, img->header.name, sizeof(name));
    strlcpy(ver, img->header.version, sizeof(ver));
    if (bad_has(name)) return -1;
    uint32_t ca = 0;
    if (ensure(f, eh, code, data, path, name, ver, (uint32_t)data_base, false, &ca)) return -1;
    img->xip = 1;
    img->code = (void *)ca;
    img->part[0] = (void *)ca;
    img->nparts = 1;
    img->part_off[0] = 0;
    img->part_off[1] = img->code_size;
    return 0;
}

int cpos_xip_convert_file(const char *path) {
    if (!s_info.region) return -1;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    Elf32_Ehdr_t eh;
    Elf32_Phdr_t ph[4], code = {0}, data = {0};
    int have_code = 0, have_data = 0, rc = -1;
    cpos_app_header_t hdr;
    void *D = NULL;
    if (xrd(f, 0, &eh, sizeof(eh)) || eh.e_phnum == 0 || eh.e_phnum > 4 || xrd(f, eh.e_phoff, ph, eh.e_phnum * sizeof(ph[0]))) goto out;
    for (int i = 0; i < eh.e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD) continue;
        if (ph[i].p_flags & PF_X) { code = ph[i]; have_code = 1; }
        else { data = ph[i]; have_data = 1; }
    }
    if (!have_code || !have_data) goto out;
    /* manifest: the section called .cpos_app */
    {
        Elf32_Shdr_t str, sh;
        if (xrd(f, eh.e_shoff + eh.e_shstrndx * sizeof(str), &str, sizeof(str))) goto out;
        int ok = 0;
        for (int i = 0; i < eh.e_shnum && !ok; i++) {
            char nm[16];
            if (xrd(f, eh.e_shoff + i * sizeof(sh), &sh, sizeof(sh))) goto out;
            if (xrd(f, str.sh_offset + sh.sh_name, nm, sizeof(nm))) continue;
            if (!strncmp(nm, ".cpos_app", 10) && sh.sh_size >= sizeof(hdr) && xrd(f, sh.sh_offset, &hdr, sizeof(hdr)) == 0) ok = 1;
        }
        if (!ok || hdr.magic != CPOS_APP_MAGIC) goto out;
    }
    D = heap_caps_calloc(1, round_up(data.p_memsz, 4), MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    if (!D) goto out;
    uint32_t ca;
    rc = ensure(f, &eh, &code, &data, path, hdr.name, hdr.version, (uint32_t)D, true, &ca);
out:
    if (D) heap_caps_free(D);
    fclose(f);
    return rc;
}

/* ---- runner bookkeeping ------------------------------------------------------------------ */
void cpos_xip_note_launch(const char *name, int xip, uint32_t free_heap, uint32_t ms, uint32_t code) {
    strlcpy(s_info.last_name, name, sizeof(s_info.last_name));
    s_info.last_mode = xip;
    s_info.last_free = free_heap;
    s_info.last_ms = ms;
    s_info.last_code = code;
}

void cpos_xip_note_crash(const char *name) {
    bad_add(name);
    uint8_t n = nv_get8("xipfail", 0) + 1;
    nv_set8("xipfail", n);
    if (n >= 2) { /* two apps in a row went down from flash: the mechanism itself does not work here */
        nv_set8("xip", 0);
        ESP_LOGW(TAG, "XIP switched off after %u crashes", n);
    }
}

void cpos_xip_note_ok(void) {
    if (nv_get8("xipfail", 0)) nv_set8("xipfail", 0);
}
