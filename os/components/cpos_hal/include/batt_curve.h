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

/* Charge indicator. The Cardputer has no charge-status line, so it is inferred from the voltage, which rises
   while the charger runs: (1) a step of >= BATT_JUMP_MV above a slow reference for 3 samples in a row is a
   charger being plugged in, and a fall of BATT_DROP_MV below the charging peak is it being unplugged; (2) a rise of >= BATT_TREND_MV over BATT_WIN samples means
   charging; (3) charging at >= BATT_FULL_HOLD_MV with no more rise means full. A heuristic: heavy load that
   ends can look like a rise for a moment, and a very slow charge under load may not show. */
enum { BATT_DISCHARGING = 0, BATT_CHARGING = 1, BATT_FULL = 2 };
#define BATT_JUMP_MV 100
#define BATT_DROP_MV 70 /* unplugging: fall below the charging peak */
#define BATT_JUMP_N 3
#define BATT_TREND_MV 12
#define BATT_FALL_MV 8
#define BATT_WIN 90 /* samples (2 s each = 3 min) */
#define BATT_FULL_HOLD_MV 4130

typedef struct {
    int init;
    int mv_x16;   /* smoothed voltage, 1/16 mV units */
    int pct;      /* percentage currently shown */
    int ref_x16;  /* slow reference voltage for step detection */
    int jump_n;   /* consecutive samples beyond +-BATT_JUMP_MV */
    int snap_mv;  /* smoothed voltage at the start of the trend window */
    int tick;
    int chg;      /* BATT_DISCHARGING / BATT_CHARGING / BATT_FULL */
} batt_state_t;

#define BATT_RISE_MIN 3 /* a rise smaller than this many points is treated as noise while discharging */
#define BATT_DROP_MAX 2 /* the shown value falls at most this many points per sample: a real cell cannot drop faster */

static inline void batt_charge_update(batt_state_t *s, int sm) {
    int jump = sm - s->ref_x16 / 16;
    int up = s->chg == BATT_DISCHARGING && jump >= BATT_JUMP_MV;
    int down = s->chg != BATT_DISCHARGING && jump <= -BATT_DROP_MV;
    s->jump_n = (up || down) ? s->jump_n + 1 : 0;
    if (s->jump_n >= BATT_JUMP_N) {
        s->chg = up ? BATT_CHARGING : BATT_DISCHARGING;
        s->ref_x16 = s->mv_x16;
        s->snap_mv = sm;
        s->tick = 0;
        s->jump_n = 0;
    }
    if (++s->tick >= BATT_WIN) {
        int d = sm - s->snap_mv;
        if (d >= BATT_TREND_MV) s->chg = BATT_CHARGING;
        else if (d <= -BATT_FALL_MV) s->chg = BATT_DISCHARGING;
        else if (s->chg == BATT_CHARGING && sm >= BATT_FULL_HOLD_MV) s->chg = BATT_FULL;
        s->snap_mv = sm;
        s->tick = 0;
    }
}

/* feed one voltage sample (mV); returns the percentage to show */
static inline int batt_update(batt_state_t *s, int mv) {
    if (mv <= 0) return s->init ? s->pct : 0; /* failed read: keep what is shown */
    if (!s->init) {
        s->init = 1;
        s->mv_x16 = mv * 16;
        s->ref_x16 = mv * 16;
        s->snap_mv = mv;
        s->pct = batt_curve_pct(mv);
        return s->pct;
    }
    s->mv_x16 += (mv * 16 - s->mv_x16) / 4; /* exponential smoothing, 1/4 per sample */
    if (s->chg == BATT_DISCHARGING) s->ref_x16 += (mv * 16 - s->ref_x16) / 32;
    else if (s->mv_x16 > s->ref_x16) s->ref_x16 = s->mv_x16; /* while charging the reference is the peak */
    batt_charge_update(s, s->mv_x16 / 16);
    int p = batt_curve_pct(s->mv_x16 / 16);
    if (p < s->pct) s->pct = (s->pct - p > BATT_DROP_MAX) ? s->pct - BATT_DROP_MAX : p;
    else if (p >= s->pct + BATT_RISE_MIN) s->pct = p;
    return s->pct;
}
