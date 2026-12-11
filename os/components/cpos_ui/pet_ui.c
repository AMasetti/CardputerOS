/*
 * System > PET: Blitz.exe, a little robot that levels up with what the apps do. The OS counts the events
 * (pet.c / pet_core.h); this screen shows the level, the counters, the chips and what the PET has to say.
 * Keys: Tab or / next page, , previous, ; . move in Chips, Space another phrase, Esc back.
 */
#include "ui.h"
#include "theme.h"
#include "pet.h"
#include "blitz.h"
#include "pet_sprite.h"
#include "esp_random.h"
#include "nvs.h"
#include <stdio.h>
#include <string.h>

enum { P_PET, P_STATS, P_CHIPS, P_COUNT };
static const char *const PAGE[P_COUNT] = {"PET", "PET  Stats", "PET  Chips"};

#define SX 156 /* portrait frame */
#define SY 22
#define LW 146 /* left column width */

static void draw_sprite(int x, int y) {
    for (int r = 0; r < PET_SPR_H; r++) {
        int c = 0;
        while (c < PET_SPR_W) {
            uint8_t v = PET_SPR[r * PET_SPR_W + c];
            int e = c + 1;
            while (e < PET_SPR_W && PET_SPR[r * PET_SPR_W + e] == v) e++;
            gfx_fill_rect(ui_cv, x + c * 2, y + r * 2, (e - c) * 2, 2, PET_SPR_PAL[v]);
            c = e;
        }
    }
}

/* word-wrapped text, up to max_lines lines of 12 px */
static void wrap(const char *s, int x, int y, int w, int max_lines, uint32_t col) {
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    gfx_set_text_datum(ui_cv, 4);
    gfx_set_text_color(ui_cv, col, 0, 0);
    char line[64] = "";
    int lines = 0;
    const char *p = s;
    while (*p && lines < max_lines) {
        const char *e = p;
        while (*e && *e != ' ') e++;
        char t[64];
        snprintf(t, sizeof t, "%s%s%.*s", line, line[0] ? " " : "", (int)(e - p), p);
        if (line[0] && gfx_text_width(ui_cv, t) > w) {
            gfx_draw_string(ui_cv, line, x, y + lines * 12);
            lines++;
            line[0] = 0;
            continue; /* the word goes on a fresh line */
        }
        strlcpy(line, t, sizeof line);
        p = *e ? e + 1 : e;
    }
    if (line[0] && lines < max_lines) gfx_draw_string(ui_cv, line, x, y + lines * 12);
}

static void get_view(int *level, uint32_t *in, uint32_t *span) {
    const pet_data *d = cpos_pet_data();
    int l = pet_level(d->xp);
    *level = l;
    *in = d->xp - pet_xp_at(l);
    *span = l < PET_MAX_LEVEL ? pet_xp_at(l + 1) - pet_xp_at(l) : 0;
}

