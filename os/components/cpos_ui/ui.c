/* Launcher and the small set of OS screens (WiFi, system). */
#include "ui.h"
#include "app_ctx.h"
#include "esp_app_desc.h"
#include "esp_system.h"
#include "esp_log.h"
#include "hal.h"
#include "loader.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "theme.h"
#include "pet.h"
#define C_BG (cpos_theme()->bg)
#define C_HDR (cpos_theme()->panel)
#define C_ACC (cpos_theme()->acc)
#define C_TXT (cpos_theme()->txt)
#define C_DIM (cpos_theme()->dim)
#define C_OK (cpos_theme()->ok)
#define C_ERR (cpos_theme()->err)
#define C_SEL (cpos_theme()->sel)
#define C_BAR (cpos_theme()->bar)
#define C_BAR_INK (cpos_theme()->bar_ink)

static const char *TAG = "ui";
cpos_canvas_t *ui_cv;

void ui_present(void) { gfx_push(ui_cv, NULL, 0, 0, -1); }

/* the top bar: solid, filled with the user's accent colour, text in the ink that reads on it */
void ui_header(const char *title) {
    gfx_fill_rect(ui_cv, 0, 0, 240, 20, C_BAR);
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    gfx_set_text_datum(ui_cv, 4);
    gfx_set_text_color(ui_cv, C_BAR_INK, 0, 0);
    gfx_draw_string(ui_cv, title, 6, 10);
    char r[40];
    static const char *const chg_mark[] = {"", "+", "="}; /* + charging, = full */
    snprintf(r, sizeof(r), "%s %s%d%%", cpos_wifi_is_connected() ? "wifi" : "    ", chg_mark[hal_batt_charging() % 3], hal_batt_pct());
    gfx_set_text_datum(ui_cv, 6);
    gfx_draw_string(ui_cv, r, 236, 10);
}

void ui_status(const char *l1, const char *l2) {
    gfx_fill(ui_cv, C_BG);
    ui_header("CardputerOS");
    gfx_set_font(ui_cv, CPOS_FONT_DEJAVU18);
    gfx_set_text_datum(ui_cv, 5);
    gfx_set_text_color(ui_cv, C_TXT, 0, 0);
    gfx_draw_string(ui_cv, l1, 120, 62);
    if (l2) {
        gfx_set_font(ui_cv, CPOS_FONT_JP12);
        gfx_set_text_color(ui_cv, C_DIM, 0, 0);
        gfx_draw_string(ui_cv, l2, 120, 92);
    }
    ui_present();
}

void ui_progress(const char *title, const char *l2, int pct) {
    gfx_fill(ui_cv, C_BG);
    ui_header(title);
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    gfx_set_text_datum(ui_cv, 5);
    gfx_set_text_color(ui_cv, C_TXT, 0, 0);
    gfx_draw_string(ui_cv, l2, 120, 52);
    gfx_round_rect(ui_cv, 20, 70, 200, 14, 4, C_DIM, 0);
    if (pct > 0) gfx_round_rect(ui_cv, 22, 72, (196 * (pct > 100 ? 100 : pct)) / 100, 10, 3, C_ACC, 1);
    char b[8];
    snprintf(b, sizeof(b), "%d%%", pct);
    gfx_draw_string(ui_cv, b, 120, 102);
    ui_present();
}

static void wrap_text(const char *text, int x, int y, int w, int lh) {
    char line[64];
    const char *p = text;
    while (*p) {
        int n = 0;
        int last_space = -1;
        line[0] = 0;
        while (p[n] && p[n] != '\n') {
            if (p[n] == ' ') last_space = n;
            if (n >= (int)sizeof(line) - 2) break;
            memcpy(line, p, n + 1);
            line[n + 1] = 0;
            if (gfx_text_width(ui_cv, line) > w) {
                if (last_space > 0) n = last_space;
                break;
            }
            n++;
        }
        memcpy(line, p, n);
        line[n] = 0;
        gfx_draw_string(ui_cv, line, x, y);
        y += lh;
        p += n;
        while (*p == ' ' || *p == '\n') p++;
        if (y > 125) break;
    }
}

