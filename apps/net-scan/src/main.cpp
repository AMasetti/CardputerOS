// Net Scan: WiFi networks around you, the network you are on, and the devices on it.
//
//   WiFi    every access point in range: BSSID + maker, channel, signal, security, ciphers, PHY, WPS
//   Net     the network you are connected to: AP details, your IP/mask/gateway/DNS/MAC, scan range
//   Hosts   ARP sweep of your subnet: IP, MAC + maker, round trip; per host: open ports,
//           NetBIOS name, web server banner
//
// Use it on networks you own or are allowed to test. The sweep is plain ARP (what any phone does when it
// joins a network); ports are only checked on the one host you pick, with `p`.
//
// Keys:  , /  tab   ; .  move   enter  open / connect   ` del  back
//        r  scan again   c  channel chart (WiFi)   p  ports and name (host)   s  save report to SD

#include <M5Cardputer.h>
#include <cpos_keys.h>
#include <cpos_theme.h>
#include <SD.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <cpos/abi.h>
#include <stdarg.h>

#include "netscan_core.h"

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

#define NET cpos_api->net
#define NETX cpos_api->netx

static constexpr int SCREEN_W = 240;
static constexpr int SCREEN_H = 135;
static constexpr int HUD_H = 15;
static constexpr int ROW_H = 11;
static constexpr int MAX_APS = 32;
static constexpr int MAX_HOSTS = 96;
static constexpr int MAX_LINES = 28;
static constexpr int BATCH = 6;

enum Tab { T_WIFI = 0, T_NET = 1, T_HOSTS = 2 };
enum View { V_LIST, V_DETAIL, V_CHANNELS };

struct Host {
    uint32_t ip;
    uint8_t mac[6];
    int32_t rttUs;       // -1 no echo answer
    uint16_t openMask;   // bit i: ns::PORTS[i] open
    uint8_t flags;       // 1 this device, 2 gateway
    bool probed;         // vendor + echo done
    bool deep;           // ports / name / banner done
    uint8_t checked;     // ports actually tested (a check can stop early)
    bool filtered;       // two batches in a row got no answer at all: the host drops the packets
    bool stopped;        // the user pressed Esc
    char vendor[24];
    char name[18];
    char server[26];
    char title[26];
};

// --- state -------------------------------------------------------------------------------------------------
static M5Canvas canvas(&M5Cardputer.Display);
static uint16_t C_BG, C_HUD, C_TEXT, C_DIM, C_ACC, C_OK, C_WARN, C_BAD, C_SEL;

static Tab tab = T_WIFI;
static View view = V_LIST;
static bool dirty = true;
static char notice[48];
static uint32_t noticeAt;

static cpos_ap_info_t aps[MAX_APS];
static int apCount, apSel, apTop;
static bool scanning;
static uint32_t scanStart;
static bool scanned;

static cpos_net_info_t info;
static bool haveInfo;
static bool connecting;
static uint32_t connectStart;

static Host hosts[MAX_HOSTS];
static int hostCount, hostSel, hostTop;
static bool sweeping;
static int sweepPass, sweepIdx, sweepCount, probeIdx;
static uint32_t sweepFirst;

static char lineText[MAX_LINES][46];
static uint16_t lineColor[MAX_LINES];
static int lineCount, lineTop;

static File ouiFile;
static uint32_t blobBase;
static bool ouiOk;

static char httpBuf[640];
static WiFiUDP udp;

// --- helpers -----------------------------------------------------------------------------------------------
static void setNotice(const char *s)
{
    snprintf(notice, sizeof(notice), "%s", s);
    noticeAt = millis();
    dirty = true;
}

static void addLine(uint16_t color, const char *fmt, ...)
{
    if (lineCount >= MAX_LINES) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(lineText[lineCount], sizeof(lineText[0]), fmt, ap);
    va_end(ap);
    lineColor[lineCount++] = color;
}

static bool rdBlob(void *, uint32_t off, void *dst, uint32_t n)
{
    return ouiFile.seek(blobBase + off) && ouiFile.read((uint8_t *)dst, n) == n;
}

