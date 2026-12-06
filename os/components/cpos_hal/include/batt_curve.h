/* Battery percentage from the cell voltage: pure logic, no ESP-IDF dependency (host-tested in
   sdk/tests/batt_curve_test.cpp).

   A single LiPo cell is far from linear: it sits around 3.7-3.9 V for most of its charge, so a straight
   line between "empty" and "full" shows the wrong percentage in the middle of the range. The voltage also
   sags under load (WiFi/LoRa/audio bursts) and the ADC is noisy, so the raw reading jumps. This module
   (1) maps voltage to percentage with a piecewise curve, (2) smooths the voltage, and (3) only lets the
   shown percentage go up when the rise is real (charging), so it does not flicker while discharging. */
#pragma once
#include <stdint.h>

#define BATT_EMPTY_MV 3300 /* the board browns out below this */
#define BATT_FULL_MV 4200

typedef struct {
    int mv;  /* voltage -> percentage table, ascending in both columns */
    int pct;
} batt_pt_t;

static const batt_pt_t BATT_CURVE[] = {
    {3300, 0},  {3500, 5},  {3600, 10}, {3700, 25}, {3750, 35}, {3800, 45}, {3850, 55},
    {3900, 63}, {3950, 72}, {4000, 80}, {4050, 87}, {4100, 93}, {4150, 98}, {4200, 100},
};
#define BATT_CURVE_N ((int)(sizeof(BATT_CURVE) / sizeof(BATT_CURVE[0])))

/* percentage (0..100) for a stable cell voltage, interpolating between table points */
static inline int batt_curve_pct(int mv) {
    if (mv <= BATT_CURVE[0].mv) return 0;
    if (mv >= BATT_CURVE[BATT_CURVE_N - 1].mv) return 100;
    for (int i = 1; i < BATT_CURVE_N; i++) {
        if (mv <= BATT_CURVE[i].mv) {
            int dm = BATT_CURVE[i].mv - BATT_CURVE[i - 1].mv;
            int dp = BATT_CURVE[i].pct - BATT_CURVE[i - 1].pct;
            return BATT_CURVE[i - 1].pct + (mv - BATT_CURVE[i - 1].mv) * dp / dm;
        }
    }
    return 100;
}

typedef struct {
    int init;
    int mv_x16; /* smoothed voltage, 1/16 mV units */
    int pct;    /* percentage currently shown */
} batt_state_t;

#define BATT_RISE_MIN 3 /* a rise smaller than this many points is treated as noise while discharging */
#define BATT_DROP_MAX 2 /* the shown value falls at most this many points per sample: a real cell cannot drop faster */

/* feed one voltage sample (mV); returns the percentage to show */
static inline int batt_update(batt_state_t *s, int mv) {
    if (mv <= 0) return s->init ? s->pct : 0; /* failed read: keep what is shown */
    if (!s->init) {
        s->init = 1;
        s->mv_x16 = mv * 16;
        s->pct = batt_curve_pct(mv);
        return s->pct;
    }
    s->mv_x16 += (mv * 16 - s->mv_x16) / 4; /* exponential smoothing, 1/4 per sample */
    int p = batt_curve_pct(s->mv_x16 / 16);
    if (p < s->pct) s->pct = (s->pct - p > BATT_DROP_MAX) ? s->pct - BATT_DROP_MAX : p;
    else if (p >= s->pct + BATT_RISE_MIN) s->pct = p;
    return s->pct;
}