void ui_message(const char *title, const char *text) {
    gfx_fill(ui_cv, C_BG);
    ui_header(title);
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    gfx_set_text_datum(ui_cv, 0);
    gfx_set_text_color(ui_cv, C_TXT, 0, 0);
    wrap_text(text, 8, 30, 224, 15);
    gfx_set_text_color(ui_cv, C_DIM, 0, 0);
    gfx_draw_string(ui_cv, "press any key", 8, 118);
    ui_present();
    ui_key(-1);
}

int ui_confirm(const char *title, const char *text) {
    gfx_fill(ui_cv, C_BG);
    ui_header(title);
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    gfx_set_text_datum(ui_cv, 0);
    gfx_set_text_color(ui_cv, C_TXT, 0, 0);
    wrap_text(text, 8, 28, 224, 15);
    gfx_set_text_color(ui_cv, C_DIM, 0, 0);
    gfx_draw_string(ui_cv, "enter: yes     `: no", 8, 118);
    ui_present();
    for (;;) {
        int k = ui_key(-1);
        if (k == UI_ENTER) return 1;
        if (k == UI_BACK) return 0;
    }
}

int ui_menu(const char *title, ui_item_t *items, int n, int sel, const char *hint) {
    return ui_menu_ex(title, items, n, sel, hint, NULL, NULL);
}

/* like ui_menu, and a key listed in `extra` also returns the highlighted row, with the key in *key
   (*key is 0 when the row was chosen with Enter) */
int ui_menu_ex(const char *title, ui_item_t *items, int n, int sel, const char *hint, const char *extra, int *key) {
    const int rows = 6, rh = 17, top = 22;
    if (key) *key = 0;
    int first = 0;
    if (sel < 0 || sel >= n) sel = 0;
    for (;;) {
        if (sel < first) first = sel;
        if (sel >= first + rows) first = sel - rows + 1;
        gfx_fill(ui_cv, C_BG);
        ui_header(title);
        gfx_set_font(ui_cv, CPOS_FONT_JP12);
        for (int i = 0; i < rows && first + i < n; i++) {
            ui_item_t *it = &items[first + i];
            int y = top + i * rh;
            if (first + i == sel) {
                gfx_round_rect(ui_cv, 3, y, 234, rh - 1, 4, C_SEL, 1);
                gfx_fill_rect(ui_cv, 3, y + 3, 3, rh - 7, C_ACC);
            }
            gfx_set_text_datum(ui_cv, 4);
            gfx_set_text_color(ui_cv, it->color ? it->color : C_TXT, 0, 0);
            gfx_draw_string(ui_cv, it->left, 12, y + rh / 2);
            gfx_set_text_datum(ui_cv, 6);
            gfx_set_text_color(ui_cv, C_DIM, 0, 0);
            gfx_draw_string(ui_cv, it->right, 232, y + rh / 2);
        }
        if (n > rows) {
            int bh = 100 * rows / n;
            int by = top + (100 - bh) * first / (n - rows);
            gfx_fill_rect(ui_cv, 238, by, 2, bh, C_DIM);
        }
        if (hint) {
            gfx_set_text_datum(ui_cv, 0);
            gfx_set_text_color(ui_cv, C_DIM, 0, 0);
            gfx_draw_string(ui_cv, hint, 6, 121);
        }
        ui_present();
        int k = ui_key(-1);
        if (k == UI_UP && n) sel = (sel + n - 1) % n;
        else if (k == UI_DOWN && n) sel = (sel + 1) % n;
        else if (k == UI_ENTER && n) return sel;
        else if (k == UI_BACK) return -1;
        else if (extra && k > 0 && n && strchr(extra, k)) {
            if (key) *key = k;
            return sel;
        }
    }
}

