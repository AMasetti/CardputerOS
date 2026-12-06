// RUN: c++ -std=c++17 -Wall -Ios/components/cpos_core sdk/tests/sleep_policy_test.cpp -o $OUT && $OUT
// Host test of the deep-sleep policy (os/components/cpos_core/sleep_policy.h).
#include "sleep_policy.h"
#include <stdio.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    const int64_t MIN = 60 * 1000;
    // off never sleeps
    CHECK(!sp_should_sleep(0, 999 * MIN, 0, 1, 0));
    // timeout reached or not (launcher / OS screens)
    CHECK(!sp_should_sleep(5, 5 * MIN - 1, 0, 0, 0));
    CHECK(sp_should_sleep(5, 5 * MIN, 0, 0, 0));
    CHECK(sp_should_sleep(1, 10 * MIN, 0, 0, 0));
    // an app is only slept when the setting allows it
    CHECK(!sp_should_sleep(5, 60 * MIN, 1, 0, 0));
    CHECK(sp_should_sleep(5, 60 * MIN, 1, 1, 0));
    // downloads / OS update hold it back, in the launcher and in apps
    CHECK(!sp_should_sleep(5, 60 * MIN, 0, 0, 1));
    CHECK(!sp_should_sleep(5, 60 * MIN, 1, 1, 2));
    // options cycle through every value and wrap
    int v = 0, seen = 0;
    do { v = sp_next(v); seen++; } while (v != 0 && seen < 100);
    CHECK(v == 0 && seen == SP_OPTIONS_N);
    CHECK(sp_next(7) == 0);                      // unknown value -> first option
    CHECK(sp_sanitize(10) == 10 && sp_sanitize(7) == 0 && sp_sanitize(-3) == 0);

    printf(fails ? "sleep_policy: %d FAILED\n" : "sleep_policy: OK\n", fails);
    return fails ? 1 : 0;
}
