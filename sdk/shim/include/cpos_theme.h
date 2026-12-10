// cpos_theme.h - colours and top bar that follow what the user chose in System > Appearance.
// Needs OS 0.12.0 (ABI 1.10). The top bar is solid, filled with the user's accent colour, with text in
// the ink that reads on it; every app draws its bar with cpos::topBar so they all look the same.
//
//   cpos::topBar(canvas, 14, "SNAKE", "Puntos 12", "Record 40");   // left, centre, right (centre/right optional)
//   cpos_theme_t t = cpos::theme();                                  // t.bg t.txt t.dim t.acc t.ok t.warn t.err ...
#pragma once
#include <M5Cardputer.h>

namespace cpos {

inline cpos_theme_t theme() {
    cpos_theme_t t;
    cpos_api->theme.get(&t);
    return t;
}

// a moved pct percent of the way towards b (RGB565): for inactive tabs and faded ink
inline uint16_t mix(uint16_t a, uint16_t b, int pct) {
    int ar = ((a >> 11) & 31) * 255 / 31, ag = ((a >> 5) & 63) * 255 / 63, ab = (a & 31) * 255 / 31;
    int br = ((b >> 11) & 31) * 255 / 31, bg = ((b >> 5) & 63) * 255 / 63, bb = (b & 31) * 255 / 31;
    int r = ar + (br - ar) * pct / 100, g = ag + (bg - ag) * pct / 100, bl = ab + (bb - ab) * pct / 100;
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (bl >> 3));
}

// Fills rows 0..h-1 with the accent and writes the three slots in bar ink. Returns h so the app can
// start its content below. Font0 (6x8) fits a 12-14 px bar; pass another font for a taller one.
template <class Canvas>
inline int topBar(Canvas &c, int h, const char *left, const char *center = nullptr, const char *right = nullptr,
                  const lgfx::IFont *font = &fonts::Font0) {
    cpos_theme_t t = theme();
    c.fillRect(0, 0, 240, h, t.bar);
    c.setFont(font);
    c.setTextSize(1);
    c.setTextColor(t.bar_ink, t.bar);
    if (left) { c.setTextDatum(textdatum_t::middle_left); c.drawString(left, 4, h / 2); }
    if (center) { c.setTextDatum(textdatum_t::middle_center); c.drawString(center, 120, h / 2); }
    if (right) { c.setTextDatum(textdatum_t::middle_right); c.drawString(right, 236, h / 2); }
    return h;
}

}  // namespace cpos
