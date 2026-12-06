/* List of remembered WiFi networks: pure logic, no ESP-IDF dependency (host-tested in
   sdk/tests/wifi_store_test.cpp). net.c keeps one ws_list_t in NVS (blob "nets" in namespace "wifi").
   Key = SSID; the BSSID (router id) and channel of the last successful connection are kept as the
   router's identifier. When the list is full the least recently used entry is replaced. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define WS_MAX 8
#define WS_VER 1

typedef struct {
    char ssid[33];
    char pass[65];
    uint8_t bssid[6];
    uint8_t has_bssid;
    uint8_t channel;
    uint32_t seq; /* higher = used more recently */
} ws_entry_t;

typedef struct {
    uint8_t ver;
    uint8_t n;
    uint16_t pad;
    uint32_t next_seq;
    ws_entry_t e[WS_MAX];
} ws_list_t;

static inline void ws_init(ws_list_t *l) {
    memset(l, 0, sizeof(*l));
    l->ver = WS_VER;
    l->next_seq = 1;
}

/* a blob read from NVS is only trusted when size and version match */
static inline int ws_valid(const ws_list_t *l, size_t len) {
    return len == sizeof(*l) && l->ver == WS_VER && l->n <= WS_MAX;
}

static inline int ws_find(const ws_list_t *l, const char *ssid) {
    for (int i = 0; i < l->n; i++)
        if (strcmp(l->e[i].ssid, ssid) == 0) return i;
    return -1;
}

/* Adds or updates a network and marks it as the most recent. A NULL bssid keeps the one already known.
   Returns the entry index, or -1 for an empty SSID. */
static inline int ws_upsert(ws_list_t *l, const char *ssid, const char *pass, const uint8_t *bssid, uint8_t channel) {
    if (!ssid || !ssid[0]) return -1;
    int i = ws_find(l, ssid);
    if (i < 0) {
        if (l->n < WS_MAX) {
            i = l->n++;
        } else {
            i = 0;
            for (int j = 1; j < WS_MAX; j++)
                if (l->e[j].seq < l->e[i].seq) i = j;
        }
        memset(&l->e[i], 0, sizeof(l->e[i]));
        strncpy(l->e[i].ssid, ssid, sizeof(l->e[i].ssid) - 1);
    }
    memset(l->e[i].pass, 0, sizeof(l->e[i].pass));
    if (pass) strncpy(l->e[i].pass, pass, sizeof(l->e[i].pass) - 1);
    if (bssid) {
        memcpy(l->e[i].bssid, bssid, 6);
        l->e[i].has_bssid = 1;
    }
    if (channel) l->e[i].channel = channel;
    l->e[i].seq = l->next_seq++;
    return i;
}

static inline void ws_remove(ws_list_t *l, int i) {
    if (i < 0 || i >= l->n) return;
    memmove(&l->e[i], &l->e[i + 1], (size_t)(l->n - i - 1) * sizeof(ws_entry_t));
    l->n--;
    memset(&l->e[l->n], 0, sizeof(ws_entry_t));
}

/* order[0..n-1] = entry indexes, most recently used first */
static inline void ws_order(const ws_list_t *l, int *order) {
    for (int i = 0; i < l->n; i++) {
        int j = i;
        while (j > 0 && l->e[order[j - 1]].seq < l->e[i].seq) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = i;
    }
}