/* ---- WiFi ------------------------------------------------------------------------------ */
/* tries a network; on success it is remembered (and becomes the current one) */
static int wifi_join(const char *ssid, const char *pass) {
    ui_status("Connecting...", ssid);
    if (cpos_wifi_connect(ssid, pass, 15000) != 0) return 0;
    cpos_wifi_save(ssid, pass);
    return 1;
}

/* asks for the password and joins; 1 = connected */
static int wifi_join_with_password(const char *ssid) {
    char pass[65] = "";
    if (!ui_input(ssid, pass, sizeof(pass), 0)) return 0;
    if (wifi_join(ssid, pass)) return 1;
    ui_message("WiFi", "Could not connect. Check the password.");
    return 0;
}

/* networks seen in a scan; the ones remembered join with their stored password. 1 = connected */
static int wifi_scan_screen(void) {
    ui_status("Scanning...", "WiFi networks");
    static cpos_scan_t aps[20];
    int n = cpos_wifi_scan_blocking(aps, 20);
    if (n <= 0) { ui_message("WiFi", "No networks found."); return 0; }
    static ui_item_t items[20];
    const ws_list_t *saved = cpos_wifi_saved();
    for (int i = 0; i < n; i++) {
        snprintf(items[i].left, sizeof(items[i].left), "%.30s", aps[i].ssid);
        snprintf(items[i].right, sizeof(items[i].right), "%s%d", ws_find(saved, aps[i].ssid) >= 0 ? "saved " : aps[i].open ? "open " : "", aps[i].rssi);
        items[i].color = 0;
    }
    int s = ui_menu("WiFi networks", items, n, 0, "enter: connect   `: back");
    if (s < 0) return 0;
    int k = ws_find(cpos_wifi_saved(), aps[s].ssid);
    if (k >= 0) {
        char pass[65];
        strlcpy(pass, cpos_wifi_saved()->e[k].pass, sizeof(pass));
        if (wifi_join(aps[s].ssid, pass)) { ui_message("WiFi", "Connected."); return 1; }
        if (!ui_confirm("WiFi", "Could not connect with the saved password. Enter it again?")) return 0;
        if (!wifi_join_with_password(aps[s].ssid)) return 0;
        ui_message("WiFi", "Connected. The password was updated.");
        return 1;
    }
    if (aps[s].open) {
        if (!wifi_join(aps[s].ssid, "")) { ui_message("WiFi", "Could not connect."); return 0; }
    } else if (!wifi_join_with_password(aps[s].ssid)) {
        return 0;
    }
    ui_message("WiFi", "Connected. The network is saved.");
    return 1;
}

/* remembered networks, most recent first; enter joins, d forgets. 1 = connected */
static int wifi_saved_screen(void) {
    static ui_item_t items[WS_MAX];
    int order[WS_MAX];
    int sel = 0;
    for (;;) {
        const ws_list_t *l = cpos_wifi_saved();
        if (!l->n) { ui_message("WiFi", "No saved networks."); return 0; }
        ws_order(l, order);
        for (int i = 0; i < l->n; i++) {
            const ws_entry_t *e = &l->e[order[i]];
            snprintf(items[i].left, sizeof(items[i].left), "%.30s", e->ssid);
            if (e->has_bssid) snprintf(items[i].right, sizeof(items[i].right), "%02x:%02x:%02x", e->bssid[3], e->bssid[4], e->bssid[5]);
            else items[i].right[0] = 0;
            items[i].color = (cpos_wifi_is_connected() && !strcmp(cpos_wifi_current_ssid(), e->ssid)) ? C_OK : 0;
        }
        int key = 0;
        int s = ui_menu_ex("Saved networks", items, l->n, sel, "enter: connect  d: forget  `: back", "d", &key);
        if (s < 0) return 0;
        sel = s;
        char ssid[33], pass[65];
        strlcpy(ssid, l->e[order[s]].ssid, sizeof(ssid));
        strlcpy(pass, l->e[order[s]].pass, sizeof(pass));
        if (key == 'd') {
            if (ui_confirm("Forget network", ssid)) { cpos_wifi_forget(ssid); sel = 0; }
            continue;
        }
        if (wifi_join(ssid, pass)) { ui_message("WiFi", "Connected."); return 1; }
        if (ui_confirm("WiFi", "Could not connect. Enter the password again?") && wifi_join_with_password(ssid)) {
            ui_message("WiFi", "Connected. The password was updated.");
            return 1;
        }
    }
}