// the vendor table travels at the end of our own .elf (see tools/gen_oui.py); look for that file
static void openOui()
{
    File dir = SD.open("/apps");
    if (!dir) return;
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
        const char *n = f.name();
        size_t l = strlen(n);
        if (strncmp(n, "net-scan-", 9) != 0 || l < 5 || strcmp(n + l - 4, ".elf") != 0) continue;
        char path[80];
        snprintf(path, sizeof(path), "/apps/%s", n);
        f.close();
        ouiFile = SD.open(path);
        if (!ouiFile) return;
        uint32_t size = ouiFile.size();
        uint8_t t[8];
        if (size < 16 || !ouiFile.seek(size - 8) || ouiFile.read(t, 8) != 8 || memcmp(t + 4, "CPBL", 4) != 0) return;
        uint32_t len = ns::le32(t);
        if (len + 8 > size) return;
        blobBase = size - 8 - len;
        ouiOk = true;
        return;
    }
}

static void vendorOf(const uint8_t *mac, char *out, size_t n)
{
    out[0] = 0;
    if (ns::isRandomMac(mac)) { snprintf(out, n, "private MAC"); return; }
    if (ouiOk) ns::ouiVendor(rdBlob, nullptr, mac, out, n);
    if (!out[0]) snprintf(out, n, "unknown maker");
}

static const char *connName() { return NET.status() == 3 ? NET.ssid() : "-"; }

// --- scans ------------------------------------------------------------------------------------------------------
static void startWifiScan()
{
    if (NET.mode(1) != 0) { setNotice("WiFi radio not available"); return; }
    if (NET.scan_start(1) < 0) { setNotice("Could not start the scan"); return; }
    scanning = true;
    scanStart = millis();
    dirty = true;
}

static void collectScan()
{
    int n = NET.scan_count();
    if (n < 0) {
        if (millis() - scanStart > 12000) { scanning = false; setNotice("Scan timed out"); }
        return;
    }
    apCount = 0;
    for (int i = 0; i < n && apCount < MAX_APS; i++)
        if (NETX.scan_info(i, &aps[apCount]) == 0) apCount++;
    for (int i = 1; i < apCount; i++) { // strongest first
        cpos_ap_info_t t = aps[i];
        int j = i - 1;
        while (j >= 0 && aps[j].rssi < t.rssi) { aps[j + 1] = aps[j]; j--; }
        aps[j + 1] = t;
    }
    scanning = false;
    scanned = true;
    apSel = apTop = 0;
    dirty = true;
}

static void refreshInfo()
{
    haveInfo = NETX.info(&info) == 0;
    if (haveInfo) connecting = false;
}

static void connectSaved()
{
    if (NET.connect("", nullptr) != 0) { setNotice("No RAM for the WiFi driver"); return; }
    connecting = true;
    connectStart = millis();
    dirty = true;
}

static void addHost(uint32_t ip, const uint8_t *mac, uint8_t flags)
{
    for (int i = 0; i < hostCount; i++)
        if (hosts[i].ip == ip) return;
    if (hostCount >= MAX_HOSTS) return;
    Host &h = hosts[hostCount++];
    memset(&h, 0, sizeof(h));
    h.ip = ip;
    memcpy(h.mac, mac, 6);
    h.rttUs = -1;
    h.flags = flags;
    if (info.gw == ip) h.flags |= 2;
}

static void startSweep()
{
    refreshInfo();
    if (!haveInfo) { setNotice("Not connected"); return; }
    sweepCount = ns::sweepRange(info.ip, info.mask, &sweepFirst);
    if (!sweepCount) { setNotice("Network too small to scan"); return; }
    hostCount = hostSel = hostTop = 0;
    addHost(info.ip, info.mac, 1);
    sweeping = true;
    sweepPass = 0;
    sweepIdx = 0;
    probeIdx = 0;
    dirty = true;
}

// one batch of ARP requests, then read the neighbour table (it only holds ~10 entries)
static void sweepStep()
{
    uint32_t ips[BATCH];
    int n = 0;
    for (; sweepIdx < sweepCount && n < BATCH; sweepIdx++) {
        uint32_t ip = ns::sweepAddr(sweepFirst, sweepIdx);
        bool known = false;
        for (int i = 0; i < hostCount; i++)
            if (hosts[i].ip == ip) known = true;
        if (known) continue;
        ips[n++] = ip;
        NETX.arp_request(ip);
    }
    if (n) {
        delay(35);
        for (int i = 0; i < n; i++) {
            uint8_t mac[6];
            if (NETX.arp_lookup(ips[i], mac) == 0) addHost(ips[i], mac, 0);
        }
    }
    if (sweepIdx >= sweepCount) {
        if (++sweepPass < 2) sweepIdx = 0; // a second pass for devices that were asleep
        else sweeping = false;
    }
    dirty = true;
}

