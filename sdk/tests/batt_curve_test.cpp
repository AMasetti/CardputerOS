// RUN: c++ -std=c++17 -Wall -Ios/components/cpos_hal/include sdk/tests/batt_curve_test.cpp -o $OUT && $OUT
// Host test of the battery curve and smoothing (os/components/cpos_hal/include/batt_curve.h).
#include "batt_curve.h"
#include <stdio.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    // same mapping as M5Unified for the Cardputer: (mv - 3300) * 100 / 800, clamped
    CHECK(batt_curve_pct(0) == 0 && batt_curve_pct(3300) == 0 && batt_curve_pct(3000) == 0);
    CHECK(batt_curve_pct(4100) == 100 && batt_curve_pct(4200) == 100 && batt_curve_pct(4400) == 100);
    CHECK(batt_curve_pct(3700) == 50 && batt_curve_pct(3900) == 75 && batt_curve_pct(3500) == 25);
    int prev = -1;
    for (int mv = 3000; mv <= 4400; mv += 5) {
        int p = batt_curve_pct(mv);
        CHECK(p >= prev && p >= 0 && p <= 100);
        prev = p;
    }

    // first sample is taken as is; a failed read (0) keeps the shown value
    batt_state_t s = {};
    CHECK(batt_update(&s, 3700) == 50);
    CHECK(batt_update(&s, 0) == 50);

    // noise while discharging: a brief sag lowers it, the recovery below +3 points does not raise it
    batt_state_t d = {};
    batt_update(&d, 3700);
    for (int i = 0; i < 30; i++) batt_update(&d, 3620);   // sustained load sag: goes down
    int low = d.pct;
    CHECK(low < 50);
    int after = batt_update(&d, 3640);                     // recovers a little (< 3 points)
    CHECK(after == low);

    // charging: a real rise is followed
    batt_state_t c = {};
    batt_update(&c, 3600);
    int last = c.pct;
    for (int i = 0; i < 40; i++) last = batt_update(&c, 4100);
    CHECK(last >= 95);

    // a single outlier sample does not move the percentage by more than a few points
    batt_state_t o = {};
    batt_update(&o, 3900);
    int before = o.pct;
    int one = batt_update(&o, 3200);
    CHECK(before - one <= BATT_DROP_MAX);

    printf(fails ? "batt_curve: %d FAILED\n" : "batt_curve: OK\n", fails);
    return fails ? 1 : 0;
}
