/*
 * CardputerOS app ABI.
 *
 * This header is shared by the OS and by the app SDK. An app never links
 * against the OS: it receives a pointer to a cpos_api_t on entry and reaches
 * every service (display, keyboard, SD, WiFi, ...) through it. The OS owns all
 * hardware; apps declare which services they use in their header and the OS
 * blocks the rest.
 *
 * Versioning: CPOS_ABI_MAJOR changes when a function is removed or its meaning
 * changes. CPOS_ABI_MINOR changes when functions are appended. New function
 * pointers are only ever appended to the end of a struct, and an app states
 * the minimum minor it needs in its header; the OS refuses an app whose major
 * differs or whose minimum minor is newer than the OS.
 */
#ifndef CPOS_ABI_H
#define CPOS_ABI_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CPOS_ABI_MAJOR 1
#define CPOS_ABI_MINOR 11

/* ---- permissions (declared in the app header) ----------------------------- */
#define CPOS_PERM_SD        (1u << 0)
#define CPOS_PERM_WIFI      (1u << 1)
#define CPOS_PERM_BLE       (1u << 2)
#define CPOS_PERM_AUDIO_OUT (1u << 3)
#define CPOS_PERM_AUDIO_IN  (1u << 4)
#define CPOS_PERM_IMU       (1u << 5)
#define CPOS_PERM_IR        (1u << 6)
#define CPOS_PERM_GPIO      (1u << 7) /* Grove / EXT header pins */
#define CPOS_PERM_LORA      (1u << 8) /* LoRa radio of the Cap LoRa-1262 (minor 5) */
#define CPOS_PERM_GNSS      (1u << 9) /* GNSS receiver of the Cap LoRa-1262 (minor 5) */

/* ---- app header, placed in the ".cpos_app" section ---------------------- */
#define CPOS_APP_MAGIC 0x50415043u /* "CPAP" */

typedef struct cpos_api cpos_api_t;
typedef int (*cpos_app_entry_t)(const cpos_api_t *api);

typedef struct {
    uint32_t magic;
    uint16_t abi_major;
    uint16_t abi_minor; /* minimum OS minor this app needs */
    uint32_t perms;
    uint32_t stack_size;
    cpos_app_entry_t entry;
    char name[24];
    char version[12];
} cpos_app_header_t;

/* ---- keyboard --------------------------------------------------------------- */
#define CPOS_KBD_MAX_KEYS 8

typedef struct {
    uint32_t seq;       /* increments on every press/release */
    uint8_t count;      /* number of entries in keys[] */
    char keys[CPOS_KBD_MAX_KEYS]; /* character keys held right now (shift applied) */
    uint8_t tab, fn, shift, ctrl, opt, alt, del, enter, space;
    uint8_t modifiers;  /* bit0 ctrl, bit1 shift, bit2 alt, bit3 opt, bit4 fn */
} cpos_kbd_t;

/* ---- graphics ------------------------------------------------------------- */
typedef struct cpos_canvas cpos_canvas_t;

enum {
    CPOS_FONT0 = 0,   /* 6x8 bitmap, scalable */
    CPOS_FONT2,       /* ~16 px proportional */
    CPOS_FONT4,       /* ~26 px proportional */
    CPOS_FONT7,       /* 7-segment digits */
    CPOS_FONT_DEJAVU18,
    CPOS_FONT_DEJAVU24,
    CPOS_FONT_DEJAVU40,
    CPOS_FONT_DEJAVU56,
    CPOS_FONT_DEJAVU72,
    CPOS_FONT_JP12,   /* small UI font (12 px) */
    CPOS_FONT_JP16,   /* small UI font (16 px) */
    CPOS_FONT_COUNT
};