// vendor and echo for one host per call, so the screen keeps moving
static void probeStep()
{
    while (probeIdx < hostCount && hosts[probeIdx].probed) probeIdx++;
    if (probeIdx >= hostCount) return;
    Host &h = hosts[probeIdx];
    vendorOf(h.mac, h.vendor, sizeof(h.vendor));
    h.rttUs = (h.flags & 1) ? 0 : NETX.ping(h.ip, 120);
    h.probed = true;
    dirty = true;
}

static void drawHud();
static void drawMessage(const char *l1, const char *l2);

// Esc stops a long check. Polled between the steps, so the screen never sits blind for more than ~0.6 s.
static bool cancelRequested()
{
    M5Cardputer.update();
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return false;
    return keys::isBack(M5Cardputer.Keyboard.keysState());
}

static void scanProgress(const char *ip, const char *step, int done, int total)
{
    char l2[48];
    snprintf(l2, sizeof(l2), "%s  %s %d/%d", ip, step, done, total);
    canvas.fillScreen(C_BG);
    drawHud();
    drawMessage("Checking ports...", l2);
    canvas.setFont(&fonts::Font0);
    canvas.setTextDatum(bottom_center);
    canvas.setTextColor(C_DIM, C_BG);
    canvas.drawString("Esc: stop", SCREEN_W / 2, SCREEN_H - 2);
    canvas.pushSprite(0, 0);
}

static void deepScan(Host &h)
{
    char ip[16];
    ns::ipStr(h.ip, ip);
    uint16_t ports[ns::N_PORTS];
    for (int i = 0; i < ns::N_PORTS; i++) ports[i] = ns::PORTS[i].port;
    h.openMask = 0;
    h.checked = 0;
    h.filtered = h.stopped = false;
    // ports, 5 at a time (the OS opens them in parallel), with progress and Esc between batches
    int silent = 0; // batches in a row where not one port answered, neither open nor refused
    for (int base = 0; base < ns::N_PORTS; base += 5) {
        scanProgress(ip, "ports", base, ns::N_PORTS);
        int cnt = ns::N_PORTS - base < 5 ? ns::N_PORTS - base : 5;
        uint8_t st[5] = {0, 0, 0, 0, 0};
        if (NETX.tcp_scan(h.ip, ports + base, cnt, st, 600) == 0) {
            int answered = 0;
            for (int j = 0; j < cnt; j++) {
                if (st[j] == 1) h.openMask |= 1u << (base + j);
                if (st[j]) answered++;
            }
            silent = answered ? 0 : silent + 1;
        }
        h.checked = (uint8_t)(base + cnt);
        if (silent >= 2) { h.filtered = true; break; } // a host that drops packets would make every batch wait out its timeout
        if (cancelRequested()) { h.stopped = true; break; }
    }
    // NetBIOS name
    h.name[0] = 0;
    if (!h.stopped) {
        scanProgress(ip, "name", ns::N_PORTS, ns::N_PORTS);
        if (udp.begin(0)) {
            uint8_t q[64], a[200];
            int ql = ns::nbstatQuery(q);
            udp.beginPacket(IPAddress(h.ip), 137);
            udp.write(q, ql);
            udp.endPacket();
            uint32_t t0 = millis();
            while (millis() - t0 < 500) {
                int n = udp.parsePacket();
                if (n > 0) {
                    n = udp.read(a, sizeof(a));
                    if (ns::nbstatName(a, n, h.name, sizeof(h.name))) break;
                }
                if (cancelRequested()) { h.stopped = true; break; }
                delay(15);
            }
            udp.stop();
        }
    }
    // web server banner (plain HTTP only: no TLS here)
    h.server[0] = h.title[0] = 0;
    for (int i = 0; i < ns::N_PORTS && !h.stopped; i++) {
        if (!(h.openMask & (1u << i))) continue;
        uint16_t p = ns::PORTS[i].port;
        if (p != 80 && p != 8080) continue;
        scanProgress(ip, "web", i, ns::N_PORTS);
        int n = NETX.tcp_banner(h.ip, p, "GET / HTTP/1.0\r\nHost: scan\r\nConnection: close\r\n\r\n", httpBuf, sizeof(httpBuf), 900);
        if (n > 0) ns::httpInfo(httpBuf, h.server, sizeof(h.server), h.title, sizeof(h.title));
        if (h.server[0] || h.title[0]) break;
    }
    h.deep = true;
}

