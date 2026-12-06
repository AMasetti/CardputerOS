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

    // charger plugged in: a step of ~150 mV is detected within a few samples; unplugging clears it
    batt_state_t g = {};
    for (int i = 0; i < 40; i++) batt_update(&g, 3750);
    CHECK(g.chg == BATT_DISCHARGING);
    for (int i = 0; i < 14; i++) batt_update(&g, 3900);
    CHECK(g.chg == BATT_CHARGING);
    for (int i = 0; i < 14; i++) batt_update(&g, 3750);
    CHECK(g.chg == BATT_DISCHARGING);

    // a short load sag and recovery is not a charger
    batt_state_t n = {};
    for (int i = 0; i < 40; i++) batt_update(&n, 3800);
    for (int i = 0; i < 4; i++) batt_update(&n, 3700);
    for (int i = 0; i < 40; i++) batt_update(&n, 3800);
    CHECK(n.chg == BATT_DISCHARGING);

    // slow charge (no step): 6 mV/min is caught by the trend window, then full at the top with no more rise
    batt_state_t t = {};
    int v = 3700;
    for (int i = 0; i < 400; i++) { if (i % 20 == 0) v += 4; batt_update(&t, v); }   // ~12 mV per 2 min
    CHECK(t.chg == BATT_CHARGING);
    for (int i = 0; i < 400; i++) batt_update(&t, 4160);                              // plateau at the top
    CHECK(t.chg == BATT_FULL);

    // plain discharge never reports charging
    batt_state_t q = {};
    int w = 4000;
    for (int i = 0; i < 600; i++) { if (i % 40 == 0) w -= 6; batt_update(&q, w); }
    CHECK(q.chg == BATT_DISCHARGING);

    printf(fails ? "batt_curve: %d FAILED\n" : "batt_curve: OK\n", fails);
    return fails ? 1 : 0;
}