typedef struct {
    cpos_canvas_t *(*create)(int w, int h, int depth); /* pixels are always RGB565; depth is accepted for source compatibility */
    void (*destroy)(cpos_canvas_t *c);
    cpos_canvas_t *(*screen)(void); /* draws land on the display shortly after */
    uint8_t *(*buffer)(cpos_canvas_t *c);
    int (*width)(cpos_canvas_t *c);
    int (*height)(cpos_canvas_t *c);
    /* copy src onto dst (NULL = the display) at x,y; transparent < 0: opaque */
    void (*push)(cpos_canvas_t *src, cpos_canvas_t *dst, int x, int y, int transparent);
    void (*fill)(cpos_canvas_t *c, uint32_t color);
    void (*pixel)(cpos_canvas_t *c, int x, int y, uint32_t color);
    void (*line)(cpos_canvas_t *c, int x0, int y0, int x1, int y1, uint32_t color);
    void (*hline)(cpos_canvas_t *c, int x, int y, int w, uint32_t color);
    void (*vline)(cpos_canvas_t *c, int x, int y, int h, uint32_t color);
    void (*rect)(cpos_canvas_t *c, int x, int y, int w, int h, uint32_t color, int fill);
    void (*round_rect)(cpos_canvas_t *c, int x, int y, int w, int h, int r, uint32_t color, int fill);
    void (*circle)(cpos_canvas_t *c, int x, int y, int r, uint32_t color, int fill);
    void (*ellipse)(cpos_canvas_t *c, int x, int y, int rx, int ry, uint32_t color, int fill);
    void (*triangle)(cpos_canvas_t *c, int x0, int y0, int x1, int y1, int x2, int y2, uint32_t color, int fill);
    void (*arc)(cpos_canvas_t *c, int x, int y, int r0, int r1, float a0, float a1, uint32_t color, int fill);
    void (*set_font)(cpos_canvas_t *c, int font);
    void (*set_text_size)(cpos_canvas_t *c, float sx, float sy);
    void (*set_text_color)(cpos_canvas_t *c, uint32_t fg, uint32_t bg, int has_bg);
    void (*set_text_datum)(cpos_canvas_t *c, int datum);
    void (*set_text_wrap)(cpos_canvas_t *c, int wrap);
    int (*draw_string)(cpos_canvas_t *c, const char *s, int x, int y); /* returns width drawn */
    int (*text_width)(cpos_canvas_t *c, const char *s);
    int (*font_height)(cpos_canvas_t *c);
    void (*set_clip)(cpos_canvas_t *c, int x, int y, int w, int h);
    void (*clear_clip)(cpos_canvas_t *c);
    void (*qrcode)(cpos_canvas_t *c, const char *text, int x, int y, int size);
    void (*set_brightness)(uint8_t v);
    /* copy a rectangle of RGB565 pixels; swap = bytes are big-endian; transparent < 0: opaque */
    void (*blit)(cpos_canvas_t *c, int x, int y, int w, int h, const uint16_t *pix, int swap, int transparent);
    uintptr_t reserved[4]; /* room for minor additions */
} cpos_gfx_api_t;

/* ---- audio, sensors, power, io ---------------------------------------------- */
typedef struct {
    int (*begin)(void);
    void (*end)(void);
    void (*set_volume)(uint8_t v);
    /* tone: wave may be NULL (sine). Non-blocking, mixes on channel (0..7). */
    void (*tone)(float freq, uint32_t ms, int channel, int stop_current, const uint8_t *wave, size_t wave_len);
    void (*play_raw)(const int16_t *samples, size_t len, uint32_t rate, int stereo, int repeat, int channel, int stop_current);
    int (*is_playing)(int channel); /* channel < 0: any */
    void (*stop)(int channel);      /* channel < 0: all */
    int (*mic_begin)(uint32_t rate);
    int (*mic_record)(int16_t *buf, size_t len, uint32_t rate); /* blocking until queued */
    void (*mic_end)(void);
    uintptr_t reserved[4]; /* room for minor additions */
} cpos_audio_api_t;

typedef struct {
    int (*update)(void);
    int (*enabled)(void);
    void (*accel)(float *x, float *y, float *z); /* g */
    void (*gyro)(float *x, float *y, float *z);  /* deg/s */
    uintptr_t reserved[4]; /* room for minor additions */
} cpos_imu_api_t;

typedef struct {
    int (*battery_level)(void);   /* 0..100 */
    int (*battery_mv)(void);
    int (*button_a)(void);        /* side button (GPIO0), 1 = pressed */
    uintptr_t reserved[4]; /* room for minor additions */
} cpos_power_api_t;