// --- detail pages ------------------------------------------------------------------------------------------------------
static void apLines(const cpos_ap_info_t &a, bool connected)
{
    char s[20], v[24], p[24];
    ns::macStr(a.bssid, s);
    vendorOf(a.bssid, v, sizeof(v));
    addLine(C_ACC, "%s", a.ssid[0] ? a.ssid : "<hidden network>");
    addLine(C_TEXT, "BSSID  %s", s);
    addLine(C_DIM, "Maker  %s", v);
    addLine(C_TEXT, "Chan   %d (%d MHz)%s", a.channel, ns::channelMHz(a.channel), a.second == 1 ? " +40 above" : a.second == 2 ? " +40 below" : "");
    addLine(C_TEXT, "Signal %d dBm  %d%%", a.rssi, ns::quality(a.rssi));
    int r = ns::risk(a.authmode, a.pairwise);
    addLine(r == 0 ? C_OK : r == 1 ? C_WARN : C_BAD, "Secur. %s (%s)", ns::authName(a.authmode), ns::riskText(r));
    addLine(C_TEXT, "Cipher %s / group %s", ns::cipherName(a.pairwise), ns::cipherName(a.group));
    ns::phyText(a.flags, p, sizeof(p));
    addLine(C_TEXT, "PHY    %s", p);
    if (a.country[0]) addLine(C_TEXT, "Country %s", a.country);
    if (connected) addLine(C_OK, "You are connected to this AP");
}

static void buildApDetail(int i)
{
    lineCount = lineTop = 0;
    bool conn = haveInfo && memcmp(info.ap.bssid, aps[i].bssid, 6) == 0;
    apLines(aps[i], conn);
}

static void buildNetDetail()
{
    lineCount = lineTop = 0;
    refreshInfo();
    if (!haveInfo) return;
    apLines(info.ap, false);
    char s[20], v[24], ip[16], m[16];
    addLine(C_ACC, "-- this device --");
    ns::ipStr(info.ip, ip);
    ns::ipStr(info.mask, m);
    addLine(C_TEXT, "IP     %s/%d", ip, ns::prefixLen(info.mask));
    addLine(C_TEXT, "Mask   %s", m);
    ns::macStr(info.mac, s);
    addLine(C_TEXT, "MAC    %s", s);
    if (info.hostname[0]) addLine(C_TEXT, "Name   %s", info.hostname);
    addLine(C_ACC, "-- network --");
    ns::ipStr(info.gw, ip);
    addLine(C_TEXT, "Gateway %s", ip);
    uint8_t gm[6];
    NETX.arp_request(info.gw);
    delay(40);
    if (NETX.arp_lookup(info.gw, gm) == 0) {
        ns::macStr(gm, s);
        vendorOf(gm, v, sizeof(v));
        addLine(C_TEXT, "  MAC  %s", s);
        addLine(C_DIM, "  Maker %s", v);
    }
    ns::ipStr(info.dns1, ip);
    addLine(C_TEXT, "DNS 1  %s", ip);
    if (info.dns2) { ns::ipStr(info.dns2, ip); addLine(C_TEXT, "DNS 2  %s", ip); }
    ns::ipStr(NET.broadcast_ip(), ip);
    addLine(C_TEXT, "Broadcast %s", ip);
    uint32_t first;
    int n = ns::sweepRange(info.ip, info.mask, &first);
    if (n) {
        char a[16], b[16];
        ns::ipStr(first, a);
        ns::ipStr(ns::sweepAddr(first, n - 1), b);
        addLine(C_DIM, "Scan range %s - %s", a, b);
    }
}

