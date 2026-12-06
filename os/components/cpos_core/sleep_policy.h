/* Deep-sleep policy: pure logic, no ESP-IDF dependency (host-tested in sdk/tests/sleep_policy_test.cpp).
   The OS goes to deep sleep after the user stops touching the keyboard for the configured time. A running
   app is only put to sleep when "Sleep in apps" is on, so loggers (wardriving, karting, a mesh node)
   are never cut off by default; downloads and OS updates hold the sleep back. */
#pragma once
#include <stdint.h>

/* choices offered in System > Sleep after, in minutes (0 = never) */
static const int SP_OPTIONS[] = {0, 1, 2, 5, 10, 15, 30};
#define SP_OPTIONS_N ((int)(sizeof(SP_OPTIONS) / sizeof(SP_OPTIONS[0])))

/* the option after `minutes` (wraps); an unknown stored value goes to the first option */
static inline int sp_next(int minutes) {
    for (int i = 0; i < SP_OPTIONS_N; i++)
        if (SP_OPTIONS[i] == minutes) return SP_OPTIONS[(i + 1) % SP_OPTIONS_N];
    return SP_OPTIONS[0];
}

/* a stored value that is not one of the options means "never" */
static inline int sp_sanitize(int minutes) {
    for (int i = 0; i < SP_OPTIONS_N; i++)
        if (SP_OPTIONS[i] == minutes) return minutes;
    return 0;
}

static inline int sp_should_sleep(int minutes, int64_t idle_ms, int app_running, int in_apps, int inhibit) {
    if (minutes <= 0 || inhibit > 0) return 0;
    if (app_running && !in_apps) return 0;
    return idle_ms >= (int64_t)minutes * 60 * 1000;
}