static void wifi_screen(void) {
    ui_wait_background_net();
    for (;;) {
        const ws_list_t *l = cpos_wifi_saved();
        if (!l->n) { wifi_scan_screen(); return; }
        static ui_item_t top[2];
        snprintf(top[0].left, sizeof(top[0].left), "Saved networks");
        snprintf(top[0].right, sizeof(top[0].right), "%d", l->n);
        snprintf(top[1].left, sizeof(top[1].left), "Scan for networks");
        top[1].right[0] = 0;
        top[0].color = top[1].color = 0;
        int s = ui_menu("WiFi", top, 2, 0, "enter: select   `: back");
        if (s < 0) return;
        if ((s == 0 ? wifi_saved_screen() : wifi_scan_screen())) return;
    }
}

/* ---- apps ----------------------------------------------------------------------------- */
typedef struct { char path[96]; char name[24]; char ver[12]; int ok; uint8_t *icon; } app_entry_t;
static app_entry_t s_apps[40];
static int s_napps;

static int cmp_app(const void *a, const void *b) { return strcasecmp(((const app_entry_t *)a)->name, ((const app_entry_t *)b)->name); }

static void scan_apps(void) {
    for (int i = 0; i < s_napps; i++) { free(s_apps[i].icon); s_apps[i].icon = NULL; }
    s_napps = 0;
    mkdir("/sdcard/apps", 0777);
    DIR *d = opendir("/sdcard/apps");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && s_napps < 40) {
        size_t l = strlen(e->d_name);
        if (l < 5 || strcasecmp(e->d_name + l - 4, ".elf") != 0 || e->d_name[0] == '.') continue;
        app_entry_t *a = &s_apps[s_napps];
        a->icon = NULL;
        snprintf(a->path, sizeof(a->path), "/sdcard/apps/%.80s", e->d_name);
        cpos_app_header_t h;
        const char *err = NULL;
        if (cpos_read_header(a->path, &h, &err) == 0) {
            strlcpy(a->name, h.name, sizeof(a->name));
            strlcpy(a->ver, h.version, sizeof(a->ver));
            a->ok = 1;
            a->icon = malloc(CPOS_ICON_MAX);
            if (a->icon && cpos_read_icon(a->path, a->icon)) { free(a->icon); a->icon = NULL; }
        } else {
            strlcpy(a->name, e->d_name, sizeof(a->name));
            a->ver[0] = 0;
            a->ok = 0;
        }
        s_napps++;
    }
    closedir(d);
    qsort(s_apps, s_napps, sizeof(s_apps[0]), cmp_app);
}

static void release_canvas(void) {
    gfx_keep_spare(ui_cv);
    ui_cv = NULL;
}

static void run_app(const app_entry_t *a) {
    ui_status("Starting...", a->name);
    vTaskDelay(pdMS_TO_TICKS(60)); /* let the launch click finish */
    cpos_ui_audio_off();
    /* the launcher's own canvas is 64 KB: give it back while the app runs */
    cpos_before_app_start = release_canvas;
    const char *err = NULL;
    int rc = cpos_run_app(a->path, &err);
    cpos_before_app_start = NULL;
    if (!ui_cv) ui_cv = gfx_create(CPOS_SCREEN_W, CPOS_SCREEN_H, 16);
    cpos_net_background_connect(); /* the app may have had the radio off */
    if (rc < 0 && err) {
        char m[96];
        snprintf(m, sizeof(m), "%s: %s", a->name, err);
        ui_message("Could not start", m);
    } else if (rc != 0) {
        char m[96];
        snprintf(m, sizeof(m), "%s stopped with an error (%d)%s", a->name, rc, rc == -5 ? ": not enough memory" : "");
        ui_message("App stopped", m);
    }
}

