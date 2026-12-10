/*
 * System > Appearance: the theme (background family) and the accent colour. The change is applied while
 * you choose, so the top bar and the sample below show the result right away. Enter saves, Esc undoes.
 */
#include "ui.h"
#include "theme.h"
#include <stdio.h>

#define SW_W 22
#define SW_H 12
#define SW_GAP 6

static void draw_value(int y, const char *label, const char *value, int on) {
    const cpos_theme_t *t = cpos_theme();
    if (on) {
        gfx_round_rect(ui_cv, 3, y, 234, 17, 4, t->sel, 1);
        gfx_fill_rect(ui_cv, 3, y + 3, 3, 11, t->acc);
    }
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    gfx_set_text_datum(ui_cv, 4);
    gfx_set_text_color(ui_cv, t->txt, 0, 0);
    gfx_draw_string(ui_cv, label, 12, y + 9);
    char v[32];
    snprintf(v, sizeof(v), "<  %s  >", value);
    gfx_set_text_datum(ui_cv, 6);
    gfx_set_text_color(ui_cv, on ? t->acc : t->dim, 0, 0);
    gfx_draw_string(ui_cv, v, 232, y + 9);
}

static void draw_screen(int row, int theme, int accent) {
    const cpos_theme_t *t = cpos_theme();
    gfx_fill(ui_cv, t->bg);
    ui_header("Appearance");
    draw_value(24, "Theme", cpos_theme_name(theme), row == 0);
    draw_value(43, "Accent", cpos_accent_name(accent), row == 1);
    /* the eight accent colours, the chosen one boxed */
    int x0 = (240 - (CPOS_ACCENT_COUNT * SW_W + (CPOS_ACCENT_COUNT - 1) * SW_GAP)) / 2;
    for (int i = 0; i < CPOS_ACCENT_COUNT; i++) {
        int x = x0 + i * (SW_W + SW_GAP);
        gfx_fill_rect(ui_cv, x, 65, SW_W, SW_H, gfx_rgb(TH_ACCENT[i].rgb[0], TH_ACCENT[i].rgb[1], TH_ACCENT[i].rgb[2]));
        if (i == accent) gfx_rect(ui_cv, x - 2, 63, SW_W + 4, SW_H + 4, t->txt, 0);
    }
    /* a sample of what the colours do */
    gfx_round_rect(ui_cv, 6, 84, 228, 34, 5, t->panel, 1);
    gfx_round_rect(ui_cv, 6, 84, 228, 34, 5, t->edge, 0);
    gfx_round_rect(ui_cv, 9, 87, 222, 13, 3, t->sel, 1);
    gfx_fill_rect(ui_cv, 9, 89, 3, 9, t->acc);
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    gfx_set_text_datum(ui_cv, 4);
    gfx_set_text_color(ui_cv, t->txt, 0, 0);
    gfx_draw_string(ui_cv, "Selected row", 17, 94);
    gfx_set_text_color(ui_cv, t->dim, 0, 0);
    gfx_draw_string(ui_cv, "Secondary text", 17, 110);
    gfx_fill_rect(ui_cv, 150, 106, 8, 8, t->ok);
    gfx_fill_rect(ui_cv, 164, 106, 8, 8, t->warn);
    gfx_fill_rect(ui_cv, 178, 106, 8, 8, t->err);
    gfx_set_text_datum(ui_cv, 0);
    gfx_set_text_color(ui_cv, t->dim, 0, 0);
    gfx_draw_string(ui_cv, "; . row   , / change   enter save   ` undo", 6, 122);
    ui_present();
}

void appearance_screen(void) {
    const cpos_theme_t *t = cpos_theme();
    int old_theme = t->theme, old_accent = t->accent;
    int theme = old_theme, accent = old_accent, row = 0;
    for (;;) {
        draw_screen(row, theme, accent);
        int k = ui_key(-1);
        if (k == UI_UP || k == UI_DOWN) row = !row;
        else if (k == UI_LEFT || k == UI_RIGHT) {
            int d = k == UI_RIGHT ? 1 : -1;
            if (row == 0) theme = (theme + d + CPOS_THEME_COUNT) % CPOS_THEME_COUNT;
            else accent = (accent + d + CPOS_ACCENT_COUNT) % CPOS_ACCENT_COUNT;
            cpos_theme_set(theme, accent, 0);
        } else if (k == UI_ENTER) {
            cpos_theme_set(theme, accent, 1);
            return;
        } else if (k == UI_BACK) {
            cpos_theme_set(old_theme, old_accent, 0);
            return;
        }
    }
}
