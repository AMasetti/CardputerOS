/* Blitz link: WebSocket client for the Hermes Gadget plugin (text only). See blitz_core.h for the pieces
   that are unit tested; this file is the socket, the handshake state machine and the saved settings.
   The device key lives in NVS ("os": bl_key) and never leaves the device except on the first
   connection (trust on first use, as the plugin does). */
#include "blitz.h"
#include "blitz_core.h"
#include "app_ctx.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_tls.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *TAG = "blitz";

#define MSG_MAX 10240
#define REPLY_MAX 8192
#define NS "os"

static blitz_state_t S;
static int s_fd = -1;
static esp_tls_t *s_tls;
static uint8_t s_key[32];
static char s_id[20];
static char *s_msg;       /* message being assembled */
static size_t s_msg_len;
static int s_msg_drop;    /* current message too big: skip it */
static int s_msg_is_text;
static uint8_t s_hb[16];  /* frame header bytes so far */
static size_t s_hb_n;
static bl_ws_hdr s_h;
static int s_in_payload;
static size_t s_pay_left;
static uint8_t s_ctl[128];
static size_t s_ctl_n;
static unsigned s_ev;
static int s_hb_s = 20;
static int64_t s_last_rx;
static int s_text_id;
static int s_got_final;
static char s_nonce_seen;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

/* ---- saved settings ------------------------------------------------------------------------ */
void blitz_config_get(char *url, int umax, char *token, int tmax) {
    if (url && umax) url[0] = 0;
    if (token && tmax) token[0] = 0;
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return;
    size_t n = (size_t)umax;
    if (url) nvs_get_str(h, "bl_url", url, &n);
    n = (size_t)tmax;
    if (token) nvs_get_str(h, "bl_tok", token, &n);
    nvs_close(h);
}

void blitz_config_set(const char *url, const char *token) {
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_str(h, "bl_url", url ? url : "");
    nvs_set_str(h, "bl_tok", token ? token : "");
    nvs_commit(h);
    nvs_close(h);
}

int blitz_configured(void) {
    /* ask NVS for the stored length only: a short buffer would make a long address look missing */
    nvs_handle_t h;
    size_t n = 0;
    int ok = 0;
    if (nvs_open(NS, NVS_READONLY, &h) == ESP_OK) {
        ok = nvs_get_str(h, "bl_url", NULL, &n) == ESP_OK && n > 1;
        nvs_close(h);
    }
    return ok;
}

static void load_key(void) {
    nvs_handle_t h;
    size_t n = 32;
    int have = 0;
    if (nvs_open(NS, NVS_READWRITE, &h) == ESP_OK) {
        if (nvs_get_blob(h, "bl_key", s_key, &n) == ESP_OK && n == 32) have = 1;
        if (!have) {
            esp_fill_random(s_key, 32);
            nvs_set_blob(h, "bl_key", s_key, 32);
            nvs_commit(h);
        }
        nvs_close(h);
    } else {
        esp_fill_random(s_key, 32); /* no flash: a key for this session only */
    }
    bl_device_id(s_key, s_id);
}

/* ---- socket ---------------------------------------------------------------------------------- */
static void io_close(void) {
    if (s_tls) { esp_tls_conn_destroy(s_tls); s_tls = NULL; s_fd = -1; }
    if (s_fd >= 0) { close(s_fd); s_fd = -1; }
}

static int io_write(const uint8_t *b, size_t n) {
    while (n) {
        int w;
        if (s_tls) {
            w = esp_tls_conn_write(s_tls, b, n);
            if (w == ESP_TLS_ERR_SSL_WANT_WRITE || w == ESP_TLS_ERR_SSL_WANT_READ) { vTaskDelay(1); continue; }
        } else {
            w = send(s_fd, b, n, 0);
            if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) { vTaskDelay(1); continue; }
        }
        if (w <= 0) return -1;
        b += w;
        n -= (size_t)w;
    }
    return 0;
}