int ui_run_intent(const char *path, const char *name, const char *args, char *value, size_t vmax, uint32_t timeout_ms) {
    cpos_ui_audio_off();
    cpos_before_app_start = release_canvas; /* the launcher's canvas is 64 KB: give it back while the app runs */
    int st = cpos_run_intent(path, name, args, value, vmax, timeout_ms);
    cpos_before_app_start = NULL;
    if (!ui_cv) ui_cv = gfx_create(CPOS_SCREEN_W, CPOS_SCREEN_H, 16);
    cpos_net_background_connect();
    return st;
}

/* Test pattern + live adjustment of the panel orientation and window offset. */
static void display_screen(void) {
    int flip, gx, gy;
    hal_display_get_orient(&flip, &gx, &gy);
    for (;;) {
        gfx_fill(ui_cv, C_BG);
        gfx_rect(ui_cv, 0, 0, 240, 135, C_ACC, 0);          /* the whole panel must show this frame */
        gfx_rect(ui_cv, 1, 1, 238, 133, C_TXT, 0);
        gfx_fill_rect(ui_cv, 2, 2, 12, 12, C_ERR);            /* top-left red, top-right green, ... */
        gfx_fill_rect(ui_cv, 226, 2, 12, 12, C_OK);
        gfx_fill_rect(ui_cv, 2, 121, 12, 12, gfx_rgb(80, 140, 255));
        gfx_fill_rect(ui_cv, 226, 121, 12, 12, 0xFFFF);
        gfx_set_font(ui_cv, CPOS_FONT_JP12);
        gfx_set_text_datum(ui_cv, 5);
        gfx_set_text_color(ui_cv, C_TXT, 0, 0);
        gfx_draw_string(ui_cv, "Display setup", 120, 28);
        char b[64];
        snprintf(b, sizeof(b), "flip %d   x %d   y %d", flip, gx, gy);
        gfx_draw_string(ui_cv, b, 120, 50);
        gfx_set_text_color(ui_cv, C_DIM, 0, 0);
        gfx_draw_string(ui_cv, "text readable, frame complete?", 120, 72);
        gfx_draw_string(ui_cv, "f: flip   ; . : y   , / : x", 120, 92);
        gfx_draw_string(ui_cv, "enter: save    `: cancel", 120, 108);
        ui_present();
        int k = ui_key(-1);
        if (k == 'f') flip = (flip + 1) & 3;
        else if (k == UI_UP) gy--;
        else if (k == UI_DOWN) gy++;
        else if (k == UI_LEFT) gx--;
        else if (k == UI_RIGHT) gx++;
        else if (k == UI_ENTER) { hal_display_set_orient(flip, gx, gy, 1); return; }
        else if (k == UI_BACK) { hal_display_get_orient(&flip, &gx, &gy); return; }
        hal_display_set_orient(flip, gx, gy, 0);
    }
}

static void sleep_labels(ui_item_t *after, ui_item_t *apps) {
    int m = cpos_sleep_min();
    if (m) snprintf(after->right, 24, "%d min", m);
    else snprintf(after->right, 24, "off");
    snprintf(apps->right, 24, "%s", cpos_sleep_in_apps() ? "on" : "off");
}