typedef struct {
    void (*pin_mode)(int pin, int mode); /* 0 input, 1 output, 2 input pullup */
    void (*write)(int pin, int level);
    int (*read)(int pin);
    int (*pwm_setup)(int channel, uint32_t freq, int bits);
    void (*pwm_attach)(int pin, int channel);
    void (*pwm_write)(int channel, uint32_t duty);
    uintptr_t reserved[4]; /* room for minor additions */
} cpos_gpio_api_t;

/* preferences: key/value store private to the app */
enum { CPOS_NVS_U8 = 1, CPOS_NVS_U16, CPOS_NVS_U32, CPOS_NVS_I32, CPOS_NVS_STR, CPOS_NVS_BLOB };
typedef struct {
    int (*open)(const char *ns, int read_only);          /* handle >= 0 */
    void (*close)(int h);
    int (*get)(int h, const char *key, int type, void *out, size_t *len); /* 0 ok, <0 missing */
    int (*set)(int h, const char *key, int type, const void *val, size_t len);
    int (*remove)(int h, const char *key);
    int (*clear)(int h);
    uintptr_t reserved[4]; /* room for minor additions */
} cpos_prefs_api_t;

/* ---- network ------------------------------------------------------------------- */
typedef struct {
    char ssid[33];
    int8_t rssi;
    uint8_t auth_open; /* 1 when no password */
    uint8_t channel;
} cpos_ap_t;

typedef struct {
    int (*mode)(int sta);                      /* start/stop the radio; 0 ok. Stopping frees the driver's RAM (minor 7) */
    int (*scan_start)(int async);              /* returns count when sync, 0 when async */
    int (*scan_count)(void);                   /* -1 running, >=0 done */
    int (*scan_get)(int i, cpos_ap_t *out);
    void (*scan_clear)(void);
    int (*connect)(const char *ssid, const char *pass);
    void (*disconnect)(void);
    int (*status)(void);                       /* 3 connected, 6 disconnected, 0 idle, 1 no ssid */
    uint32_t (*ip)(void);                      /* network order */
    uint32_t (*broadcast_ip)(void);
    int (*rssi)(void);
    const char *(*ssid)(void);
    void (*set_sleep)(int on);
    /* BSD sockets (lwip) */
    int (*socket)(int domain, int type, int proto);
    int (*bind)(int fd, const void *addr, uint32_t len);
    int (*sendto)(int fd, const void *buf, size_t len, int flags, const void *addr, uint32_t alen);
    int (*recvfrom)(int fd, void *buf, size_t len, int flags, void *addr, uint32_t *alen);
    int (*setsockopt)(int fd, int level, int opt, const void *val, uint32_t len);
    int (*fcntl)(int fd, int cmd, int arg);
    int (*close)(int fd);
    /* minor 3: stream sockets (the fd comes from socket()) */
    int (*sock_connect)(int fd, const void *addr, uint32_t len);
    int (*sock_send)(int fd, const void *buf, size_t len, int flags);
    int (*sock_recv)(int fd, void *buf, size_t len, int flags);
    /* minor 7: DNS lookup, IPv4 in network order; 0 ok. connect() with an empty ssid (also from
       minor 7) joins the network saved in System > WiFi in the background; -1 when the WiFi driver
       cannot start (not enough RAM). */
    int (*resolve)(const char *host, uint32_t *ip);
} cpos_net_api_t;

/* ---- bluetooth LE (minor 1): central/observer, one connection ------------------
 * The OS runs the stack; the app polls scan reports and notifications, so no app code
 * ever runs on the BLE task. Addresses are little endian (byte 0 = least significant). */
typedef struct {
    uint8_t addr[6];
    uint8_t addr_type;
    uint8_t event;      /* 0 ADV_IND, 1 DIRECT_IND, 2 SCAN_IND, 3 NONCONN_IND, 4 SCAN_RSP */
    int8_t rssi;
    uint8_t len;
    uint8_t data[31];   /* raw advertising payload (AD structures) */
} cpos_ble_adv_t;