/* >0 bytes read, 0 nothing within ms, <0 closed or error */
static int io_read(uint8_t *b, size_t n, int ms) {
    if (s_fd < 0) return -1;
    if (!(s_tls && esp_tls_get_bytes_avail(s_tls) > 0)) {
        fd_set rs;
        FD_ZERO(&rs);
        FD_SET(s_fd, &rs);
        struct timeval tv = {ms / 1000, (ms % 1000) * 1000};
        int r = select(s_fd + 1, &rs, NULL, NULL, &tv);
        if (r < 0) return -1;
        if (r == 0) return 0;
    }
    int r = s_tls ? esp_tls_conn_read(s_tls, b, n) : recv(s_fd, b, n, 0);
    if (s_tls && (r == ESP_TLS_ERR_SSL_WANT_READ || r == ESP_TLS_ERR_SSL_WANT_WRITE)) return 0;
    if (r == 0) return -1;
    if (r < 0) return (!s_tls && (errno == EAGAIN || errno == EWOULDBLOCK)) ? 0 : -1;
    return r;
}

static int send_frame(int op, const uint8_t *p, size_t n) {
    uint8_t mask[4];
    esp_fill_random(mask, 4);
    uint8_t *f = malloc(n + 14);
    if (!f) return -1;
    size_t fl = bl_ws_frame(f, op, p, n, mask);
    int r = io_write(f, fl);
    free(f);
    return r;
}

static int send_json(const char *j) { return send_frame(BL_OP_TEXT, (const uint8_t *)j, strlen(j)); }

/* ---- incoming messages ------------------------------------------------------------------------ */
static void set_err(const char *e) {
    snprintf(S.err, sizeof S.err, "%s", e);
    s_ev |= BLITZ_EV_CHANGE;
}

static void handle_msg(const char *j) {
    char type[24], v[160], v2[96];
    if (!bl_json_get(j, "type", type, sizeof type)) return;
    s_last_rx = now_ms();
    if (!strcmp(type, "challenge")) {
        char nonce[64], enr[8], out[192];
        if (!bl_json_get(j, "nonce", nonce, sizeof nonce)) return;
        bl_json_get(j, "enrolled", enr, sizeof enr);
        int n = !strcmp(enr, "true") ? bl_msg_auth_mac(out, sizeof out, s_key, s_id, nonce) : bl_msg_auth_key(out, sizeof out, s_key);
        if (n > 0) send_json(out);
        s_nonce_seen = 1;
    } else if (!strcmp(type, "welcome")) {
        S.ready = 1;
        bl_json_get(j, "paired", v, sizeof v);
        S.paired = !strcmp(v, "true");
        if (bl_json_get(j, "heartbeat_s", v, sizeof v) && atoi(v) >= 5) s_hb_s = atoi(v);
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "pairing")) {
        bl_json_get(j, "code", S.pair_code, sizeof S.pair_code);
        if (!bl_json_get(j, "command", S.pair_cmd, sizeof S.pair_cmd))
            snprintf(S.pair_cmd, sizeof S.pair_cmd, "hermes pairing approve gadget %s", S.pair_code);
        S.paired = 0;
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "paired")) {
        S.paired = 1;
        S.pair_code[0] = 0;
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "unpaired")) {
        S.paired = 0;
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "turn.start")) {
        S.busy = 1;
        s_got_final = 0;
        if (S.reply) S.reply[0] = 0;
        S.status[0] = 0;
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "status")) {
        bl_json_get(j, "text", S.status, sizeof S.status);
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "reply.delta")) {
        if (S.reply && bl_json_get(j, "text", S.reply, REPLY_MAX)) s_ev |= BLITZ_EV_CHANGE; /* cumulative */
    } else if (!strcmp(type, "reply")) {
        bl_json_get(j, "interim", v2, sizeof v2);
        if (S.reply && !strcmp(v2, "true")) {
            /* progress commentary, not the answer: keep it as the preview */
            bl_json_get(j, "text", S.reply, REPLY_MAX);
            s_ev |= BLITZ_EV_CHANGE;
        } else if (S.reply && bl_json_get(j, "text", S.reply, REPLY_MAX)) {
            s_got_final = 1;
            s_ev |= BLITZ_EV_REPLY | BLITZ_EV_CHANGE;
        }
    } else if (!strcmp(type, "turn.end")) {
        S.busy = 0;
        S.status[0] = 0;
        if (!s_got_final && S.reply && S.reply[0]) { s_got_final = 1; s_ev |= BLITZ_EV_REPLY; } /* the preview was the answer */
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "notice")) {
        bl_json_get(j, "text", S.status, sizeof S.status);
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "error")) {
        char code[32];
        bl_json_get(j, "code", code, sizeof code);
        bl_json_get(j, "message", v, sizeof v);
        if (!strcmp(code, "bad_token")) snprintf(S.err, sizeof S.err, "Token incorrecto");
        else if (!strcmp(code, "auth_failed")) snprintf(S.err, sizeof S.err, "Clave rechazada: hermes gadget forget %s", s_id);
        else snprintf(S.err, sizeof S.err, "%s %s", code, v);
        s_ev |= BLITZ_EV_CHANGE;
    } else if (!strcmp(type, "ping")) {
        char ts[24] = "0", out[64];
        bl_json_get(j, "ts", ts, sizeof ts);
        if (bl_msg_pong(out, sizeof out, ts) > 0) send_json(out);
    } /* anything else: ignored, as the protocol asks */
}