static void system_screen(void) {
    char latest[16] = "";
    const esp_app_desc_t *d = esp_app_get_description();
    ui_item_t it[18];
    int n = 0;
    snprintf(it[n].left, 48, "OS version"); snprintf(it[n].right, 24, "%.20s", d->version); it[n].color = 0; n++;
    snprintf(it[n].left, 48, "Free heap"); snprintf(it[n].right, 24, "%u KB", (unsigned)(esp_get_free_heap_size() / 1024)); it[n].color = 0; n++;
    snprintf(it[n].left, 48, "Battery"); { static const char *const cs[] = {"", " chg", " full"}; snprintf(it[n].right, 24, "%d mV (%d%%)%s", hal_batt_mv(), hal_batt_pct(), cs[hal_batt_charging() % 3]); } it[n].color = 0; n++;
    snprintf(it[n].left, 48, "App repo"); snprintf(it[n].right, 24, "%.22s", store_repo()); it[n].color = 0; n++;
    snprintf(it[n].left, 48, "Change app repo..."); it[n].right[0] = 0; it[n].color = C_ACC; n++;
    snprintf(it[n].left, 48, "Display setup..."); it[n].right[0] = 0; it[n].color = C_ACC; n++;
    int tz_item = n;
    snprintf(it[n].left, 48, "Time zone..."); snprintf(it[n].right, 24, "UTC%+d", cpos_time_offset()); it[n].color = C_ACC; n++;
    int sl_item = n;
    snprintf(it[n].left, 48, "Sleep after"); it[n].color = C_ACC; n++;
    int sa_item = n;
    snprintf(it[n].left, 48, "Sleep in apps"); it[n].color = C_ACC; n++;
    int sn_item = n;
    snprintf(it[n].left, 48, "Sleep now"); it[n].right[0] = 0; it[n].color = C_ACC; n++;
    int in_item = n;
    snprintf(it[n].left, 48, "Intents..."); it[n].right[0] = 0; it[n].color = C_ACC; n++;
    int ap_item = n;
    snprintf(it[n].left, 48, "Appearance..."); snprintf(it[n].right, 24, "%s %s", cpos_theme_name(cpos_theme()->theme), cpos_accent_name(cpos_theme()->accent)); it[n].color = C_ACC; n++;
    int pt_item = n;
    snprintf(it[n].left, 48, "PET..."); snprintf(it[n].right, 24, "Lv %d", pet_level(cpos_pet_data()->xp)); it[n].color = C_ACC; n++;
    int xp_item = n;
    snprintf(it[n].left, 48, "XIP lab..."); it[n].right[0] = 0; it[n].color = C_ACC; n++;
    snprintf(it[n].left, 48, "Reboot"); it[n].right[0] = 0; it[n].color = C_ACC; n++;
    sleep_labels(&it[sl_item], &it[sa_item]);
    int sel = 0;
    for (;;) {
        int s = ui_menu("System", it, n, sel, NULL);
        if (s >= 0) sel = s;
        if (s == 4) {
            char r[48];
            strlcpy(r, store_repo(), sizeof(r));
            if (ui_input("GitHub repo (owner/name)", r, sizeof(r), 0)) store_set_repo(r);
            snprintf(it[3].right, 24, "%.22s", store_repo());
        } else if (s == 5) {
            display_screen();
        } else if (s == tz_item) {
            char b[8];
            snprintf(b, sizeof(b), "%d", cpos_time_offset());
            if (ui_input("Hours from UTC (Argentina: -3)", b, sizeof(b), 0)) {
                int h = atoi(b);
                if (h >= -12 && h <= 14) cpos_time_set_offset(h);
            }
            snprintf(it[tz_item].right, 24, "UTC%+d", cpos_time_offset());
        } else if (s == sl_item) {
            cpos_sleep_set_min(sp_next(cpos_sleep_min()));
            sleep_labels(&it[sl_item], &it[sa_item]);
        } else if (s == sa_item) {
            cpos_sleep_set_in_apps(!cpos_sleep_in_apps());
            sleep_labels(&it[sl_item], &it[sa_item]);
        } else if (s == sn_item) {
            ui_status("Sleeping...", "press any key to wake");
            vTaskDelay(pdMS_TO_TICKS(600));
            cpos_sleep_now();
        } else if (s == in_item) {
            intents_screen();
        } else if (s == ap_item) {
            appearance_screen();
            snprintf(it[ap_item].right, 24, "%s %s", cpos_theme_name(cpos_theme()->theme), cpos_accent_name(cpos_theme()->accent));
            for (int i = 0; i < n; i++) if (it[i].color) it[i].color = C_ACC; /* items keep the colour they were made with */
        } else if (s == pt_item) {
            pet_screen();
            snprintf(it[pt_item].right, 24, "Lv %d", pet_level(cpos_pet_data()->xp));
        } else if (s == xp_item) {
            xip_screen();
        } else if (s == n - 1) {
            esp_restart();
        } else if (s < 0) break;
    }
    (void)latest;
}

