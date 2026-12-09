// Net Scan: pure logic (no OS, no Arduino). Texts for the radio's numbers, address math, the MAC
// vendor lookup, NetBIOS name and HTTP banner parsing. Tested on the host (test/netscan_core_test.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace ns {

// ---- the radio's enums (ESP-IDF wifi_auth_mode_t / wifi_cipher_type_t) --------------------------------
inline const char *authName(uint8_t a)
{
    switch (a) {
        case 0: return "Open";
        case 1: return "WEP";
        case 2: return "WPA";
        case 3: return "WPA2";
        case 4: return "WPA/WPA2";
        case 5: return "WPA2-Ent";
        case 6: return "WPA3";
        case 7: return "WPA2/WPA3";
        case 8: return "WAPI";
        case 9: return "OWE";
        case 10: return "WPA3-Ent192";
        case 11: return "WPA3";
        case 12: return "WPA3 mixed";
        case 13: return "DPP";
        case 14: return "WPA3-Ent";
        case 15: return "WPA2/3-Ent";
        default: return "?";
    }
}

inline const char *cipherName(uint8_t c)
{
    switch (c) {
        case 0: return "none";
        case 1: return "WEP40";
        case 2: return "WEP104";
        case 3: return "TKIP";
        case 4: return "CCMP";
        case 5: return "TKIP+CCMP";
        case 6: return "CMAC";
        case 7: return "SMS4";
        case 8: return "GCMP";
        case 9: return "GCMP256";
        case 10: return "GMAC128";
        case 11: return "GMAC256";
        default: return "?";
    }
}

// 0 fine, 1 weak (WEP, WPA1, TKIP only), 2 open
inline int risk(uint8_t auth, uint8_t pairwise)
{
    if (auth == 0 || auth == 9) return auth == 9 ? 0 : 2;
    if (auth == 1 || auth == 2) return 1;
    if (pairwise == 3) return 1;
    return 0;
}

inline const char *riskText(int r) { return r == 2 ? "open, no encryption" : r == 1 ? "weak" : "ok"; }

inline void phyText(uint8_t f, char *out, size_t n)
{
    out[0] = 0;
    auto add = [&](const char *s) {
        if (out[0]) strncat(out, " ", n - strlen(out) - 1);
        strncat(out, s, n - strlen(out) - 1);
    };
    if (f & 1) add("b");
    if (f & 2) add("g");
    if (f & 4) add("n");
    if (f & 8) add("LR");
    if (f & 16) add("WPS");
    if (!out[0]) snprintf(out, n, "-");
}

inline int quality(int rssi) { return rssi <= -100 ? 0 : rssi >= -50 ? 100 : 2 * (rssi + 100); }

// 2.4 GHz channel centre in MHz (1-13), 2484 for 14
inline int channelMHz(int ch) { return ch == 14 ? 2484 : 2407 + 5 * ch; }