/* feed stream bytes through the WebSocket frame state machine */
static void feed(const uint8_t *b, size_t n) {
    while (n) {
        if (!s_in_payload) {
            s_hb[s_hb_n++] = *b++;
            n--;
            if (bl_ws_parse(s_hb, s_hb_n, &s_h)) {
                s_hb_n = 0;
                s_in_payload = 1;
                s_pay_left = s_h.len;
                s_ctl_n = 0;
                if (s_h.opcode == BL_OP_TEXT) { s_msg_len = 0; s_msg_drop = 0; s_msg_is_text = 1; }
                else if (s_h.opcode == BL_OP_BIN) { s_msg_drop = 1; s_msg_is_text = 0; } /* text only: media is ignored */
                if (s_pay_left == 0) goto frame_end;
            } else if (s_hb_n >= sizeof s_hb) {
                s_hb_n = 0; /* garbage: drop it, the heartbeat will end a dead link */
            }
            continue;
        }
        size_t k = n < s_pay_left ? n : s_pay_left;
        if (s_h.opcode >= 8) {
            for (size_t i = 0; i < k && s_ctl_n < sizeof s_ctl; i++) s_ctl[s_ctl_n++] = b[i];
        } else if (!s_msg_drop && s_msg) {
            if (s_msg_len + k >= MSG_MAX) s_msg_drop = 1;
            else { memcpy(s_msg + s_msg_len, b, k); s_msg_len += k; }
        }
        b += k; n -= k; s_pay_left -= k;
        if (s_pay_left) continue;
    frame_end:
        s_in_payload = 0;
        if (s_h.opcode == BL_OP_PING) send_frame(BL_OP_PONG, s_ctl, s_ctl_n);
        else if (s_h.opcode == BL_OP_CLOSE) { S.open = 0; s_ev |= BLITZ_EV_CLOSED; }
        else if (s_h.opcode <= BL_OP_BIN && s_h.fin) {
            if (s_msg_is_text && !s_msg_drop && s_msg) { s_msg[s_msg_len] = 0; handle_msg(s_msg); }
            else if (s_msg_is_text && s_msg_drop) set_err("Respuesta demasiado larga");
            s_msg_len = 0;
        }
    }
}

/* ---- connection -------------------------------------------------------------------------------- */
static int parse_url(const char *url, int *tls, char *host, size_t hmax, int *port, char *path, size_t pmax) {
    const char *p = url;
    if (!strncmp(p, "wss://", 6)) { *tls = 1; p += 6; *port = 443; }
    else if (!strncmp(p, "ws://", 5)) { *tls = 0; p += 5; *port = 80; }
    else { *tls = 0; *port = 8765; } /* "host" or "host:port" is a plain ws:// to the plugin default */
    const char *e = p;
    while (*e && *e != '/' && *e != ':') e++;
    if (e == p || (size_t)(e - p) >= hmax) return -1;
    memcpy(host, p, (size_t)(e - p));
    host[e - p] = 0;
    if (*e == ':') { *port = atoi(e + 1); while (*e && *e != '/') e++; }
    if (*port <= 0 || *port > 65535) return -1;
    snprintf(path, pmax, "%s", *e ? e : "/gadget");
    return 0;
}