typedef struct {
    uint8_t uuid[16];   /* 128-bit form, little endian (16/32-bit UUIDs expanded on the base UUID) */
    uint8_t uuid_bits;  /* 16, 32 or 128: the size the peer used */
    uint8_t props;      /* characteristics: GATT property bits (0x02 read, 0x04 write no rsp, 0x08 write, 0x10 notify, 0x20 indicate) */
    uint16_t handle;    /* service: start handle; characteristic: value handle */
    uint16_t end_handle;/* service: end handle; characteristic: last handle of the characteristic */
} cpos_ble_attr_t;

typedef struct {
    int (*begin)(void);                                  /* 1 when the stack is up */
    void (*end)(void);
    int (*scan_start)(uint32_t ms, int active, uint16_t interval_ms, uint16_t window_ms, int filter_duplicates); /* ms 0 = until stopped */
    void (*scan_stop)(void);
    int (*scanning)(void);
    int (*scan_read)(cpos_ble_adv_t *out);               /* 1 = one report, 0 = none queued */
    int (*connect)(const uint8_t addr[6], uint8_t addr_type, uint32_t timeout_ms); /* 0 ok */
    void (*disconnect)(void);
    int (*connected)(void);
    int (*services)(cpos_ble_attr_t *out, int max);      /* discovers once per connection; returns count */
    int (*characteristics)(int service, cpos_ble_attr_t *out, int max);
    int (*read)(uint16_t handle, uint8_t *buf, size_t max);                   /* bytes, <0 error */
    int (*write)(uint16_t handle, const uint8_t *data, size_t len, int with_response); /* 0 ok */
    int (*subscribe)(uint16_t value_handle, uint16_t end_handle, int mode);    /* mode 1 notify, 2 indicate, 0 off */
    int (*notify_read)(uint16_t *handle, uint8_t *buf, size_t max);           /* bytes, -1 none queued */
    void (*set_power)(int level);                        /* esp_power_level_t value */
    uintptr_t reserved[4];
} cpos_ble_api_t;

typedef struct {
    int (*aes_ecb)(const uint8_t *key, int key_bits, int encrypt, const uint8_t in[16], uint8_t out[16]);
    uintptr_t reserved[4];
} cpos_crypto_api_t;

/* ---- tasks and locks (minor 2) ---------------------------------------------------------
 * Extra app tasks end on their own when the app exits (inside delay/yield calls), or are
 * deleted by the OS shortly after. */
typedef struct {
    int (*task_create)(void (*fn)(void *arg), const char *name, uint32_t stack, void *arg, int priority); /* id >= 0 */
    void (*task_delete)(int id);           /* -1 = the calling task (does not return) */
    void *(*mutex_create)(int recursive);
    int (*mutex_lock)(void *m, uint32_t timeout_ms); /* 0 locked */
    void (*mutex_unlock)(void *m);
    void (*mutex_delete)(void *m);
    uintptr_t reserved[4];
} cpos_rtos_api_t;

/* ---- media decoders, run by the OS (minor 2) -------------------------------------------- */
typedef struct { int rate, channels, samples, bitrate; } cpos_mp3_info_t; /* samples: all channels */
typedef size_t (*cpos_read_fn)(void *ctx, uint8_t *buf, size_t n); /* buf NULL: skip n bytes */
typedef struct {
    void *(*mp3_open)(void);
    void (*mp3_close)(void *dec);
    int (*mp3_sync)(const uint8_t *buf, int len);   /* offset of the next frame header, <0 none */
    /* decodes one frame from *in (advancing it and *left); pcm needs room for 2304 samples */
    int (*mp3_decode)(void *dec, const uint8_t **in, int *left, int16_t *pcm, cpos_mp3_info_t *info); /* 0 ok, <0 error */
    /* JPEG scaled down (1/1..1/8) to fit max_w x max_h, centered there */
    int (*jpeg_draw)(cpos_canvas_t *c, int x, int y, int max_w, int max_h, cpos_read_fn read, void *ctx); /* 0 ok */
    uintptr_t reserved[4];
} cpos_media_api_t;

