/* Battery percentage from the cell voltage: pure logic, no ESP-IDF dependency (host-tested in
   sdk/tests/batt_curve_test.cpp).

   The mapping is the one the stock Cardputer firmware uses (M5Unified Power_Class, board M5Cardputer/ADV,
   ADC on GPIO10 with a x2 divider): a straight line from 3300 mV (0 %) to 4100 mV (100 %), where M5Unified
   computes (mv - 3300) * 100 / (4150 - 3350). Showing the same number as the stock firmware avoids a
   second, different battery reading on the same device. On top of it the voltage is smoothed (it sags under
   WiFi/LoRa/audio load and the ADC is noisy) and the shown percentage only rises when the rise is real. */
#pragma once
#include <stdint.h>

#define BATT_EMPTY_MV 3300 /* 0 %, as in M5Unified */
#define BATT_FULL_MV 4100  /* 100 %: M5Unified divides by (4150 - 3350) = 800 mV */

/* percentage (0..100) for a stable cell voltage */
static inline int batt_curve_pct(int mv) {
    int p = (mv - BATT_EMPTY_MV) * 100 / (BATT_FULL_MV - BATT_EMPTY_MV);
    return p < 0 ? 0 : p > 100 ? 100 : p;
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