static void buildHostDetail(const Host &h)
{
    lineCount = lineTop = 0;
    char s[20], ip[16];
    ns::ipStr(h.ip, ip);
    addLine(C_ACC, "%s%s", ip, (h.flags & 1) ? "  (this device)" : (h.flags & 2) ? "  (gateway)" : "");
    ns::macStr(h.mac, s);
    addLine(C_TEXT, "MAC    %s", s);
    addLine(C_TEXT, "Maker  %s", h.vendor[0] ? h.vendor : "...");
    if (ns::isRandomMac(h.mac)) addLine(C_DIM, "Private MAC: phones/PCs rotate it");
    if (h.rttUs >= 0) addLine(C_TEXT, "Ping   %d.%d ms", (int)(h.rttUs / 1000), (int)(h.rttUs % 1000) / 100);
    else addLine(C_DIM, "Ping   no answer (ICMP blocked?)");
    if (!h.deep) {
        addLine(C_DIM, "p: ports, name and web banner");
        return;
    }
    if (h.name[0]) addLine(C_TEXT, "Name   %s", h.name);
    if (h.server[0]) addLine(C_TEXT, "Server %s", h.server);
    if (h.title[0]) addLine(C_TEXT, "Page   %s", h.title);
    int open = 0;
    for (int i = 0; i < ns::N_PORTS; i++)
        if (h.openMask & (1u << i)) {
            open++;
            addLine(C_WARN, "Open   %u %s", (unsigned)ns::PORTS[i].port, ns::PORTS[i].name);
        }
    if (!open) {
        if (h.filtered) addLine(C_WARN, "No answer from %d ports: filtered", h.checked);
        else addLine(C_OK, "No open ports among %d checked", h.checked);
    }
    if (h.stopped) addLine(C_DIM, "Stopped with Esc: partial result");
}