/* ---- libc ---------------------------------------------------------------------- */
#include "libc_table.h"

/* ---- intents (minor 4) --------------------------------------------------------------
 * An app can be started by the OS to serve one intent (docs/intents.md): it gets the name and the
 * text arguments, does the job without running setup()/loop(), and answers with a status and a value. */
#define CPOS_INTENT_NAME_MAX 32
#define CPOS_INTENT_ARGS_MAX 96
#define CPOS_INTENT_VALUE_MAX 160
enum { CPOS_INTENT_OK = 0, CPOS_INTENT_NO_APP, CPOS_INTENT_NO_PERM, CPOS_INTENT_TIMEOUT, CPOS_INTENT_BAD_ARG, CPOS_INTENT_FAILED };
typedef struct {
    int (*request)(char *name, size_t name_max, char *args, size_t args_max); /* 1 when launched for an intent */
    void (*reply)(int status, const char *value); /* status 0 ok; 1 no_app 2 no_perm 3 timeout 4 bad_arg 5 failed */
    uintptr_t reserved[4];
} cpos_intent_api_t;

/* ---- LoRa radio and GNSS of the Cap LoRa-1262 (minor 5) ----------------------------------
 * The OS drives the SX1262 (it shares SPI3 with the microSD card) from its own task: received
 * packets are queued for the app, packets to send are queued by the app. The receiver is always
 * on between transmissions. The GNSS receiver (ATGM336H) is a plain NMEA serial port. */
typedef struct {
    uint32_t freq_hz;
    uint32_t bw_hz;      /* 7800 .. 500000 (LoRa bandwidths) */
    uint8_t sf;          /* 5 .. 12 */
    uint8_t cr;          /* 5 .. 8 = coding rate 4/5 .. 4/8 */
    uint8_t sync_word;   /* 0x12 private, 0x34 LoRaWAN public, 0x2B Meshtastic */
    int8_t power_dbm;    /* -9 .. 22 */
    uint16_t preamble;   /* symbols */
    uint8_t crc;         /* 1 = payload CRC on */
    uint8_t iq_invert;   /* 1 = inverted IQ */
} cpos_lora_cfg_t;

typedef struct {
    uint32_t ms;         /* millis() at reception */
    int16_t rssi;        /* dBm */
    int8_t snr4;         /* SNR in quarters of a dB */
    uint8_t len;
    uint8_t data[255];
} cpos_lora_pkt_t;

typedef struct {
    uint32_t rx_ok, rx_bad, tx_ok, tx_fail;
    uint32_t tx_air_ms, rx_air_ms; /* total time on air since begin() */
} cpos_lora_stats_t;

typedef struct {
    int (*begin)(const cpos_lora_cfg_t *cfg);      /* 0 ok, -1 no permission, -2 no radio answered, -3 bad config */
    void (*end)(void);
    int (*configure)(const cpos_lora_cfg_t *cfg);  /* new parameters while running; 0 ok */
    int (*send)(const uint8_t *data, size_t len);  /* queued: 0 ok, -1 queue full or not running */
    int (*pending)(void);                          /* packets queued or on air */
    int (*recv)(cpos_lora_pkt_t *out);             /* 1 = one packet, 0 none queued */
    int (*busy)(void);                             /* 1 while a packet is being received (header seen) or sent */
    void (*stats)(cpos_lora_stats_t *out);
    int (*gnss_begin)(uint32_t baud);              /* 0 ok */
    void (*gnss_end)(void);
    int (*gnss_read)(uint8_t *buf, size_t max);    /* bytes read, 0 none waiting */
    int (*gnss_write)(const uint8_t *buf, size_t len);
    /* minor 6: what the last begin() saw (expander, BUSY line, chip registers) and the GNSS state, as text */
    int (*diag)(char *buf, size_t n);
    uintptr_t reserved[3];
} cpos_lora_api_t;

/* ---- Bluetooth LE GATT server (minor 8): the app offers one service, the OS advertises it -------------
 * For apps that a phone connects to (the Meshtastic app). Needs the "ble" permission; the central/observer
 * functions of the ble table are not available while serving. One phone at a time, no pairing PIN.
 * READ characteristics hand out the values the app queued, one per read (an empty value when none is
 * left; right after a write the read waits up to 500 ms for the app to answer). WRITE characteristics
 * queue what the phone writes. NOTIFY characteristics send a value to the subscribed phone. */