static void draw(int page, int chip, const char *say) {
    const cpos_theme_t *t = cpos_theme();
    const pet_data *d = cpos_pet_data();
    int level;
    uint32_t xin, span;
    get_view(&level, &xin, &span);
    gfx_fill(ui_cv, t->bg);
    char title[32];
    snprintf(title, sizeof title, "%s  Lv %d", PAGE[page], level);
    ui_header(title);

    gfx_round_rect(ui_cv, SX, SY, PET_SPR_W * 2 + 4, PET_SPR_H * 2 + 4, 3, t->panel, 1);
    draw_sprite(SX + 2, SY + 2);
    gfx_round_rect(ui_cv, SX, SY, PET_SPR_W * 2 + 4, PET_SPR_H * 2 + 4, 3, t->acc, 0);
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    gfx_set_text_datum(ui_cv, 5);
    gfx_set_text_color(ui_cv, t->dim, 0, 0);
    gfx_draw_string(ui_cv, "Blitz.exe", SX + (PET_SPR_W * 2 + 4) / 2, SY + PET_SPR_H * 2 + 11);

    gfx_set_text_color(ui_cv, t->acc, 0, 0);
    gfx_draw_string(ui_cv, "enter: hablar", SX + (PET_SPR_W * 2 + 4) / 2, SY + PET_SPR_H * 2 + 28);
    if (page == P_PET) {
        gfx_set_font(ui_cv, CPOS_FONT_JP12);
        gfx_set_text_datum(ui_cv, 4);
        gfx_set_text_color(ui_cv, t->acc, 0, 0);
        gfx_draw_string(ui_cv, pet_title(level), 6, 29);
        char lv[16];
        snprintf(lv, sizeof lv, "Lv %d", level);
        gfx_set_font(ui_cv, CPOS_FONT_DEJAVU24);
        gfx_set_text_color(ui_cv, t->txt, 0, 0);
        gfx_draw_string(ui_cv, lv, 6, 49);
        gfx_round_rect(ui_cv, 4, 66, LW, 9, 2, t->panel, 1);
        gfx_round_rect(ui_cv, 4, 66, LW, 9, 2, t->edge, 0);
        int fill = span ? (int)((uint64_t)xin * (LW - 4) / span) : LW - 4;
        if (fill > 0) gfx_fill_rect(ui_cv, 6, 68, fill, 5, t->acc);
        char xp[32];
        if (span) snprintf(xp, sizeof xp, "%u / %u XP", (unsigned)xin, (unsigned)span);
        else snprintf(xp, sizeof xp, "NIVEL MAXIMO");
        gfx_set_font(ui_cv, CPOS_FONT_JP12);
        gfx_set_text_color(ui_cv, t->dim, 0, 0);
        gfx_draw_string(ui_cv, xp, 6, 84);
        gfx_round_rect(ui_cv, 4, 94, LW, 40, 5, t->panel, 1);
        gfx_round_rect(ui_cv, 4, 94, LW, 40, 5, t->edge, 0);
        wrap(say, 9, 102, LW - 10, 3, t->txt);
    } else if (page == P_STATS) {
        gfx_set_font(ui_cv, CPOS_FONT_JP12);
        for (int k = 0; k < PE_COUNT; k++) {
            int y = 30 + k * 12;
            gfx_set_text_datum(ui_cv, 4);
            gfx_set_text_color(ui_cv, t->dim, 0, 0);
            gfx_draw_string(ui_cv, pet_kind_name(k), 6, y);
            char n[16];
            snprintf(n, sizeof n, "%lu", (unsigned long)d->cnt[k]);
            gfx_set_text_datum(ui_cv, 6);
            gfx_set_text_color(ui_cv, t->txt, 0, 0);
            gfx_draw_string(ui_cv, n, 4 + LW, y);
        }
        char tot[40];
        snprintf(tot, sizeof tot, "XP %lu  Chips %d/%d", (unsigned long)d->xp, pet_chips_open(level, d->cnt), PET_CHIPS);
        gfx_set_text_datum(ui_cv, 4);
        gfx_set_text_color(ui_cv, t->acc, 0, 0);
        gfx_draw_string(ui_cv, tot, 6, 130);
    } else {
        const int vis = 5;
        int top = chip < vis ? 0 : chip - vis + 1;
        gfx_set_font(ui_cv, CPOS_FONT_JP12);
        for (int i = 0; i < vis && top + i < PET_CHIPS; i++) {
            int ci = top + i, y = 29 + i * 13;
            const pet_chip *c = pet_chip_at(ci);
            int open = pet_chip_open(c, level, d->cnt);
            if (ci == chip) {
                gfx_round_rect(ui_cv, 3, y - 7, LW + 2, 14, 3, t->sel, 1);
                gfx_fill_rect(ui_cv, 3, y - 5, 3, 10, t->acc);
            }
            gfx_set_text_datum(ui_cv, 4);
            gfx_set_text_color(ui_cv, open ? t->ok : t->dim, 0, 0);
            gfx_draw_string(ui_cv, open ? "[x]" : "[ ]", 10, y);
            gfx_set_text_color(ui_cv, open ? t->txt : t->dim, 0, 0);
            gfx_draw_string(ui_cv, c->name, 38, y);
        }
        const pet_chip *c = pet_chip_at(chip);
        int have = pet_chip_have(c, level, d->cnt);
        gfx_round_rect(ui_cv, 4, 98, LW, 36, 5, t->panel, 1);
        gfx_round_rect(ui_cv, 4, 98, LW, 36, 5, t->edge, 0);
        wrap(c->what, 9, 106, LW - 10, 2, t->txt);
        char pr[24];
        snprintf(pr, sizeof pr, "%d / %d", have > c->need ? c->need : have, c->need);
        gfx_set_text_datum(ui_cv, 4);
        gfx_set_text_color(ui_cv, pet_chip_open(c, level, d->cnt) ? t->ok : t->acc, 0, 0);
        gfx_draw_string(ui_cv, pr, 9, 125);
    }
    ui_present();
}

/* What grew since this screen was last opened decides the mood (saved in NVS "os": pet_seen, pet_lv). */
static pet_pick first_look(void) {
    const pet_data *d = cpos_pet_data();
    uint32_t seen[PE_COUNT] = {0}, delta[PE_COUNT];
    uint8_t lv_seen = 1;
    nvs_handle_t h;
    if (nvs_open("os", NVS_READWRITE, &h) == ESP_OK) {
        size_t n = sizeof seen;
        if (nvs_get_blob(h, "pet_seen", seen, &n) != ESP_OK || n != sizeof seen) memset(seen, 0, sizeof seen);
        nvs_get_u8(h, "pet_lv", &lv_seen);
        nvs_set_blob(h, "pet_seen", d->cnt, sizeof d->cnt);
        nvs_set_u8(h, "pet_lv", (uint8_t)pet_level(d->xp));
        nvs_commit(h);
        nvs_close(h);
    }
    for (int k = 0; k < PE_COUNT; k++) delta[k] = d->cnt[k] > seen[k] ? d->cnt[k] - seen[k] : 0;
    return pet_mood(pet_level(d->xp) > lv_seen, delta);
}

void pet_screen(void) {
    pet_pick pick = first_look();
    uint32_t rnd = esp_random();
    const char *say = pet_phrase(pick, rnd);
    int page = P_PET, chip = 0;
    for (;;) {
        draw(page, chip, say);
        int k = ui_key(-1);
        if (k == UI_BACK) return;
        else if (k == '\t' || k == UI_RIGHT) page = (page + 1) % P_COUNT;
        else if (k == UI_LEFT) page = (page + P_COUNT - 1) % P_COUNT;
        else if (k == UI_UP && page == P_CHIPS) chip = (chip + PET_CHIPS - 1) % PET_CHIPS;
        else if (k == UI_DOWN && page == P_CHIPS) chip = (chip + 1) % PET_CHIPS;
        else if (k == UI_ENTER) blitz_screen();
        else if (k == ' ') {
            pet_pick p = {PM_HAPPY, (int)(esp_random() % PE_COUNT)}; /* it comments on its own history */
            if (pick.mood == PM_HAPPY) p = pick;
            say = pet_phrase(p, ++rnd);
        }
    }
}
