// RUN: c++ -std=c++17 -Wall -Iapps/net-scan/src apps/net-scan/test/netscan_core_test.cpp -o $OUT && $OUT
#include <stdio.h>
#include <stdlib.h>
#include "netscan_core.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static bool fileRead(void *ctx, uint32_t off, void *dst, uint32_t n)
{
    FILE *f = (FILE *)ctx;
    return fseek(f, off, SEEK_SET) == 0 && fread(dst, 1, n, f) == n;
}

int main()
{
    CHECK(!strcmp(ns::authName(3), "WPA2"));
    CHECK(!strcmp(ns::authName(7), "WPA2/WPA3"));
    CHECK(!strcmp(ns::cipherName(5), "TKIP+CCMP"));
    CHECK(ns::risk(0, 0) == 2 && ns::risk(1, 1) == 1 && ns::risk(3, 4) == 0 && ns::risk(3, 3) == 1 && ns::risk(9, 4) == 0);
    char b[32];
    ns::phyText(7 | 16, b, sizeof(b));
    CHECK(!strcmp(b, "b g n WPS"));
    ns::phyText(0, b, sizeof(b));
    CHECK(!strcmp(b, "-"));
    CHECK(ns::quality(-30) == 100 && ns::quality(-75) == 50 && ns::quality(-110) == 0);
    CHECK(ns::channelMHz(1) == 2412 && ns::channelMHz(6) == 2437 && ns::channelMHz(14) == 2484);

    // addresses
    uint32_t ip = ns::ipMake(192, 168, 1, 100);
    char s[20];
    ns::ipStr(ip, s);
    CHECK(!strcmp(s, "192.168.1.100"));
    uint8_t mac[6] = {0xF4, 0xF2, 0x6D, 0x01, 0x02, 0xAB};
    ns::macStr(mac, s);
    CHECK(!strcmp(s, "F4:F2:6D:01:02:AB"));
    CHECK(!ns::isRandomMac(mac));
    uint8_t rnd[6] = {0xDA, 0xA1, 0x19, 0, 0, 1};
    CHECK(ns::isRandomMac(rnd));

    uint32_t mask24 = ns::ipMake(255, 255, 255, 0), first;
    CHECK(ns::prefixLen(mask24) == 24);
    CHECK(ns::sweepRange(ip, mask24, &first) == 254);
    ns::ipStr(first, s);
    CHECK(!strcmp(s, "192.168.1.1"));
    ns::ipStr(ns::sweepAddr(first, 253), s);
    CHECK(!strcmp(s, "192.168.1.254"));
    CHECK(ns::sweepRange(ns::ipMake(10, 1, 7, 9), ns::ipMake(255, 255, 0, 0), &first) == 254); // /16: only the /24 around us
    ns::ipStr(first, s);
    CHECK(!strcmp(s, "10.1.7.1"));
    CHECK(ns::sweepRange(ns::ipMake(192, 168, 1, 9), ns::ipMake(255, 255, 255, 240), &first) == 14); // a small net: just its hosts
    ns::ipStr(first, s);
    CHECK(!strcmp(s, "192.168.1.1"));
    CHECK(ns::sweepRange(ip, ns::ipMake(255, 255, 255, 252), &first) == 2);
    CHECK(ns::sweepRange(ip, ns::ipMake(255, 255, 255, 254), &first) == 0); // /31: nothing to scan

    CHECK(!strcmp(ns::portName(443), "HTTPS") && !strcmp(ns::portName(1), "?"));

    // vendor table (real file)
    FILE *f = fopen("apps/net-scan/data/oui.bin", "rb");
    CHECK(f != nullptr);
    if (f) {
        char v[32];
        uint8_t esp[3] = {0x7C, 0xDF, 0xA1};
        CHECK(ns::ouiVendor(fileRead, f, esp, v, sizeof(v)) && !strcmp(v, "Espressif"));
        uint8_t rpi[3] = {0xDC, 0xA6, 0x32};
        CHECK(ns::ouiVendor(fileRead, f, rpi, v, sizeof(v)) && !strncmp(v, "Raspberry Pi", 12));
        uint8_t none[3] = {0x02, 0x00, 0x00};
        CHECK(!ns::ouiVendor(fileRead, f, none, v, sizeof(v)));
        uint8_t first_[3] = {0x00, 0x00, 0x00}; // the very first record exists in the registry
        char small[6];
        if (ns::ouiVendor(fileRead, f, first_, small, sizeof(small))) CHECK(strlen(small) <= 5); // truncates, never overruns
        fclose(f);
    }

    // NetBIOS
    uint8_t q[64];
    CHECK(ns::nbstatQuery(q) == 50 && q[12] == 0x20 && q[13] == 'C' && q[14] == 'K');
    // an answer with the name spelled out, then with a compression pointer
    for (int ptr = 0; ptr < 2; ptr++) {
        uint8_t a[160];
        int p = 0;
        const uint8_t head[12] = {0x4E, 0x53, 0x84, 0, 0, 0, 0, 1, 0, 0, 0, 0};
        memcpy(a, head, 12); p = 12;
        if (ptr) { a[p++] = 0xC0; a[p++] = 0x0C; }
        else { a[p++] = 0x20; a[p++] = 'C'; a[p++] = 'K'; for (int i = 0; i < 30; i++) a[p++] = 'A'; a[p++] = 0; }
        a[p++] = 0; a[p++] = 0x21; a[p++] = 0; a[p++] = 1; for (int i = 0; i < 4; i++) a[p++] = 0; a[p++] = 0; a[p++] = 40;
        a[p++] = 2; // two names: a group first, then the workstation
        memcpy(a + p, "WORKGROUP      ", 15); a[p + 15] = 0x00; a[p + 16] = 0x84; a[p + 17] = 0; p += 18;
        memcpy(a + p, "LIVINGROOM-PC  ", 15); a[p + 15] = 0x00; a[p + 16] = 0x04; a[p + 17] = 0; p += 18;
        char nm[20];
        CHECK(ns::nbstatName(a, p, nm, sizeof(nm)) && !strcmp(nm, "LIVINGROOM-PC"));
    }
    char nm[8];
    CHECK(!ns::nbstatName(q, 20, nm, sizeof(nm)));

    // HTTP
    char srv[40], title[40];
    ns::httpInfo("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nServer: lighttpd/1.4.55\r\n\r\n<html><TITLE> My Router </TITLE>", srv, sizeof(srv), title, sizeof(title));
    CHECK(!strcmp(srv, "lighttpd/1.4.55") && !strcmp(title, "My Router"));
    ns::httpInfo("HTTP/1.0 401 Unauthorized\r\n\r\n", srv, sizeof(srv), title, sizeof(title));
    CHECK(!srv[0] && !title[0]);

    if (fails) { printf("%d failed\n", fails); return 1; }
    printf("PASS\n");
    return 0;
}