/* a manual WiFi action waits for the boot/background connect to finish first */
void ui_wait_background_net(void) {
    if (!cpos_net_background_busy()) return;
    ui_status("Connecting...", "using the saved WiFi");
    while (cpos_net_background_busy()) vTaskDelay(pdMS_TO_TICKS(100));
}

/* Del on an app in the launcher: ask, then delete its .elf from the card (the app's own data folder stays) */
static void uninstall_app(const app_entry_t *a) {
    char m[120];
    snprintf(m, sizeof(m), "Delete %.24s from the card? Its saved data stays.", a->name[0] ? a->name : "this file");
    if (!ui_confirm("Uninstall", m)) return;
    if (unlink(a->path) != 0) {
        ui_message("Uninstall", "Could not delete the file. Is the card write-protected?");
        return;
    }
    ui_status("Uninstalled", a->name);
    vTaskDelay(pdMS_TO_TICKS(700));
}

void cpos_ui_run(void) {
    ui_cv = gfx_create(CPOS_SCREEN_W, CPOS_SCREEN_H, 16);
    cpos_time_set_offset(cpos_time_offset());
    cpos_net_background_connect();
    cpos_sleep_start();
    char crash[96];
    cpos_boot_check(crash, sizeof(crash));
    if (crash[0]) ui_message("Previous app", crash);

    int sel = 0;
    for (;;) {
        scan_apps();
        static launcher_item_t items[48];
        int n = 0;
        for (int i = 0; i < s_napps; i++, n++) {
            items[n] = (launcher_item_t){.kind = LI_APP, .color = launcher_color_for(s_apps[i].name)};
            snprintf(items[n].name, sizeof(items[n].name), "%s", s_apps[i].name);
            snprintf(items[n].sub, sizeof(items[n].sub), "%s%s", s_apps[i].ok ? "v" : "", s_apps[i].ok ? s_apps[i].ver : "invalid file");
            items[n].sub_color = s_apps[i].ok ? 0 : C_ERR;
            items[n].icon = s_apps[i].icon;
        }
        int apps_end = n;
        items[n++] = (launcher_item_t){LI_STORE, "App Store", "get and update apps", gfx_rgb(40, 110, 230), 0};
        items[n] = (launcher_item_t){LI_WIFI, "WiFi", "", gfx_rgb(20, 160, 200), 0};
        snprintf(items[n].sub, sizeof(items[n].sub), "%s", cpos_wifi_is_connected() ? "connected" : "not connected");
        items[n++].sub_color = cpos_wifi_is_connected() ? C_OK : 0;
        items[n++] = (launcher_item_t){LI_SYSTEM, "System", "settings and info", gfx_rgb(110, 90, 200), 0};
        if (!hal_sd_ready()) items[n++] = (launcher_item_t){LI_NOSD, "No SD card", "insert one and reboot", C_ERR, C_ERR};
        if (sel >= n) sel = 0;
        int del = 0;
        sel = ui_launcher_ex(items, n, sel, &del);
        if (del) {
            if (sel < apps_end) uninstall_app(&s_apps[sel]);
            continue;
        }
        if (sel < apps_end) run_app(&s_apps[sel]);
        else if (sel == apps_end) store_screen();
        else if (sel == apps_end + 1) wifi_screen();
        else if (sel == apps_end + 2) system_screen();
    }
}