#define CPOS_GATT_READ   0x01
#define CPOS_GATT_WRITE  0x02
#define CPOS_GATT_NOTIFY 0x04
#define CPOS_GATT_MAX_CHR 4
#define CPOS_GATT_MAX_VALUE 512
typedef struct {
    uint8_t uuid[16];  /* 128-bit, little endian (as on the air) */
    uint8_t flags;     /* CPOS_GATT_* */
} cpos_gatt_chr_t;

typedef struct {
    int (*serve)(const char *name, const uint8_t svc_uuid[16], const cpos_gatt_chr_t *chrs, int n); /* 0 = advertising */
    void (*stop)(void);
    int (*connected)(void);                                   /* 1 while a phone is connected */
    int (*written)(int *chr, uint8_t *buf, size_t max);       /* bytes of the next write, -1 none */
    int (*push)(int chr, const uint8_t *data, size_t len);    /* queue a value for reads: 0 ok, -1 full */
    int (*queued)(int chr);                                   /* values waiting to be read */
    int (*notify)(int chr, const uint8_t *data, size_t len);  /* 0 sent (or nobody subscribed) */
    uintptr_t reserved[4];
} cpos_ble_srv_api_t;

/* ---- network details, host discovery and probes (minor 9) ----------------------
 * What a scanner needs and the plain socket table cannot give: the full record of an access point
 * (BSSID, security, ciphers, PHY modes), the details of the network we are on, the ARP table of the
 * LAN, ICMP echo and a parallel TCP port check. Everything needs the wifi permission and a connected
 * station for the LAN calls; all of them block for at most the timeout given. Addresses are IPv4 in
 * network order, MACs are 6 bytes in the usual order. */
typedef struct {
    char ssid[33];
    uint8_t bssid[6];
    int8_t rssi;
    uint8_t channel;
    uint8_t second;    /* secondary channel: 0 none, 1 above, 2 below */
    uint8_t authmode;  /* ESP-IDF wifi_auth_mode_t: 0 open, 1 WEP, 2 WPA, 3 WPA2, 4 WPA/WPA2, 5 WPA2-Enterprise, 6 WPA3, 7 WPA2/WPA3, 8 WAPI, 9 OWE, ... */
    uint8_t pairwise;  /* wifi_cipher_type_t: 0 none, 1 WEP40, 2 WEP104, 3 TKIP, 4 CCMP, 5 TKIP+CCMP, 6 AES-CMAC, 7 SMS4, 8 GCMP, 9 GCMP256, ... */
    uint8_t group;
    uint8_t flags;     /* bit0 802.11b, bit1 802.11g, bit2 802.11n, bit3 LR, bit4 WPS */
    char country[3];   /* country code the AP announces, empty when none */
} cpos_ap_info_t;

typedef struct {
    cpos_ap_info_t ap; /* the access point we are connected to, as the radio sees it */
    uint32_t ip, mask, gw, dns1, dns2;
    uint8_t mac[6];    /* this device's station MAC */
    char hostname[32];
} cpos_net_info_t;

