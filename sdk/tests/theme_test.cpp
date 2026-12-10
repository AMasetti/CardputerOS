// RUN: c++ -std=c++17 -Wall -Isdk/include -Ios/components/cpos_core sdk/tests/theme_test.cpp -o $OUT && $OUT
// Host test of the interface theme maths (os/components/cpos_core/theme_core.h).
#include "theme_core.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    // mixing
    CHECK(th_mix(0x0000, 0xFFFF, 0) == 0x0000);
    CHECK(th_mix(0x0000, 0xFFFF, 100) == 0xFFFF);
    CHECK(th_rgb(255, 255, 255) == 0xFFFF && th_rgb(0, 0, 0) == 0);
    CHECK(th_luma(0xFFFF) > 250 && th_luma(0) == 0);

    // every theme x accent pair is readable: text vs background, and ink vs the bar
    for (int t = 0; t < CPOS_THEME_COUNT; t++) {
        for (int a = 0; a < CPOS_ACCENT_COUNT; a++) {
            cpos_theme_t c;
            theme_build(&c, t, a);
            CHECK(c.theme == t && c.accent == a);
            CHECK(c.bar == c.acc);
            int dtxt = th_luma(c.txt) - th_luma(c.bg); if (dtxt < 0) dtxt = -dtxt;
            CHECK(dtxt > 150);                                   // text readable on the background
            int dink = th_luma(c.bar_ink) - th_luma(c.bar); if (dink < 0) dink = -dink;
            if (dink <= 90) printf("low ink contrast: theme %s accent %s = %d\n", TH_FAMILY[t].name, TH_ACCENT[a].name, dink);
            CHECK(dink > 90);                                    // ink readable on the top bar
            int ddim = th_luma(c.dim) - th_luma(c.bg); if (ddim < 0) ddim = -ddim;
            CHECK(ddim > 60 && ddim < dtxt);                     // dim text sits between bg and text
        }
    }
    // out of range falls back to Navy/Cyan
    cpos_theme_t d, n;
    theme_build(&d, 99, -4);
    theme_build(&n, 0, 0);
    CHECK(memcmp(&d, &n, sizeof(d)) == 0);
    // the default keeps the original OS colours close: Navy background, cyan accent
    CHECK(n.bg == th_rgb(4, 10, 20));
    CHECK(n.acc == th_rgb(64, 228, 255));
    // yellow is the wardriving bar
    cpos_theme_t y;
    theme_build(&y, 0, 1);
    CHECK(y.bar == th_rgb(240, 200, 40));
    CHECK(th_luma(y.bar_ink) < 60);                              // dark ink on yellow
    if (fails) { printf("%d FAIL\n", fails); return 1; }
    printf("PASS theme_test\n");
    return 0;
}