// ---- addresses --------------------------------------------------------------------------------------
inline void macStr(const uint8_t *m, char *o)
{
    snprintf(o, 18, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
}

// IPv4 as the OS hands it over: network order read as a little-endian word, so the first octet is the low byte
inline uint32_t ipMake(int a, int b, int c, int d) { return (uint32_t)a | (uint32_t)b << 8 | (uint32_t)c << 16 | (uint32_t)d << 24; }
inline void ipStr(uint32_t ip, char *o, size_t n = 16) { snprintf(o, n, "%u.%u.%u.%u", ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24); }
inline uint32_t swap32(uint32_t v) { return (v >> 24) | ((v >> 8) & 0xFF00) | ((v << 8) & 0xFF0000) | (v << 24); }

inline bool isRandomMac(const uint8_t *m) { return (m[0] & 2) != 0; } // locally administered: phones rotate these

inline int prefixLen(uint32_t mask)
{
    uint32_t m = swap32(mask);
    int n = 0;
    while (m & 0x80000000u) { n++; m <<= 1; }
    return n;
}

// Hosts to probe on our network: the first address and how many (at most 254, the /24 around our address
// when the real network is bigger). 0 when there is nothing sensible to scan.
inline int sweepRange(uint32_t ip, uint32_t mask, uint32_t *first)
{
    int p = prefixLen(mask);
    if (p < 24) p = 24;
    if (p > 30) return 0;
    uint32_t m = p == 0 ? 0 : 0xFFFFFFFFu << (32 - p);
    uint32_t net = swap32(ip) & m;
    uint32_t count = (~m) - 1; // without the network and broadcast addresses
    if (count > 254) count = 254;
    *first = swap32(net + 1);
    return (int)count;
}

inline uint32_t sweepAddr(uint32_t first, int i) { return swap32(swap32(first) + (uint32_t)i); }

// ---- services -----------------------------------------------------------------------------------------
struct PortInfo { uint16_t port; const char *name; };
static const PortInfo PORTS[] = {
    {21, "FTP"}, {22, "SSH"}, {23, "Telnet"}, {53, "DNS"}, {80, "HTTP"}, {139, "NetBIOS"}, {443, "HTTPS"}, {445, "SMB"},
    {554, "RTSP"}, {1883, "MQTT"}, {3389, "RDP"}, {5900, "VNC"}, {8080, "HTTP-alt"}, {8443, "HTTPS-alt"}, {9100, "Printer"}, {62078, "iPhone"},
};
static const int N_PORTS = sizeof(PORTS) / sizeof(PORTS[0]);

inline const char *portName(uint16_t p)
{
    for (int i = 0; i < N_PORTS; i++)
        if (PORTS[i].port == p) return PORTS[i].name;
    return "?";
}

// ---- MAC vendor: binary search in the table that travels inside the .elf (tools/gen_oui.py) ---------------
typedef bool (*ReadFn)(void *ctx, uint32_t off, void *dst, uint32_t n);

inline uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

inline bool ouiVendor(ReadFn rd, void *ctx, const uint8_t *mac, char *out, size_t n)
{
    uint8_t h[16];
    if (n < 2 || !rd(ctx, 0, h, 16) || memcmp(h, "OUI1", 4)) return false;
    uint32_t nrec = le32(h + 4), nnames = le32(h + 8), namesOff = le32(h + 12);
    uint32_t key = (uint32_t)mac[0] << 16 | mac[1] << 8 | mac[2];
    int32_t lo = 0, hi = (int32_t)nrec - 1;
    while (lo <= hi) {
        int32_t mid = lo + (hi - lo) / 2;
        uint8_t r[5];
        if (!rd(ctx, 16 + (uint32_t)mid * 5, r, 5)) return false;
        uint32_t k = (uint32_t)r[0] << 16 | r[1] << 8 | r[2];
        if (k == key) {
            uint32_t idx = r[3] | r[4] << 8;
            if (idx >= nnames) return false;
            uint8_t o[8];
            if (!rd(ctx, 16 + nrec * 5 + idx * 4, o, 8)) return false;
            uint32_t a = le32(o), b = le32(o + 4);
            if (b < a) return false;
            uint32_t len = b - a;
            if (len > n - 1) len = (uint32_t)n - 1;
            if (len && !rd(ctx, namesOff + a, out, len)) return false;
            out[len] = 0;
            return true;
        }
        if (k < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return false;
}

// ---- NetBIOS name (UDP 137): Windows, Samba, many printers and NAS answer ----------------------------------
inline int nbstatQuery(uint8_t *o) // 50 bytes
{
    static const uint8_t head[12] = {0x4E, 0x53, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0};
    memcpy(o, head, 12);
    int p = 12;
    o[p++] = 0x20;
    o[p++] = 'C'; o[p++] = 'K';
    for (int i = 0; i < 30; i++) o[p++] = 'A'; // the name "*" in NetBIOS encoding
    o[p++] = 0;
    o[p++] = 0; o[p++] = 0x21; // NBSTAT
    o[p++] = 0; o[p++] = 1;    // IN
    return p;
}

inline int nbSkipName(const uint8_t *p, int n, int pos)
{
    while (pos < n) {
        if (p[pos] == 0) return pos + 1;
        if ((p[pos] & 0xC0) == 0xC0) return pos + 2;
        pos += p[pos] + 1;
    }
    return -1;
}

// the machine's own (unique, workstation) name; false when the answer has none
inline bool nbstatName(const uint8_t *p, int n, char *out, size_t m)
{
    if (n < 14 || m < 2) return false;
    int qd = p[4] << 8 | p[5];
    int pos = 12;
    for (int i = 0; i < qd && pos >= 0; i++) pos = nbSkipName(p, n, pos), pos = pos < 0 ? -1 : pos + 4;
    if (pos < 0) return false;
    pos = nbSkipName(p, n, pos);
    if (pos < 0) return false;
    pos += 10; // type, class, ttl, rdlength
    if (pos >= n) return false;
    int cnt = p[pos++];
    for (int i = 0; i < cnt && pos + 18 <= n; i++, pos += 18) {
        uint8_t type = p[pos + 15];
        uint8_t flags = p[pos + 16];
        if (type != 0x00 || (flags & 0x80)) continue; // not a unique workstation name
        int l = 15;
        while (l > 0 && (p[pos + l - 1] == ' ' || p[pos + l - 1] == 0)) l--;
        if (l == 0) continue;
        if ((size_t)l > m - 1) l = (int)m - 1;
        memcpy(out, p + pos, l);
        out[l] = 0;
        return true;
    }
    return false;
}

// ---- HTTP banner: the Server header and the page title ------------------------------------------------------
inline const char *ifind(const char *h, const char *needle)
{
    size_t nl = strlen(needle);
    for (; *h; h++) {
        size_t i = 0;
        while (i < nl && h[i]) {
            char a = h[i], b = needle[i];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (b >= 'A' && b <= 'Z') b += 32;
            if (a != b) break;
            i++;
        }
        if (i == nl) return h;
    }
    return nullptr;
}

inline void httpInfo(const char *r, char *server, size_t sn, char *title, size_t tn)
{
    server[0] = title[0] = 0;
    const char *s = ifind(r, "\nserver:");
    if (s) {
        s += 8;
        while (*s == ' ') s++;
        size_t i = 0;
        while (*s && *s != '\r' && *s != '\n' && i + 1 < sn) server[i++] = *s++;
        server[i] = 0;
    }
    const char *t = ifind(r, "<title");
    if (t) {
        t = strchr(t, '>');
        if (t) {
            t++;
            while (*t == ' ' || *t == '\n' || *t == '\r') t++;
            size_t i = 0;
            while (*t && *t != '<' && *t != '\r' && *t != '\n' && i + 1 < tn) title[i++] = *t++;
            while (i && title[i - 1] == ' ') i--;
            title[i] = 0;
        }
    }
}

} // namespace ns