typedef struct {
    int (*scan_info)(int i, cpos_ap_info_t *out);   /* full record of scan result i (same list as net.scan_get); 0 ok */
    int (*info)(cpos_net_info_t *out);              /* details of the network we are connected to; 0 ok, -1 not connected */
    int (*arp_request)(uint32_t ip);                /* send an ARP who-has; 0 sent. The answer lands in the OS neighbour table */
    int (*arp_lookup)(uint32_t ip, uint8_t mac[6]); /* 0 and the MAC when the table holds ip (it keeps only ~10 entries: read soon) */
    int (*ping)(uint32_t ip, uint32_t timeout_ms);  /* ICMP echo; round trip in microseconds, -1 no answer or no raw sockets */
    /* checks n (<= 32) TCP ports of one host in parallel: state[i] = 1 open, 2 closed (refused), 0 no answer in time; returns 0 */
    int (*tcp_scan)(uint32_t ip, const uint16_t *ports, int n, uint8_t *state, uint32_t timeout_ms);
    /* connects, optionally sends a string, reads up to n-1 bytes (NUL terminated); bytes read, or < 0 when it cannot connect */
    int (*tcp_banner)(uint32_t ip, uint16_t port, const char *send, char *out, size_t n, uint32_t timeout_ms);
    /* minor 11: HTTP and HTTPS client (GET). The OS follows redirects and checks https certificates against its CA bundle.
       One request per app at a time: open, read until it returns 0, close (the OS also closes it when the app ends).
       http_open returns the HTTP status (200, 404...) or < 0: -1 no WiFi, -2 connect/TLS/timeout error, -3 not enough RAM
       (https needs ~40 KB free), -4 a request is already open. http_read returns the bytes read into buf (0 = end), or < 0. */
    int (*http_open)(const char *url, uint32_t timeout_ms);
    int (*http_read)(char *buf, size_t n);
    void (*http_close)(void);
    uintptr_t reserved[2];
} cpos_netx_api_t;

/* ---- interface theme (minor 10) --------------------------------------------- */
/* The look the user picked in System > Appearance, as RGB565. An app that draws its top bar and
   highlights from these follows the user's colour and theme. Read it again on every frame you draw:
   it can change while the app runs only through the launcher, so a copy per launch is also fine. */
typedef struct {
    uint16_t bg;       /* screen background */
    uint16_t panel;    /* cards, rows, boxes */
    uint16_t edge;     /* outlines */
    uint16_t sel;      /* highlighted row or tile background */
    uint16_t txt;      /* main text */
    uint16_t dim;      /* secondary text */
    uint16_t acc;      /* accent colour chosen by the user (highlights, selection) */
    uint16_t bar;      /* fill of the top bar (the accent) */
    uint16_t bar_ink;  /* text and icons on the top bar: dark or light, whichever reads on bar */
    uint16_t ok, warn, err;
    uint8_t theme;     /* index of the background theme */
    uint8_t accent;    /* index of the accent colour */
} cpos_theme_t;

typedef struct {
    void (*get)(cpos_theme_t *out);
    uintptr_t reserved[3];
} cpos_theme_api_t;

/* ---- the table ------------------------------------------------------------------- */
struct cpos_api {
    uint32_t abi_major;
    uint32_t abi_minor;
    uint32_t size;

    /* system */
    uint32_t (*millis)(void);
    uint32_t (*micros)(void);
    int64_t (*timer_us)(void);
    void (*delay_ms)(uint32_t ms);
    void (*delay_us)(uint32_t us);
    uint32_t (*random32)(void);
    void (*log)(const char *s);
    void *(*malloc)(size_t n);
    void *(*calloc)(size_t n, size_t sz);
    void *(*realloc)(void *p, size_t n);
    void (*free)(void *p);
    size_t (*free_heap)(void);
    int (*exit_requested)(void);
    void (*exit_app)(int code); /* does not return */
    void (*kbd_state)(cpos_kbd_t *out);
    uintptr_t reserved[8]; /* room for minor additions to the base table */

    cpos_gfx_api_t gfx;
    cpos_audio_api_t audio;
    cpos_imu_api_t imu;
    cpos_power_api_t power;
    cpos_gpio_api_t gpio;
    cpos_prefs_api_t prefs;
    cpos_net_api_t net;
    cpos_libc_t libc;
    /* minor 1 */
    cpos_ble_api_t ble;
    cpos_crypto_api_t crypto;
    /* minor 2 */
    cpos_rtos_api_t rtos;
    cpos_media_api_t media;
    /* minor 4 */
    cpos_intent_api_t intent;
    /* minor 5 */
    cpos_lora_api_t lora;
    /* minor 8 */
    cpos_ble_srv_api_t ble_srv;
    /* minor 9 */
    cpos_netx_api_t netx;
    /* minor 10 */
    cpos_theme_api_t theme;
};

#ifdef __cplusplus
}
#endif

#endif /* CPOS_ABI_H */
