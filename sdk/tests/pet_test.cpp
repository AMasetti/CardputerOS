// RUN: c++ -std=c++17 -Wall -Isdk/include -Ios/components/cpos_core sdk/tests/pet_test.cpp -o $OUT && $OUT
// Host test of the PET experience rules (os/components/cpos_core/pet_core.h).
#include "pet_core.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    // level curve
    CHECK(pet_xp_at(1) == 0 && pet_xp_at(2) == 25 && pet_xp_at(5) == 400 && pet_xp_at(30) == 21025);
    CHECK(pet_level(0) == 1 && pet_level(24) == 1 && pet_level(25) == 2 && pet_level(399) == 4 && pet_level(400) == 5);
    CHECK(pet_level(21025) == 30 && pet_level(99999999u) == 30);
    for (int l = 2; l <= PET_MAX_LEVEL; l++) CHECK(pet_xp_at(l) > pet_xp_at(l - 1));

    // award and cooldown
    pet_data d; pet_clock c; memset(&d, 0, sizeof d); memset(&c, 0, sizeof c);
    CHECK(pet_award(&d, &c, PE_WIFI, 0) == 5);          // first event always pays (even at t=0)
    CHECK(pet_award(&d, &c, PE_WIFI, 1000) == 0);       // cooling down
    CHECK(d.cnt[PE_WIFI] == 2 && d.xp == 5);            // but it still counts
    CHECK(pet_award(&d, &c, PE_WIFI, 3000) == 5);       // cooldown over
    CHECK(pet_award(&d, &c, PE_PORT, 1000) == 3);       // kinds are independent
    CHECK(pet_award(&d, &c, 99, 0) == 0 && pet_award(&d, &c, -1, 0) == 0);
    CHECK(d.xp == 13);

    // millis wrap-around keeps working
    pet_data w; pet_clock wc; memset(&w, 0, sizeof w); memset(&wc, 0, sizeof wc);
    CHECK(pet_award(&w, &wc, PE_MESH, 0xFFFFFF00u) == 4);
    CHECK(pet_award(&w, &wc, PE_MESH, 0x00000100u) == 0);  // only 512 ms later across the wrap: cooling
    CHECK(pet_award(&w, &wc, PE_MESH, 0x00000500u) == 4);  // 1.5 s later: pays
    // titles and chips
    CHECK(!strcmp(pet_title(1), "NetNavi") && !strcmp(pet_title(10), "Hacker") && !strcmp(pet_title(30), "Mega Navi"));
    uint32_t cnt[PE_COUNT] = {1, 0, 120, 0, 0, 0, 0, 0};
    CHECK(pet_chip_open(pet_chip_at(0), 1, cnt) && pet_chip_open(pet_chip_at(2), 1, cnt));
    CHECK(!pet_chip_open(pet_chip_at(1), 1, cnt));
    CHECK(!pet_chip_open(pet_chip_at(7), 9, cnt) && pet_chip_open(pet_chip_at(7), 10, cnt));
    CHECK(pet_chips_open(1, cnt) == 2);
    uint32_t big[PE_COUNT] = {0, 0, 900000, 0, 0, 0, 0, 0};
    CHECK(pet_chip_have(pet_chip_at(2), 1, big) == 65535);
    for (int i = -2; i < 14; i++) CHECK(pet_chip_at(i)->name != nullptr);

    // mood and phrases
    uint32_t none[PE_COUNT] = {0};
    CHECK(pet_mood(0, none).mood == PM_BORED && pet_mood(1, none).mood == PM_LEVELUP);
    uint32_t dl[PE_COUNT] = {0, 3, 9, 0, 0, 0, 0, 40};  // app runs never decide the mood
    pet_pick pk = pet_mood(0, dl);
    CHECK(pk.mood == PM_HAPPY && pk.kind == PE_PORT);
    for (uint32_t r = 0; r < 8; r++) {
        pet_pick b = {PM_BORED, -1}, l = {PM_LEVELUP, -1};
        CHECK(pet_phrase(b, r) && pet_phrase(l, r));
        for (int k = 0; k < PE_COUNT; k++) { pet_pick h = {PM_HAPPY, k}; CHECK(pet_phrase(h, r) != nullptr); }
    }
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails ? 1 : 0;
}
