/* WiFi + sockets. The OS owns the radio: connection state survives app changes. */
#include "app_ctx.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_net_stack.h"
#include "esp_timer.h"
#include "lwip/etharp.h"
#include "lwip/netif.h"
#include "lwip/tcpip.h"
#include "esp_wifi.h"
#include "freertos/event_groups.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "esp_sntp.h"
#include "nvs.h"
#include "wifi_store.h"
#include "pet.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *TAG = "net";
static bool s_inited;
static EventGroupHandle_t s_ev;
#define EV_GOT_IP BIT0
#define EV_FAIL BIT1
#define EV_SCAN BIT2
static volatile int s_status = 0; /* Arduino wl_status_t: 0 idle, 1 no ssid, 3 connected, 4 failed, 6 disconnected */
static int s_retry;
static int s_want;                /* a connect attempt is in progress */
static char s_cur_ssid[33];
static uint32_t s_ip;
static uint32_t s_mask;
static wifi_ap_record_t s_aps[32];
static int s_ap_count = -1;

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    if (base == WIFI_EVENT) {
        switch (id) {
            case WIFI_EVENT_STA_DISCONNECTED:
                s_ip = 0;
                s_status = 6;
                if (s_want && s_retry < 3) {
                    s_retry++;
                    esp_wifi_connect();
                } else if (s_want) {
                    s_want = 0;
                    s_status = 4;
                    xEventGroupSetBits(s_ev, EV_FAIL);
                }
                break;
            case WIFI_EVENT_SCAN_DONE: {
                uint16_t n = 32;
                if (esp_wifi_scan_get_ap_records(&n, s_aps) != ESP_OK) n = 0;
                s_ap_count = n;
                xEventGroupSetBits(s_ev, EV_SCAN);
                break;
            }
            default: break;
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = data;
        s_ip = e->ip_info.ip.addr;
        s_mask = e->ip_info.netmask.addr;
        s_status = 3;
        s_want = 0;
        xEventGroupSetBits(s_ev, EV_GOT_IP);
    }
}

/* 0 when the radio is up. Never aborts: with too little RAM left (an app holding big buffers) the
   WiFi driver cannot start, and the caller gets an error instead of a crash. */
int cpos_wifi_ensure(void) {
    if (s_inited) return 0;
#ifdef CONFIG_CPOS_EMULATOR
    /* no radio in the emulator: pretend it is up and let scans return fake networks */
    if (!s_ev) s_ev = xEventGroupCreate();
    s_inited = true;
    return 0;
#endif
    size_t free_int = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (free_int < 50 * 1024) {
        ESP_LOGW(TAG, "not starting WiFi: %u bytes free", (unsigned)free_int);
        return -1;
    }
    static bool base_done; /* netif, event loop and handlers outlive a cpos_wifi_stop() */
    if (!base_done) {
        s_ev = xEventGroupCreate();
        esp_netif_init();
        esp_event_loop_create_default();
        esp_netif_create_default_wifi_sta();
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL);
        base_done = true;
    }
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable = 0;
    esp_err_t e = esp_wifi_init(&cfg);
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "esp_wifi_init: %s (free %u)", esp_err_to_name(e), (unsigned)free_int);
        return -1;
    }
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_wifi_set_mode(WIFI_MODE_STA);
    e = esp_wifi_start();
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "esp_wifi_start: %s", esp_err_to_name(e));
        esp_wifi_deinit();
        return -1;
    }
    s_inited = true;
    return 0;
}

void cpos_wifi_stop(void) {
    if (!s_inited) return;
    esp_wifi_stop();
    esp_wifi_deinit();
    s_inited = false;
    s_status = 0;
    s_ip = 0;
}

int cpos_wifi_scan_blocking(cpos_scan_t *out, int max) {
    if (cpos_wifi_ensure()) return 0;
    xEventGroupClearBits(s_ev, EV_SCAN);
    s_ap_count = -1;
    wifi_scan_config_t sc = {.show_hidden = false};
    if (esp_wifi_scan_start(&sc, false) != ESP_OK) return 0;
    xEventGroupWaitBits(s_ev, EV_SCAN, pdTRUE, pdFALSE, pdMS_TO_TICKS(8000));
    int n = 0;
    for (int i = 0; i < s_ap_count && n < max; i++) {
        const char *ss = (const char *)s_aps[i].ssid;
        if (!ss[0]) continue;
        bool dup = false;
        for (int j = 0; j < n; j++) if (strcmp(out[j].ssid, ss) == 0) dup = true;
        if (dup) continue;
        strlcpy(out[n].ssid, ss, 33);
        out[n].rssi = s_aps[i].rssi;
        out[n].open = s_aps[i].authmode == WIFI_AUTH_OPEN;
        out[n].channel = s_aps[i].primary;
        memcpy(out[n].bssid, s_aps[i].bssid, 6);
        n++;
    }
    return n;
}