// --- report on the SD card ---------------------------------------------------------------------------------------------------
static void saveReport()
{
    refreshInfo();
    SD.mkdir("/netscan");
    char name[48], safe[24];
    snprintf(safe, sizeof(safe), "%s", haveInfo && info.ap.ssid[0] ? info.ap.ssid : "scan");
    for (char *c = safe; *c; c++)
        if (!((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z'))) *c = '_';
    snprintf(name, sizeof(name), "/netscan/%s.txt", safe);
    File f = SD.open(name, FILE_WRITE);
    if (!f) { setNotice("Cannot write to the SD card"); return; }
    f.printf("Net Scan %s\n\n", APP_VERSION);
    if (haveInfo) {
        f.println("== Connected network ==");
        int save = lineCount;
        buildNetDetail();
        for (int i = 0; i < lineCount; i++) f.println(lineText[i]);
        lineCount = save;
        f.println();
    }
    if (scanned) {
        f.println("== WiFi networks in range ==");
        for (int i = 0; i < apCount; i++) {
            char s[20], v[24], p[24];
            ns::macStr(aps[i].bssid, s);
            vendorOf(aps[i].bssid, v, sizeof(v));
            ns::phyText(aps[i].flags, p, sizeof(p));
            f.printf("%-24s %s ch%-2d %4d dBm %-10s %s/%s  %s  [%s]\n", aps[i].ssid[0] ? aps[i].ssid : "<hidden>", s, aps[i].channel, aps[i].rssi,
                     ns::authName(aps[i].authmode), ns::cipherName(aps[i].pairwise), ns::cipherName(aps[i].group), p, v);
        }
        f.println();
    }
    if (hostCount) {
        f.println("== Hosts ==");
        for (int i = 0; i < hostCount; i++) {
            const Host &h = hosts[i];
            char s[20], ip[16];
            ns::macStr(h.mac, s);
            ns::ipStr(h.ip, ip);
            f.printf("%-15s %s  %-22s ", ip, s, h.vendor);
            if (h.rttUs >= 0) f.printf("%d.%d ms", (int)(h.rttUs / 1000), (int)(h.rttUs % 1000) / 100);
            else f.print("no ping");
            if (h.name[0]) f.printf("  name=%s", h.name);
            if (h.server[0]) f.printf("  server=%s", h.server);
            if (h.title[0]) f.printf("  page=\"%s\"", h.title);
            if (h.deep) {
                f.print("  ports=");
                bool any = false;
                for (int k = 0; k < ns::N_PORTS; k++)
                    if (h.openMask & (1u << k)) { f.printf("%s%u", any ? "," : "", (unsigned)ns::PORTS[k].port); any = true; }
                if (!any) f.print("none");
            }
            f.println();
        }
    }
    f.close();
    char m[48];
    snprintf(m, sizeof(m), "Saved %s", name);
    setNotice(m);
}

// --- drawing ---------------------------------------------------------------------------------------------------------------------
static void text(const char *s, int x, int y, uint16_t c, uint16_t bg)
{
    canvas.setTextDatum(top_left);
    canvas.setTextColor(c, bg);
    canvas.drawString(s, x, y);
}

static void drawHud()
{
    const cpos_theme_t t = cpos::theme();
    canvas.fillRect(0, 0, SCREEN_W, HUD_H, t.bar);
    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(1);
    static const char *names[3] = {"WiFi", "Net", "Hosts"};
    int x = 6;
    for (int i = 0; i < 3; i++) {
        text(names[i], x, 4, i == tab ? t.bar_ink : cpos::mix(t.bar, t.bar_ink, 55), t.bar);
        if (i == tab) canvas.fillRect(x, 13, (int)strlen(names[i]) * 6, 2, t.bar_ink);
        x += (int)strlen(names[i]) * 6 + 14;
    }
    canvas.setTextDatum(top_right);
    canvas.setTextColor(cpos::mix(t.bar, t.bar_ink, 70), t.bar);
    canvas.drawString("v" APP_VERSION, SCREEN_W - 4, 4);
}

static void drawFooter(const char *hint)
{
    canvas.setFont(&fonts::Font0);
    canvas.fillRect(0, SCREEN_H - 11, SCREEN_W, 11, C_HUD);
    if (notice[0] && millis() - noticeAt < 3500) text(notice, 4, SCREEN_H - 9, C_WARN, C_HUD);
    else text(hint, 4, SCREEN_H - 9, C_DIM, C_HUD);
}

static void drawMessage(const char *l1, const char *l2)
{
    canvas.setFont(&fonts::Font0);
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(C_TEXT, C_BG);
    canvas.drawString(l1, SCREEN_W / 2, 55);
    canvas.setTextColor(C_DIM, C_BG);
    canvas.drawString(l2, SCREEN_W / 2, 72);
}

static void drawLines()
{
    int rows = (SCREEN_H - HUD_H - 12) / ROW_H;
    if (lineTop > lineCount - rows) lineTop = lineCount - rows;
    if (lineTop < 0) lineTop = 0;
    for (int r = 0; r < rows && lineTop + r < lineCount; r++) text(lineText[lineTop + r], 4, HUD_H + 3 + r * ROW_H, lineColor[lineTop + r], C_BG);
    if (lineCount > rows) { // scroll bar
        int h = (SCREEN_H - HUD_H - 14) * rows / lineCount;
        int y = HUD_H + 2 + (SCREEN_H - HUD_H - 14 - h) * lineTop / (lineCount - rows);
        canvas.fillRect(SCREEN_W - 3, y, 2, h, C_DIM);
    }
}

static void drawWifi()
{
    if (view == V_DETAIL) { drawLines(); drawFooter("; . scroll  s save  ` back"); return; }
    if (view == V_CHANNELS) {
        int base = HUD_H + 8, h = SCREEN_H - HUD_H - 34, bw = 16;
        int own = haveInfo ? info.ap.channel : 0;
        for (int ch = 1; ch <= 13; ch++) {
            int n = 0, best = -100;
            for (int i = 0; i < apCount; i++)
                if (aps[i].channel == ch) { n++; if (aps[i].rssi > best) best = aps[i].rssi; }
            int x = 8 + (ch - 1) * (bw + 1);
            int bh = n ? 6 + ns::quality(best) * (h - 6) / 100 : 0;
            canvas.fillRect(x, base + h - bh, bw, bh, ch == own ? C_OK : n > 2 ? C_WARN : C_ACC);
            char b[8];
            snprintf(b, sizeof(b), "%d", ch);
            text(b, x + (ch < 10 ? 5 : 2), base + h + 3, ch == own ? C_OK : C_DIM, C_BG);
            if (n) { snprintf(b, sizeof(b), "%d", n); text(b, x + (n < 10 ? 5 : 2), base + h - bh - 9, C_TEXT, C_BG); }
        }
        drawFooter("bar height = strongest AP  c back");
        return;
    }
    if (scanning) { drawMessage("Scanning...", "looking for access points"); drawFooter("` cancel"); return; }
    if (!scanned) { drawMessage("No scan yet", "r: scan the air"); drawFooter(", / tab   r scan"); return; }
    if (apCount == 0) { drawMessage("No networks found", "r: scan again"); drawFooter(", / tab   r scan"); return; }
    int rows = (SCREEN_H - HUD_H - 12) / ROW_H;
    if (apSel < apTop) apTop = apSel;
    if (apSel >= apTop + rows) apTop = apSel - rows + 1;
    for (int r = 0; r < rows && apTop + r < apCount; r++) {
        int i = apTop + r, y = HUD_H + 3 + r * ROW_H;
        const cpos_ap_info_t &a = aps[i];
        if (i == apSel) canvas.fillRect(0, y - 1, SCREEN_W, ROW_H, C_SEL);
        int rk = ns::risk(a.authmode, a.pairwise);
        char b[48];
        snprintf(b, sizeof(b), "%-15.15s %2d %4d %-9.9s", a.ssid[0] ? a.ssid : "<hidden>", a.channel, a.rssi, ns::authName(a.authmode));
        text(b, 4, y, i == apSel ? C_TEXT : rk == 2 ? C_BAD : rk == 1 ? C_WARN : C_TEXT, i == apSel ? C_SEL : C_BG);
        if (haveInfo && memcmp(info.ap.bssid, a.bssid, 6) == 0) text("*", SCREEN_W - 9, y, C_OK, i == apSel ? C_SEL : C_BG);
    }
    char f[48];
    snprintf(f, sizeof(f), "%d APs  enter detail  c chart  r scan", apCount);
    drawFooter(f);
}

static void drawNet()
{
    if (!haveInfo) {
        if (connecting) drawMessage("Connecting...", "using the saved network");
        else drawMessage("Not connected", "enter: join the saved network");
        drawFooter(", / tab   enter connect");
        return;
    }
    drawLines();
    drawFooter("; . scroll  r refresh  s save");
}

static void drawHosts()
{
    if (!haveInfo) { drawMessage("Not connected", "go to the Net tab and connect"); drawFooter(", / tab"); return; }
    if (view == V_DETAIL) { drawLines(); drawFooter("p ports  s save  ` back"); return; }
    if (hostCount == 0 && !sweeping) { drawMessage("No scan yet", "r: look for devices on this network"); drawFooter(", / tab   r scan"); return; }
    int rows = (SCREEN_H - HUD_H - 12) / ROW_H - (sweeping ? 1 : 0);
    if (hostSel < hostTop) hostTop = hostSel;
    if (hostSel >= hostTop + rows) hostTop = hostSel - rows + 1;
    for (int r = 0; r < rows && hostTop + r < hostCount; r++) {
        int i = hostTop + r, y = HUD_H + 3 + r * ROW_H;
        const Host &h = hosts[i];
        if (i == hostSel) canvas.fillRect(0, y - 1, SCREEN_W, ROW_H, C_SEL);
        char ip[16], rt[8], b[48];
        ns::ipStr(h.ip, ip);
        if (!h.probed) snprintf(rt, sizeof(rt), "..");
        else if (h.rttUs < 0) snprintf(rt, sizeof(rt), "-");
        else snprintf(rt, sizeof(rt), "%d.%dms", (int)(h.rttUs / 1000), (int)(h.rttUs % 1000) / 100);
        const char *who = h.name[0] ? h.name : h.vendor[0] ? h.vendor : "";
        snprintf(b, sizeof(b), "%-15s %-14.14s %5s", ip, (h.flags & 1) ? "this device" : (h.flags & 2) && !h.name[0] ? "gateway" : who, rt);
        text(b, 4, y, i == hostSel ? C_TEXT : (h.flags & 3) ? C_ACC : C_TEXT, i == hostSel ? C_SEL : C_BG);
    }
    if (sweeping) {
        int total = sweepCount * 2, done = sweepPass * sweepCount + sweepIdx;
        int w = (SCREEN_W - 8) * done / (total ? total : 1);
        canvas.drawRect(4, SCREEN_H - 24, SCREEN_W - 8, 7, C_DIM);
        canvas.fillRect(4, SCREEN_H - 24, w, 7, C_ACC);
    }
    char f[48];
    snprintf(f, sizeof(f), "%d hosts  enter detail  r scan  s save", hostCount);
    drawFooter(f);
}

static void render()
{
    canvas.fillScreen(C_BG);
    drawHud();
    if (tab == T_WIFI) drawWifi();
    else if (tab == T_NET) drawNet();
    else drawHosts();
    canvas.pushSprite(0, 0);
}

// --- input -----------------------------------------------------------------------------------------------------------------------
static bool hasChar(const Keyboard_Class::KeysState &ks, char c)
{
    for (char k : ks.word)
        if (k == c) return true;
    return false;
}

static void switchTab(int d)
{
    tab = (Tab)((tab + d + 3) % 3);
    view = V_LIST;
    if (tab == T_NET) { refreshInfo(); if (haveInfo) buildNetDetail(); }
    if (tab == T_HOSTS) refreshInfo();
    dirty = true;
}

static void move(int d)
{
    if (view == V_DETAIL || (tab == T_NET && haveInfo)) {
        lineTop += d;
        if (lineTop < 0) lineTop = 0;
    } else if (tab == T_WIFI && apCount) {
        apSel = (apSel + d + apCount) % apCount;
    } else if (tab == T_HOSTS && hostCount) {
        hostSel = (hostSel + d + hostCount) % hostCount;
    }
}

static void handleKeys()
{
    M5Cardputer.update();
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
    auto ks = M5Cardputer.Keyboard.keysState();
    dirty = true;
    bool back = keys::isBack(ks);
    if (back) {
        if (scanning && view == V_LIST) { scanning = false; return; }
        if (view != V_LIST) view = V_LIST;
        return;
    }
    if (hasChar(ks, ';')) { move(-1); return; }
    if (hasChar(ks, '.')) { move(1); return; }
    if (view == V_LIST && hasChar(ks, ',')) { switchTab(-1); return; }
    if (view == V_LIST && hasChar(ks, '/')) { switchTab(1); return; }
    if (hasChar(ks, 's')) { saveReport(); return; }
    if (ks.enter) {
        if (tab == T_WIFI && view == V_LIST && apCount) { buildApDetail(apSel); view = V_DETAIL; }
        else if (tab == T_HOSTS && view == V_LIST && hostCount) {
            Host &h = hosts[hostSel];
            if (!h.probed) { vendorOf(h.mac, h.vendor, sizeof(h.vendor)); }
            buildHostDetail(h);
            view = V_DETAIL;
        } else if (tab != T_WIFI && !haveInfo && !connecting) connectSaved();
        return;
    }
    if (hasChar(ks, 'r')) {
        if (tab == T_WIFI && view == V_LIST) startWifiScan();
        else if (tab == T_NET) { refreshInfo(); if (haveInfo) buildNetDetail(); else if (!connecting) connectSaved(); }
        else if (tab == T_HOSTS && view == V_LIST && !sweeping) startSweep();
        return;
    }
    if (hasChar(ks, 'c') && tab == T_WIFI) { view = view == V_CHANNELS ? V_LIST : V_CHANNELS; return; }
    if (hasChar(ks, 'p') && tab == T_HOSTS && view == V_DETAIL) {
        Host &h = hosts[hostSel];
        char ip[16];
        ns::ipStr(h.ip, ip);
        canvas.fillScreen(C_BG);
        drawHud();
        drawMessage("Checking ports...", ip);
        canvas.pushSprite(0, 0);
        deepScan(h);
        buildHostDetail(h);
    }
}

void setup()
{
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    M5Cardputer.Display.setRotation(1);
    canvas.setColorDepth(16);
    canvas.createSprite(SCREEN_W, SCREEN_H);

    const cpos_theme_t thm = cpos::theme();  // colores elegidos en System > Appearance
    C_BG = thm.bg;
    C_HUD = thm.panel;
    C_TEXT = thm.txt;
    C_DIM = thm.dim;
    C_ACC = thm.acc;
    C_OK = thm.ok;
    C_WARN = thm.warn;
    C_BAD = thm.err;
    C_SEL = thm.sel;

    openOui();
    NET.mode(1);
    refreshInfo();
    if (!haveInfo) connectSaved();
    startWifiScan();
    render();
}

void loop()
{
    handleKeys();
    uint32_t now = millis();
    if (scanning) collectScan();
    if (connecting) {
        if (NET.status() == 3) { refreshInfo(); if (tab == T_NET && haveInfo) buildNetDetail(); dirty = true; }
        else if (now - connectStart > 15000) { connecting = false; setNotice("Could not connect (System > WiFi)"); }
        dirty = true;
    }
    if (sweeping) sweepStep();
    else if (tab == T_HOSTS && probeIdx < hostCount) probeStep();
    if (notice[0] && now - noticeAt > 3500) { notice[0] = 0; dirty = true; }
    if (dirty) {
        dirty = false;
        render();
    }
    delay(8);
}
