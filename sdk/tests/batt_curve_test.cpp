// RUN: c++ -std=c++17 -Wall -Ios/components/cpos_hal/include sdk/tests/batt_curve_test.cpp -o $OUT && $OUT
// Host test of the battery curve and smoothing (os/components/cpos_hal/include/batt_curve.h).
#include "batt_curve.h"
#include <stdio.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    // curve: clamps, table points, interpolation, monotonic
    CHECK(batt_curve_pct(0) == 0 && batt_curve_pct(3300) == 0 && batt_curve_pct(3000) == 0);
    CHECK(batt_curve_pct(4200) == 100 && batt_curve_pct(4400) == 100);
    CHECK(batt_curve_pct(3700) == 25 && batt_curve_pct(3800) == 45 && batt_curve_pct(4000) == 80);
    CHECK(batt_curve_pct(3725) == 30);   // halfway between 3700 (25) and 3750 (35)
    int prev = -1;
    for (int mv = 3000; mv <= 4400; mv += 5) {
        int p = batt_curve_pct(mv);
        CHECK(p >= prev && p >= 0 && p <= 100);
        prev = p;
    }
    // the old straight line (3300..4150) said 50% at 3725 mV; the cell is really near 30%
    CHECK(batt_curve_pct(3725) < 40);

    // first sample is taken as is; a failed read (0) keeps the shown value
    batt_state_t s = {};
    CHECK(batt_update(&s, 3800) == 45);
    CHECK(batt_update(&s, 0) == 45);

    // noise while discharging: a brief sag lowers it, the recovery below +3 points does not raise it
    batt_state_t d = {};
    batt_update(&d, 3800);
    for (int i = 0; i < 30; i++) batt_update(&d, 3720);   // sustained load sag: goes down
    int low = d.pct;
    CHECK(low < 45);
    int after = batt_update(&d, 3740);                     // recovers a little (< 3 points)
    CHECK(after == low);

    // charging: a real rise is followed
    batt_state_t c = {};
    batt_update(&c, 3700);
    int last = c.pct;
    for (int i = 0; i < 40; i++) last = batt_update(&c, 4150);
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