int cpos_wifi_connect(const char *ssid, const char *pass, int timeout_ms) {
    if (cpos_wifi_ensure()) return -1;
    wifi_config_t wc = {0};
    strlcpy((char *)wc.sta.ssid, ssid, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, pass ? pass : "", sizeof(wc.sta.password));
    wc.sta.threshold.authmode = (pass && pass[0]) ? WIFI_AUTH_WEP : WIFI_AUTH_OPEN;
    wc.sta.pmf_cfg.capable = true;
    s_want = 0;
    esp_wifi_disconnect();
    xEventGroupClearBits(s_ev, EV_GOT_IP | EV_FAIL);
    s_retry = 0;
    s_want = 1;
    strlcpy(s_cur_ssid, ssid, sizeof(s_cur_ssid));
    esp_wifi_set_config(WIFI_IF_STA, &wc);
    esp_wifi_connect();
    if (timeout_ms <= 0) return 0;
    EventBits_t b = xEventGroupWaitBits(s_ev, EV_GOT_IP | EV_FAIL, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms));
    if (b & EV_GOT_IP) return 0;
    s_want = 0;
    return -1;
}

/* The "current" network (keys ssid/pass) is the one the boot-time background connect joins. The list of
   remembered networks (blob "nets") lets the user switch back to any of them. Both live in namespace
   "wifi"; only the UI task writes them. */