static char s_http[48]; /* first line of the upgrade answer, for the error message */

static int read_headers(void) {
    char h[512];
    size_t n = 0;
    int64_t end = now_ms() + 8000;
    while (now_ms() < end && n < sizeof h - 1) {
        uint8_t c;
        int r = io_read(&c, 1, 200);
        if (r < 0) return -1;
        if (r == 0) continue;
        h[n++] = (char)c;
        h[n] = 0;
        if (n >= 4 && !memcmp(h + n - 4, "\r\n\r\n", 4)) {
            size_t l = strcspn(h, "\r\n");
            snprintf(s_http, sizeof s_http, "%.*s", (int)(l < sizeof s_http - 1 ? l : sizeof s_http - 1), h);
            return strstr(h, " 101 ") ? 0 : -2;
        }
    }
    return -1;
}

void blitz_close(void) {
    if (S.open && s_fd >= 0) send_frame(BL_OP_CLOSE, NULL, 0);
    io_close();
    S.open = S.ready = S.busy = 0;
    free(s_msg); s_msg = NULL;
    free(S.reply); S.reply = NULL;
}

const blitz_state_t *blitz_state(void) { return &S; }

int blitz_connect(void) {
    blitz_close();
    memset(&S, 0, sizeof S);
    s_ev = 0; s_msg_len = 0; s_hb_n = 0; s_in_payload = 0; s_hb_s = 20; s_got_final = 0; s_nonce_seen = 0; s_msg_drop = 0;
    char url[112], tok[64], host[64], path[48];
    int tls, port;
    blitz_config_get(url, sizeof url, tok, sizeof tok);
    if (!url[0] || parse_url(url, &tls, host, sizeof host, &port, path, sizeof path) < 0) {
        snprintf(S.err, sizeof S.err, "Direccion del servidor no valida");
        return -1;
    }
    if (!cpos_wifi_is_connected()) { snprintf(S.err, sizeof S.err, "Sin WiFi"); return -1; }
    if (tls && heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 24 * 1024) {
        snprintf(S.err, sizeof S.err, "Sin RAM para HTTPS");
        return -1;
    }
    load_key();
    s_msg = malloc(MSG_MAX);
    S.reply = malloc(REPLY_MAX);
    if (!s_msg || !S.reply) { blitz_close(); snprintf(S.err, sizeof S.err, "Sin memoria"); return -1; }
    S.reply[0] = 0;

    if (tls) {
        esp_tls_cfg_t cfg = {.crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = 8000};
        s_tls = esp_tls_init();
        if (!s_tls || esp_tls_conn_new_sync(host, (int)strlen(host), port, &cfg, s_tls) != 1) {
            /* say why: the mbedtls code and certificate flags tell a clock, trust or network problem apart */
            int code = 0, flags = 0;
            esp_tls_error_handle_t eh = NULL;
            if (s_tls && esp_tls_get_error_handle(s_tls, &eh) == ESP_OK && eh) { code = eh->esp_tls_error_code; flags = eh->esp_tls_flags; }
            ESP_LOGW(TAG, "tls to %s:%d failed: code -0x%x flags 0x%x errno %d", host, port, (unsigned)-code, (unsigned)flags, errno);
            blitz_close();
            snprintf(S.err, sizeof S.err, "TLS a %s fallo: err -0x%x fl 0x%x ram %uK%s", host, (unsigned)-code, (unsigned)flags,
                     (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024), cpos_time_valid() ? "" : " HORA?");
            return -2;
        }
        esp_tls_get_conn_sockfd(s_tls, &s_fd);
    } else {
        struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM}, *res = NULL;
        char ps[8];
        snprintf(ps, sizeof ps, "%d", port);
        if (getaddrinfo(host, ps, &hints, &res) != 0 || !res) {
            blitz_close();
            snprintf(S.err, sizeof S.err, "No encuentro %s", host);
            return -2;
        }
        s_fd = socket(res->ai_family, res->ai_socktype, 0);
        struct timeval tv = {8, 0};
        if (s_fd >= 0) setsockopt(s_fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        if (s_fd < 0 || connect(s_fd, res->ai_addr, res->ai_addrlen) != 0) {
            freeaddrinfo(res);
            blitz_close();
            snprintf(S.err, sizeof S.err, "No conecta a %s:%d", host, port);
            return -2;
        }
        freeaddrinfo(res);
    }
    S.open = 1;

    uint8_t rk[16];
    char key64[32], req[320];
    esp_fill_random(rk, 16);
    bl_b64_enc(rk, 16, key64, sizeof key64);
    char hosth[80];
    if ((tls && port == 443) || (!tls && port == 80)) snprintf(hosth, sizeof hosth, "%s", host);
    else snprintf(hosth, sizeof hosth, "%s:%d", host, port);
    int rn = snprintf(req, sizeof req,
                      "GET %s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\n"
                      "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Protocol: hermes-gadget.v1\r\n\r\n",
                      path, hosth, key64);
    if (io_write((const uint8_t *)req, (size_t)rn) != 0) { blitz_close(); snprintf(S.err, sizeof S.err, "Se cayo al conectar"); return -2; }
    int hr = read_headers();
    if (hr != 0) {
        blitz_close();
        if (hr == -2) snprintf(S.err, sizeof S.err, "Sin WebSocket: %s (ruta?)", s_http);
        else snprintf(S.err, sizeof S.err, "El servidor no responde");
        return -2;
    }

    const esp_app_desc_t *d = esp_app_get_description();
    char hello[512];
    if (bl_msg_hello(hello, sizeof hello, s_id, "Blitz", "cardputer-adv", d ? d->version : "0", tok, 240, 135, 34, 8) < 0 || send_json(hello) != 0) {
        blitz_close();
        snprintf(S.err, sizeof S.err, "No pude saludar al servidor");
        return -2;
    }
    s_last_rx = now_ms();
    int64_t end = now_ms() + 10000;
    while (!S.ready && S.open && now_ms() < end && !S.err[0]) blitz_poll(200);
    s_ev = 0;
    if (S.err[0]) { char e[96]; memcpy(e, S.err, sizeof e); blitz_close(); memcpy(S.err, e, sizeof e); return -3; }
    if (!S.ready) { blitz_close(); snprintf(S.err, sizeof S.err, "El servidor no completo el saludo"); return -3; }
    ESP_LOGI(TAG, "ready, device %s paired=%d", s_id, S.paired);
    return 0;
}

