/*
 * Interface themes: pure colour maths, no OS dependencies (host test: sdk/tests/theme_test.cpp).
 *
 * The user picks two things in System > Appearance:
 *   - a theme: the family of backgrounds and text (Navy, Black, Graphite, Light);
 *   - an accent colour: used for the top bar fill, selection and highlights.
 * Every other colour is derived from those two, so any pair looks consistent.
 */
#pragma once
#include <stdint.h>
#include "cpos/abi.h"

#define CPOS_THEME_COUNT 4
#define CPOS_ACCENT_COUNT 8

static inline uint16_t th_rgb(int r, int g, int b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static inline void th_split(uint16_t c, int *r, int *g, int *b) {
    *r = ((c >> 11) & 31) * 255 / 31;
    *g = ((c >> 5) & 63) * 255 / 63;
    *b = (c & 31) * 255 / 31;
}
/* a moved pct percent of the way towards b */
static inline uint16_t th_mix(uint16_t a, uint16_t b, int pct) {
    int ar, ag, ab, br, bg, bb;
    th_split(a, &ar, &ag, &ab);
    th_split(b, &br, &bg, &bb);
    return th_rgb(ar + (br - ar) * pct / 100, ag + (bg - ag) * pct / 100, ab + (bb - ab) * pct / 100);
}
static inline int th_luma(uint16_t c) { /* 0..255 */
    int r, g, b;
    th_split(c, &r, &g, &b);
    return (r * 299 + g * 587 + b * 114) / 1000;
}

typedef struct { const char *name; uint8_t bg[3], panel[3], txt[3]; uint8_t light; } th_family_t;
typedef struct { const char *name; uint8_t rgb[3]; } th_accent_t;

static const th_family_t TH_FAMILY[CPOS_THEME_COUNT] = {
    {"Navy",     {4, 10, 20},    {6, 20, 36},    {235, 247, 252}, 0},  /* the original look */
    {"Black",    {0, 0, 0},      {12, 12, 14},   {240, 240, 240}, 0},  /* OLED black */
    {"Graphite", {22, 24, 28},   {34, 37, 43},   {232, 234, 238}, 0},
    {"Light",    {238, 242, 246},{220, 227, 235},{20, 26, 34},    1},
};
static const th_accent_t TH_ACCENT[CPOS_ACCENT_COUNT] = {
    {"Cyan",    {64, 228, 255}},
    {"Yellow",  {240, 200, 40}},   /* the wardriving bar */
    {"Green",   {80, 220, 120}},
    {"Orange",  {255, 150, 40}},
    {"Red",     {255, 90, 90}},
    {"Magenta", {240, 90, 220}},
    {"Blue",    {90, 140, 255}},
    {"White",   {232, 236, 240}},
};

static inline void theme_build(cpos_theme_t *t, int theme, int accent) {
    if (theme < 0 || theme >= CPOS_THEME_COUNT) theme = 0;
    if (accent < 0 || accent >= CPOS_ACCENT_COUNT) accent = 0;
    const th_family_t *f = &TH_FAMILY[theme];
    uint16_t bg = th_rgb(f->bg[0], f->bg[1], f->bg[2]);
    uint16_t pn = th_rgb(f->panel[0], f->panel[1], f->panel[2]);
    uint16_t tx = th_rgb(f->txt[0], f->txt[1], f->txt[2]);
    uint16_t ac = th_rgb(TH_ACCENT[accent].rgb[0], TH_ACCENT[accent].rgb[1], TH_ACCENT[accent].rgb[2]);
    if (f->light) ac = th_mix(ac, 0, 35); /* a pale accent would vanish on a light background */
    t->bg = bg;
    t->txt = tx;
    t->acc = ac;
    t->bar = ac;
    t->panel = th_mix(pn, ac, 8);
    t->edge = th_mix(bg, ac, 45);
    t->sel = th_mix(bg, ac, 20);
    t->dim = th_mix(bg, tx, 55);
    t->bar_ink = th_luma(ac) >= 110 ? th_rgb(6, 10, 16) : 0xFFFF;
    t->ok = f->light ? th_rgb(20, 150, 70) : th_rgb(80, 220, 120);
    t->warn = f->light ? th_rgb(190, 130, 0) : th_rgb(240, 200, 40);
    t->err = f->light ? th_rgb(200, 40, 40) : th_rgb(255, 90, 90);
    t->theme = (uint8_t)theme;
    t->accent = (uint8_t)accent;
}