static void save_current(const char *ssid, const char *pass) {
    nvs_handle_t h;
    if (nvs_open("wifi", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_str(h, "ssid", ssid);
    nvs_set_str(h, "pass", pass ? pass : "");
    nvs_commit(h);
    nvs_close(h);
}

int cpos_wifi_load(char *ssid, char *pass) {
    nvs_handle_t h;
    if (nvs_open("wifi", NVS_READONLY, &h) != ESP_OK) return -1;
    size_t a = 33, b = 65;
    int rc = 0;
    if (nvs_get_str(h, "ssid", ssid, &a) != ESP_OK || !ssid[0]) rc = -1;
    if (nvs_get_str(h, "pass", pass, &b) != ESP_OK) pass[0] = 0;
    nvs_close(h);
    return rc;
}

static ws_list_t s_ws;
static bool s_ws_loaded;

static void ws_persist(void) {
    nvs_handle_t h;
    if (nvs_open("wifi", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "nets", &s_ws, sizeof(s_ws));
    nvs_commit(h);
    nvs_close(h);
}

/* loads the list once; a network saved before this list existed is carried over */
const ws_list_t *cpos_wifi_saved(void) {
    if (s_ws_loaded) return &s_ws;
    ws_init(&s_ws);
    nvs_handle_t h;
    if (nvs_open("wifi", NVS_READONLY, &h) == ESP_OK) {
        size_t len = sizeof(s_ws);
        if (nvs_get_blob(h, "nets", &s_ws, &len) != ESP_OK || !ws_valid(&s_ws, len)) ws_init(&s_ws);
        nvs_close(h);
    }
    if (s_ws.n == 0) {
        char ssid[33], pass[65];
        if (cpos_wifi_load(ssid, pass) == 0) {
            ws_upsert(&s_ws, ssid, pass, NULL, 0);
            ws_persist();
        }
    }
    s_ws_loaded = true;
    return &s_ws;
}

/* remembers a network that just connected (or was just joined) and makes it the current one; the router's
   BSSID and channel are taken from the live connection */
void cpos_wifi_save(const char *ssid, const char *pass) {
    save_current(ssid, pass);
    cpos_wifi_saved();
    uint8_t bssid[6];
    const uint8_t *bp = NULL;
    uint8_t ch = 0;
#ifndef CONFIG_CPOS_EMULATOR
    wifi_ap_record_t ap;
    if (s_inited && esp_wifi_sta_get_ap_info(&ap) == ESP_OK && strcmp((const char *)ap.ssid, ssid) == 0) {
        memcpy(bssid, ap.bssid, 6);
        bp = bssid;
        ch = ap.primary;
    }
#endif
    ws_upsert(&s_ws, ssid, pass, bp, ch);
    ws_persist();
}

/* forgets a network; if it was the current one, the most recent remaining network takes its place so the
   background connect does not rejoin it */
void cpos_wifi_forget(const char *ssid) {
    cpos_wifi_saved();
    int i = ws_find(&s_ws, ssid);
    if (i < 0) return;
    ws_remove(&s_ws, i);
    ws_persist();
    char cur[33], pass[65];
    if (cpos_wifi_load(cur, pass) != 0 || strcmp(cur, ssid) != 0) return;
    nvs_handle_t h;
    if (nvs_open("wifi", NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_key(h, "ssid");
        nvs_erase_key(h, "pass");
        nvs_commit(h);
        nvs_close(h);
    }
    if (s_ws.n) {
        int order[WS_MAX];
        ws_order(&s_ws, order);
        save_current(s_ws.e[order[0]].ssid, s_ws.e[order[0]].pass);
    }
}

const char *cpos_wifi_current_ssid(void) { return s_cur_ssid; }

int cpos_wifi_autoconnect(int timeout_ms) {
    char ssid[33], pass[65];
    if (cpos_wifi_is_connected()) return 0;
    if (cpos_wifi_load(ssid, pass)) return -1;
    return cpos_wifi_connect(ssid, pass, timeout_ms);
}

int cpos_wifi_is_connected(void) { return s_inited && s_status == 3 && s_ip != 0; }

/* ---- clock ------------------------------------------------------------------------------- */
/* Local time = UTC + offset in hours, saved in NVS ("sys"/"utc_off"); Argentina by default. */
int cpos_time_offset(void) {
    nvs_handle_t h;
    int32_t v = -3;
    if (nvs_open("sys", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_i32(h, "utc_off", &v);
        nvs_close(h);
    }
    return v;
}

void cpos_time_set_offset(int hours) {
    nvs_handle_t h;
    if (hours != cpos_time_offset() && nvs_open("sys", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_i32(h, "utc_off", hours);
        nvs_commit(h);
        nvs_close(h);
    }
    /* POSIX TZ counts the other way round: UTC-3 is "<-03>3" */
    char tz[24];
    snprintf(tz, sizeof(tz), "<%+03d>%d", hours, -hours);
    setenv("TZ", tz, 1);
    tzset();
}

int cpos_time_valid(void) { return time(NULL) > 1735689600; /* after 2025-01-01: synced */ }

static void time_sync_start(void) {
    if (esp_sntp_enabled()) {
        esp_sntp_restart();
        return;
    }
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_setservername(1, "time.google.com");
    esp_sntp_init();
}

/* Connects to the saved network and fetches the time without holding up the caller. */
static volatile int s_bg_running;
static void bg_task(void *arg) {
    if (cpos_wifi_autoconnect(15000) == 0) {
        time_sync_start();
        ESP_LOGI(TAG, "online, syncing time");
    }
    s_bg_running = 0;
    vTaskDelete(NULL);
}

void cpos_net_background_connect(void) {
    if (s_bg_running) return;
    char ssid[33], pass[65];
    if (cpos_wifi_load(ssid, pass)) return; /* nothing saved: stay offline */
    if (cpos_wifi_is_connected()) {
        if (!cpos_time_valid()) time_sync_start();
        return;
    }
    s_bg_running = 1;
    if (xTaskCreate(bg_task, "netbg", 4096, NULL, 3, NULL) != pdPASS) s_bg_running = 0;
}

int cpos_net_background_busy(void) { return s_bg_running; }

/* ---- app-facing API ----------------------------------------------------------------- */
#define NEED_WIFI(ret) do { if (!cpos_has_perm(CPOS_PERM_WIFI)) return ret; cpos_check_exit(); } while (0)

static int n_mode(int sta) {
    NEED_WIFI(-1);
    if (sta) return cpos_wifi_ensure() ? -1 : 0;
    /* off: release the driver's RAM (~50 KB); not while the background connect is using it */
    if (cpos_net_background_busy()) return -1;
    cpos_wifi_stop();
    return 0;
}
static int n_scan_start(int async) {
    NEED_WIFI(-1);
    if (cpos_wifi_ensure()) return -1;
#ifdef CONFIG_CPOS_EMULATOR
    memset(s_aps, 0, sizeof(s_aps));
    strcpy((char *)s_aps[0].ssid, "JumpingSumo_a1b2c3"); s_aps[0].rssi = -48; s_aps[0].primary = 6;
    strcpy((char *)s_aps[1].ssid, "HomeWifi"); s_aps[1].rssi = -60; s_aps[1].authmode = WIFI_AUTH_WPA2_PSK;
    strcpy((char *)s_aps[2].ssid, "JumpingSumo_9f8e7d"); s_aps[2].rssi = -71; s_aps[2].primary = 11;
    s_ap_count = 3;
    return async ? 0 : 3;
#endif
    xEventGroupClearBits(s_ev, EV_SCAN);
    s_ap_count = -1;
    wifi_scan_config_t sc = {.show_hidden = false};
    if (esp_wifi_scan_start(&sc, false) != ESP_OK) return -1;
    cpos_pet_event(PE_WIFI);
    if (async) return 0;
    xEventGroupWaitBits(s_ev, EV_SCAN, pdTRUE, pdFALSE, pdMS_TO_TICKS(8000));
    return s_ap_count < 0 ? 0 : s_ap_count;
}
static int n_scan_count(void) { return cpos_has_perm(CPOS_PERM_WIFI) ? s_ap_count : -1; }
static int n_scan_get(int i, cpos_ap_t *o) {
    if (!cpos_has_perm(CPOS_PERM_WIFI) || i < 0 || i >= s_ap_count) return -1;
    strlcpy(o->ssid, (const char *)s_aps[i].ssid, 33);
    o->rssi = s_aps[i].rssi;
    o->auth_open = s_aps[i].authmode == WIFI_AUTH_OPEN;
    o->channel = s_aps[i].primary;
    return 0;
}
static void n_scan_clear(void) { s_ap_count = -1; }
static int n_connect(const char *ssid, const char *pass) {
    NEED_WIFI(-1);
    if (!ssid || !ssid[0]) { /* the network saved in System > WiFi, in the background */
        if (cpos_wifi_is_connected()) return 0;
        if (cpos_wifi_ensure()) return -1; /* not enough RAM for the driver */
        cpos_net_background_connect();
        return 0;
    }
    return cpos_wifi_connect(ssid, pass, 0);
}

static int n_resolve(const char *host, uint32_t *ip) {
    NEED_WIFI(-1);
    if (!host || !ip || !cpos_wifi_is_connected()) return -1;
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM}, *res = NULL;
    if (lwip_getaddrinfo(host, NULL, &hints, &res) != 0 || !res) return -1;
    *ip = ((struct sockaddr_in *)res->ai_addr)->sin_addr.s_addr;
    lwip_freeaddrinfo(res);
    return 0;
}
static void n_disconnect(void) {
    if (!cpos_has_perm(CPOS_PERM_WIFI) || !s_inited) return;
    s_want = 0;
    esp_wifi_disconnect();
}
static int n_status(void) { return cpos_has_perm(CPOS_PERM_WIFI) ? s_status : 0; }
static uint32_t n_ip(void) { return cpos_has_perm(CPOS_PERM_WIFI) ? s_ip : 0; }
static uint32_t n_bcast(void) { return cpos_has_perm(CPOS_PERM_WIFI) ? (s_ip | ~s_mask) : 0; }
static int n_rssi(void) {
    wifi_ap_record_t r;
    if (!cpos_has_perm(CPOS_PERM_WIFI) || !s_inited || esp_wifi_sta_get_ap_info(&r) != ESP_OK) return 0;
    return r.rssi;
}
static const char *n_ssid(void) { return s_cur_ssid; }
static void n_sleep(int on) {
    if (cpos_has_perm(CPOS_PERM_WIFI) && s_inited) esp_wifi_set_ps(on ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
}

static int n_socket(int d, int t, int p) {
    NEED_WIFI(-1);
    int fd = lwip_socket(d, t, p);
    if (fd >= 0 && g_app) {
        int placed = 0;
        for (int i = 0; i < APP_MAX_FDS; i++)
            if (g_app->fds[i] < 0) { g_app->fds[i] = fd; placed = 1; break; }
        if (!placed) { lwip_close(fd); return -1; }
    }
    return fd;
}
static int n_close(int fd) {
    if (g_app)
        for (int i = 0; i < APP_MAX_FDS; i++)
            if (g_app->fds[i] == fd) g_app->fds[i] = -1;
    return lwip_close(fd);
}
static int n_bind(int fd, const void *a, uint32_t l) { return cpos_has_perm(CPOS_PERM_WIFI) ? lwip_bind(fd, a, l) : -1; }
static int n_sendto(int fd, const void *b, size_t n, int f, const void *a, uint32_t al) {
    return cpos_has_perm(CPOS_PERM_WIFI) ? lwip_sendto(fd, b, n, f, a, al) : -1;
}
static int n_recvfrom(int fd, void *b, size_t n, int f, void *a, uint32_t *al) {
    return cpos_has_perm(CPOS_PERM_WIFI) ? lwip_recvfrom(fd, b, n, f, a, (socklen_t *)al) : -1;
}
static int n_setsockopt(int fd, int lv, int o, const void *v, uint32_t l) {
    return cpos_has_perm(CPOS_PERM_WIFI) ? lwip_setsockopt(fd, lv, o, v, l) : -1;
}
static int n_fcntl(int fd, int c, int a) { return cpos_has_perm(CPOS_PERM_WIFI) ? lwip_fcntl(fd, c, a) : -1; }

static int n_sock_connect(int fd, const void *a, uint32_t l) { return cpos_has_perm(CPOS_PERM_WIFI) ? lwip_connect(fd, a, l) : -1; }
static int n_sock_send(int fd, const void *b, size_t n, int f) { return cpos_has_perm(CPOS_PERM_WIFI) ? lwip_send(fd, b, n, f) : -1; }
static int n_sock_recv(int fd, void *b, size_t n, int f) { return cpos_has_perm(CPOS_PERM_WIFI) ? lwip_recv(fd, b, n, f) : -1; }

void cpos_net_fill(cpos_net_api_t *n) {
    n->sock_connect = n_sock_connect; n->sock_send = n_sock_send; n->sock_recv = n_sock_recv; n->resolve = n_resolve;
    n->mode = n_mode; n->scan_start = n_scan_start; n->scan_count = n_scan_count; n->scan_get = n_scan_get;
    n->scan_clear = n_scan_clear; n->connect = n_connect; n->disconnect = n_disconnect; n->status = n_status;
    n->ip = n_ip; n->broadcast_ip = n_bcast; n->rssi = n_rssi; n->ssid = n_ssid; n->set_sleep = n_sleep;
    n->socket = n_socket; n->bind = n_bind; n->sendto = n_sendto; n->recvfrom = n_recvfrom;
    n->setsockopt = n_setsockopt; n->fcntl = n_fcntl; n->close = n_close;
}

/* ---- network details, host discovery and probes (ABI minor 9) ----------------------------- */
static void ap_fill(cpos_ap_info_t *o, const wifi_ap_record_t *r) {
    memset(o, 0, sizeof(*o));
    strlcpy(o->ssid, (const char *)r->ssid, sizeof(o->ssid));
    memcpy(o->bssid, r->bssid, 6);
    o->rssi = r->rssi;
    o->channel = r->primary;
    o->second = (uint8_t)r->second;
    o->authmode = (uint8_t)r->authmode;
    o->pairwise = (uint8_t)r->pairwise_cipher;
    o->group = (uint8_t)r->group_cipher;
    o->flags = (r->phy_11b ? 1 : 0) | (r->phy_11g ? 2 : 0) | (r->phy_11n ? 4 : 0) | (r->phy_lr ? 8 : 0) | (r->wps ? 16 : 0);
    memcpy(o->country, r->country.cc, 2);
    o->country[2] = 0;
    if (o->country[0] < 'A' || o->country[0] > 'Z') o->country[0] = 0;
}

static int nx_scan_info(int i, cpos_ap_info_t *o) {
    if (!cpos_has_perm(CPOS_PERM_WIFI) || !o || i < 0 || i >= s_ap_count) return -1;
    ap_fill(o, &s_aps[i]);
    return 0;
}

static esp_netif_t *sta_if(void) { return esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"); }

static int nx_info(cpos_net_info_t *o) {
    NEED_WIFI(-1);
    if (!o) return -1;
    memset(o, 0, sizeof(*o));
#ifdef CONFIG_CPOS_EMULATOR
    strcpy(o->ap.ssid, "HomeWifi"); memcpy(o->ap.bssid, (uint8_t[]){0xF4, 0xF2, 0x6D, 0x11, 0x22, 0x33}, 6);
    o->ap.rssi = -55; o->ap.channel = 6; o->ap.authmode = 3; o->ap.pairwise = 4; o->ap.group = 4; o->ap.flags = 7;
    o->ip = 0x6401A8C0; o->mask = 0x00FFFFFF; o->gw = 0x0101A8C0; o->dns1 = o->gw; o->dns2 = 0x08080808;
    memcpy(o->mac, (uint8_t[]){0x7C, 0xDF, 0xA1, 0x00, 0x00, 0x01}, 6); strcpy(o->hostname, "espressif");
    return 0;
#endif
    if (!s_inited || s_status != 3) return -1;
    wifi_ap_record_t r;
    if (esp_wifi_sta_get_ap_info(&r) == ESP_OK) ap_fill(&o->ap, &r);
    esp_netif_t *e = sta_if();
    esp_netif_ip_info_t ii;
    if (!e || esp_netif_get_ip_info(e, &ii) != ESP_OK) return -1;
    o->ip = ii.ip.addr; o->mask = ii.netmask.addr; o->gw = ii.gw.addr;
    esp_netif_dns_info_t d;
    if (esp_netif_get_dns_info(e, ESP_NETIF_DNS_MAIN, &d) == ESP_OK) o->dns1 = d.ip.u_addr.ip4.addr;
    if (esp_netif_get_dns_info(e, ESP_NETIF_DNS_BACKUP, &d) == ESP_OK) o->dns2 = d.ip.u_addr.ip4.addr;
    esp_wifi_get_mac(WIFI_IF_STA, o->mac);
    const char *h = NULL;
    if (esp_netif_get_hostname(e, &h) == ESP_OK && h) strlcpy(o->hostname, h, sizeof(o->hostname));
    return 0;
}

static struct netif *sta_netif(void) {
    esp_netif_t *e = sta_if();
    return e ? (struct netif *)esp_netif_get_netif_impl(e) : NULL;
}

static int nx_arp_request(uint32_t ip) {
    NEED_WIFI(-1);
    cpos_pet_event(PE_HOST);
#ifdef CONFIG_CPOS_EMULATOR
    return 0;
#endif
    struct netif *nif = sta_netif();
    if (!nif || !ip || s_status != 3) return -1;
    ip4_addr_t a;
    a.addr = ip;
    LOCK_TCPIP_CORE();
    err_t e = etharp_request(nif, &a);
    UNLOCK_TCPIP_CORE();
    return e == ERR_OK ? 0 : -1;
}

static int nx_arp_lookup(uint32_t ip, uint8_t mac[6]) {
    NEED_WIFI(-1);
    if (!mac || !ip) return -1;
#ifdef CONFIG_CPOS_EMULATOR
    if ((ip >> 24) == 1 || (ip >> 24) == 20 || (ip >> 24) == 42) { /* last octet 1, 20, 42 answer */
        uint8_t m[6] = {0xF4, 0xF2, 0x6D, 0x00, 0x00, (uint8_t)(ip >> 24)};
        memcpy(mac, m, 6);
        return 0;
    }
    return -1;
#endif
    if (!mac || !ip) return -1;
    int rc = -1;
    LOCK_TCPIP_CORE();
    for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
        ip4_addr_t *ipa;
        struct netif *nif;
        struct eth_addr *eth;
        if (etharp_get_entry(i, &ipa, &nif, &eth) && ipa->addr == ip) {
            memcpy(mac, eth->addr, 6);
            rc = 0;
            break;
        }
    }
    UNLOCK_TCPIP_CORE();
    return rc;
}

static uint16_t icmp_sum(const uint8_t *p, int n) {
    uint32_t s = 0;
    for (int i = 0; i + 1 < n; i += 2) s += (p[i] << 8) | p[i + 1];
    if (n & 1) s += p[n - 1] << 8;
    while (s >> 16) s = (s & 0xFFFF) + (s >> 16);
    return (uint16_t)~s;
}

static int nx_ping(uint32_t ip, uint32_t timeout_ms) {
    NEED_WIFI(-1);
    cpos_pet_event(PE_HOST);
#ifdef CONFIG_CPOS_EMULATOR
    return (ip >> 24) == 1 || (ip >> 24) == 20 || (ip >> 24) == 42 ? 2300 : -1;
#endif
    if (!ip || !cpos_wifi_is_connected()) return -1;
    int s = lwip_socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (s < 0) return -1;
    static uint16_t seq;
    uint8_t pkt[8 + 16];
    memset(pkt, 0, sizeof(pkt));
    pkt[0] = 8; /* echo request */
    pkt[4] = 0xC9; pkt[5] = 0x05; /* id */
    seq++;
    pkt[6] = seq >> 8; pkt[7] = seq & 0xFF;
    for (int i = 8; i < (int)sizeof(pkt); i++) pkt[i] = 'a' + (i & 15);
    uint16_t c = icmp_sum(pkt, sizeof(pkt));
    pkt[2] = c >> 8; pkt[3] = c & 0xFF;
    struct sockaddr_in to = {.sin_len = sizeof(to), .sin_family = AF_INET};
    to.sin_addr.s_addr = ip;
    int64_t t0 = esp_timer_get_time(), end = t0 + (int64_t)timeout_ms * 1000;
    int rc = -1;
    if (lwip_sendto(s, pkt, sizeof(pkt), 0, (struct sockaddr *)&to, sizeof(to)) == (int)sizeof(pkt)) {
        for (;;) {
            int64_t left = end - esp_timer_get_time();
            if (left <= 0 || (g_app && g_app->exit_req)) break;
            struct timeval tv = {.tv_sec = left / 1000000, .tv_usec = left % 1000000};
            lwip_setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
            uint8_t buf[96];
            struct sockaddr_in from;
            socklen_t fl = sizeof(from);
            int n = lwip_recvfrom(s, buf, sizeof(buf), 0, (struct sockaddr *)&from, &fl);
            if (n < 28) { if (n < 0) break; continue; }
            int ihl = (buf[0] & 0x0F) * 4;
            if (from.sin_addr.s_addr == ip && n >= ihl + 8 && buf[ihl] == 0 && buf[ihl + 4] == 0xC9 && buf[ihl + 5] == 0x05 &&
                buf[ihl + 6] == (seq >> 8) && buf[ihl + 7] == (seq & 0xFF)) {
                rc = (int)(esp_timer_get_time() - t0);
                break;
            }
        }
    }
    lwip_close(s);
    return rc;
}

/* non-blocking connect to ip:port; fd or -1. */
static int tcp_start(uint32_t ip, uint16_t port) {
    int fd = lwip_socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    lwip_fcntl(fd, F_SETFL, lwip_fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    struct sockaddr_in a = {.sin_len = sizeof(a), .sin_family = AF_INET, .sin_port = lwip_htons(port)};
    a.sin_addr.s_addr = ip;
    if (lwip_connect(fd, (struct sockaddr *)&a, sizeof(a)) != 0 && errno != EINPROGRESS) { lwip_close(fd); return -1; }
    return fd;
}

/* 1 open, 2 refused, 0 still undecided */
static int tcp_state(int fd) {
    int err = 0;
    socklen_t l = sizeof(err);
    if (lwip_getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &l) != 0) return 2;
    if (err == 0) return 1;
    return 2;
}

static int nx_tcp_scan(uint32_t ip, const uint16_t *ports, int n, uint8_t *state, uint32_t timeout_ms) {
    NEED_WIFI(-1);
    if (!ip || !ports || !state || n <= 0 || n > 32) return -1;
    cpos_pet_event(PE_PORT);
    memset(state, 0, n);
#ifdef CONFIG_CPOS_EMULATOR
    for (int i = 0; i < n; i++) state[i] = ports[i] == 80 || ports[i] == 443 ? 1 : 2;
    return 0;
#endif
    if (!cpos_wifi_is_connected()) return -1;
    for (int base = 0; base < n; base += 5) {
        int fds[5], idx[5], cnt = 0;
        for (int j = base; j < n && cnt < 5; j++) {
            int fd = tcp_start(ip, ports[j]);
            if (fd < 0) { state[j] = 2; continue; }
            fds[cnt] = fd; idx[cnt] = j; cnt++;
        }
        int64_t end = esp_timer_get_time() + (int64_t)timeout_ms * 1000;
        int left = cnt;
        while (left > 0 && esp_timer_get_time() < end && !(g_app && g_app->exit_req)) {
            fd_set wr;
            FD_ZERO(&wr);
            int maxfd = -1;
            for (int k = 0; k < cnt; k++)
                if (fds[k] >= 0) { FD_SET(fds[k], &wr); if (fds[k] > maxfd) maxfd = fds[k]; }
            struct timeval tv = {.tv_sec = 0, .tv_usec = 40000};
            if (lwip_select(maxfd + 1, NULL, &wr, NULL, &tv) <= 0) continue;
            for (int k = 0; k < cnt; k++)
                if (fds[k] >= 0 && FD_ISSET(fds[k], &wr)) {
                    state[idx[k]] = tcp_state(fds[k]);
                    lwip_close(fds[k]);
                    fds[k] = -1;
                    left--;
                }
        }
        for (int k = 0; k < cnt; k++)
            if (fds[k] >= 0) lwip_close(fds[k]);
        if (g_app && g_app->exit_req) break;
    }
    return 0;
}

static int nx_tcp_banner(uint32_t ip, uint16_t port, const char *send, char *out, size_t n, uint32_t timeout_ms) {
    NEED_WIFI(-1);
    if (!ip || !out || n < 2) return -1;
    cpos_pet_event(PE_BANNER);
    out[0] = 0;
#ifdef CONFIG_CPOS_EMULATOR
    snprintf(out, n, "HTTP/1.0 200 OK\r\nServer: emu-httpd/1.0\r\n\r\n<title>Router</title>");
    return (int)strlen(out);
#endif
    if (!cpos_wifi_is_connected()) return -1;
    int fd = tcp_start(ip, port);
    if (fd < 0) return -1;
    int64_t end = esp_timer_get_time() + (int64_t)timeout_ms * 1000;
    int got = -1;
    for (;;) { /* wait for the connection */
        int64_t left = end - esp_timer_get_time();
        if (left <= 0 || (g_app && g_app->exit_req)) goto done;
        fd_set wr;
        FD_ZERO(&wr);
        FD_SET(fd, &wr);
        struct timeval tv = {.tv_sec = left / 1000000, .tv_usec = left % 1000000};
        if (lwip_select(fd + 1, NULL, &wr, NULL, &tv) > 0) break;
    }
    if (tcp_state(fd) != 1) goto done;
    got = 0;
    if (send && send[0]) lwip_send(fd, send, strlen(send), 0);
    for (;;) { /* first bytes the host sends */
        int64_t left = end - esp_timer_get_time();
        if (left <= 0 || (g_app && g_app->exit_req)) break;
        fd_set rd;
        FD_ZERO(&rd);
        FD_SET(fd, &rd);
        struct timeval tv = {.tv_sec = left / 1000000, .tv_usec = left % 1000000};
        if (lwip_select(fd + 1, &rd, NULL, NULL, &tv) <= 0) break;
        int r = lwip_recv(fd, out + got, n - 1 - got, 0);
        if (r <= 0) break;
        got += r;
        if ((size_t)got >= n - 1) break;
    }
    out[got] = 0;
done:
    lwip_close(fd);
    return got;
}

/* ---- HTTP / HTTPS client for apps (ABI minor 11) ------------------------------------------------ */
/* One request per app. The app never runs inside the client: it opens, reads in its own loop and closes, so leaving
   the app (Fn+`) can cut it off between calls and the OS closes whatever is still open. */
static void nx_http_free(app_ctx_t *a) {
    if (!a || !a->http) return;
    esp_http_client_close((esp_http_client_handle_t)a->http);
    esp_http_client_cleanup((esp_http_client_handle_t)a->http);
    a->http = NULL;
}

static int nx_http_open(const char *url, uint32_t timeout_ms) {
    NEED_WIFI(-1);
    cpos_pet_event(PE_WEB);
#ifdef CONFIG_CPOS_EMULATOR
    (void)url; (void)timeout_ms;
    return -1;
#else
    app_ctx_t *a = g_app;
    if (!a || !url || !*url) return -1;
    if (a->http) return -4;
    if (!cpos_wifi_is_connected()) return -1;
    /* TLS wants a few big blocks at once: say so instead of failing half way through the handshake */
    if (strncmp(url, "https:", 6) == 0 && heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 24 * 1024) {
        ESP_LOGW(TAG, "https: only %u bytes in the largest free block", (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        return -3;
    }
    esp_http_client_config_t cfg = {.url = url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = timeout_ms ? (int)timeout_ms : 15000,
                                    .buffer_size = 2048, .buffer_size_tx = 1024, .user_agent = "CardputerOS"};
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return -3;
    int status = 0;
    for (int hop = 0; hop < 5; hop++) { /* follow redirects by hand: open/read does not */
        if (a->exit_req) { esp_http_client_cleanup(c); return -2; } /* leaving the app: do not sit in more timeouts */
        if (esp_http_client_open(c, 0) != ESP_OK) { esp_http_client_cleanup(c); return -2; }
        esp_http_client_fetch_headers(c);
        status = esp_http_client_get_status_code(c);
        if (status >= 300 && status < 400 && status != 304) {
            if (esp_http_client_set_redirection(c) != ESP_OK) break;
            esp_http_client_close(c);
            continue;
        }
        break;
    }
    if (status <= 0) { esp_http_client_cleanup(c); return -2; }
    a->http = c;
    return status;
#endif
}

static int nx_http_read(char *buf, size_t n) {
    NEED_WIFI(-1);
    cpos_check_exit();
    app_ctx_t *a = g_app;
    if (!a || !a->http || !buf || !n) return -1;
    int r = esp_http_client_read((esp_http_client_handle_t)a->http, buf, (int)n);
    return r < 0 ? -2 : r;
}

static void nx_http_close(void) { nx_http_free(g_app); }

void cpos_netx_fill(cpos_netx_api_t *x) {
    x->scan_info = nx_scan_info; x->info = nx_info; x->arp_request = nx_arp_request; x->arp_lookup = nx_arp_lookup;
    x->ping = nx_ping; x->tcp_scan = nx_tcp_scan; x->tcp_banner = nx_tcp_banner;
    x->http_open = nx_http_open; x->http_read = nx_http_read; x->http_close = nx_http_close;
}

void cpos_app_cleanup_net(app_ctx_t *a) {
    nx_http_free(a);
    for (int i = 0; i < APP_MAX_FDS; i++)
        if (a->fds[i] >= 0) { lwip_close(a->fds[i]); a->fds[i] = -1; }
}
