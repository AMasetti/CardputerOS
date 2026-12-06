// RUN: c++ -std=c++17 -Wall -Ios/components/cpos_core sdk/tests/wifi_store_test.cpp -o $OUT && $OUT
// Host test of the remembered-WiFi list (os/components/cpos_core/wifi_store.h).
#include "wifi_store.h"
#include <stdio.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    ws_list_t l;
    ws_init(&l);
    CHECK(l.n == 0 && ws_valid(&l, sizeof(l)));
    CHECK(!ws_valid(&l, sizeof(l) - 1));

    // add, find, empty SSID rejected
    uint8_t b1[6] = {0xa0, 0xb1, 0xc2, 0xd3, 0xe4, 0xf5};
    CHECK(ws_upsert(&l, "", "x", nullptr, 0) == -1);
    CHECK(ws_upsert(&l, "Casa", "clave1", b1, 6) == 0);
    CHECK(ws_upsert(&l, "Oficina", "clave2", nullptr, 0) == 1);
    CHECK(l.n == 2 && ws_find(&l, "Oficina") == 1 && ws_find(&l, "nope") == -1);
    CHECK(l.e[0].has_bssid && l.e[0].channel == 6 && memcmp(l.e[0].bssid, b1, 6) == 0);
    CHECK(!l.e[1].has_bssid);

    // update the same SSID: no duplicate, new password, BSSID kept when NULL, becomes most recent
    CHECK(ws_upsert(&l, "Casa", "otra", nullptr, 0) == 0);
    CHECK(l.n == 2 && strcmp(l.e[0].pass, "otra") == 0 && l.e[0].has_bssid && l.e[0].channel == 6);
    int order[WS_MAX];
    ws_order(&l, order);
    CHECK(order[0] == 0 && order[1] == 1);
    // a new router (BSSID) for the same SSID replaces the identifier
    uint8_t b2[6] = {1, 2, 3, 4, 5, 6};
    ws_upsert(&l, "Casa", "otra", b2, 11);
    CHECK(memcmp(l.e[0].bssid, b2, 6) == 0 && l.e[0].channel == 11);

    // full list: the least recently used entry is replaced
    ws_init(&l);
    char name[16];
    for (int i = 0; i < WS_MAX; i++) { snprintf(name, sizeof(name), "net%d", i); ws_upsert(&l, name, "p", nullptr, 0); }
    CHECK(l.n == WS_MAX);
    ws_upsert(&l, "net0", "p", nullptr, 0);   // net0 becomes the newest, net1 is now the oldest
    ws_upsert(&l, "nueva", "p", nullptr, 0);
    CHECK(l.n == WS_MAX && ws_find(&l, "net1") == -1 && ws_find(&l, "net0") >= 0 && ws_find(&l, "nueva") >= 0);
    ws_order(&l, order);
    CHECK(strcmp(l.e[order[0]].ssid, "nueva") == 0 && strcmp(l.e[order[1]].ssid, "net0") == 0);

    // remove keeps the rest in place
    int i = ws_find(&l, "net4");
    ws_remove(&l, i);
    CHECK(l.n == WS_MAX - 1 && ws_find(&l, "net4") == -1 && ws_find(&l, "net7") >= 0);
    ws_remove(&l, 99);
    ws_remove(&l, -1);
    CHECK(l.n == WS_MAX - 1);

    // an SSID of 32 chars fits; a longer one is cut and stays NUL terminated
    ws_init(&l);
    const char *long_ssid = "0123456789012345678901234567890123456789";
    ws_upsert(&l, long_ssid, "pw", nullptr, 0);
    CHECK(strlen(l.e[0].ssid) == 32);

    // corrupt blobs are not trusted
    ws_list_t bad;
    ws_init(&bad);
    bad.n = WS_MAX + 1;
    CHECK(!ws_valid(&bad, sizeof(bad)));
    bad.n = 1;
    bad.ver = 99;
    CHECK(!ws_valid(&bad, sizeof(bad)));

    printf(fails ? "wifi_store: %d FAILED\n" : "wifi_store: OK\n", fails);
    return fails ? 1 : 0;
}