unsigned blitz_poll(int ms) {
    if (!S.open) { unsigned e0 = s_ev; s_ev = 0; return e0; }
    uint8_t buf[512];
    int r = io_read(buf, sizeof buf, ms);
    if (r < 0) {
        S.open = 0;
        S.ready = 0;
        S.busy = 0;
        s_ev |= BLITZ_EV_CLOSED | BLITZ_EV_CHANGE;
        if (!S.err[0]) snprintf(S.err, sizeof S.err, "Se corto la conexion");
    } else if (r > 0) {
        s_last_rx = now_ms();
        feed(buf, (size_t)r);
    } else if (S.ready && now_ms() - s_last_rx > 3000 * (int64_t)s_hb_s) {
        S.open = 0;
        S.ready = 0;
        S.busy = 0;
        snprintf(S.err, sizeof S.err, "Sin senal del servidor");
        s_ev |= BLITZ_EV_CLOSED | BLITZ_EV_CHANGE;
    }
    unsigned e = s_ev;
    s_ev = 0;
    return e;
}

int blitz_send(const char *text) {
    if (!S.open || !S.ready) return -1;
    char *m = malloc(2048);
    if (!m) return -1;
    int n = bl_msg_text(m, 2048, ++s_text_id, text);
    int r = n > 0 ? send_json(m) : -1;
    free(m);
    if (r == 0) { S.busy = 1; s_got_final = 0; if (S.reply) S.reply[0] = 0; S.status[0] = 0; }
    return r;
}

void blitz_cancel(void) {
    if (S.open && S.ready) send_json("{\"type\":\"cancel\"}");
}
