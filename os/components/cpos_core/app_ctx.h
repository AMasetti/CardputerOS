#pragma once
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <dirent.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cpos/abi.h"
#include "gfx.h"
#include "loader.h"
#include "wifi_store.h"
#include "sleep_policy.h"

#define APP_MAX_FILES 12
#define APP_MAX_DIRS 4
#define APP_MAX_CANVAS 12
#define APP_MAX_FDS 8
#define APP_MAX_TASKS 4
#define APP_MAX_MUTEX 16
#define APP_MAX_DECODERS 2

typedef struct alloc_hdr {
    struct alloc_hdr *prev, *next;
    size_t size, pad;
} alloc_hdr_t;

/* Everything that belongs to the running app, released when it exits. */
typedef struct app_ctx {
    cpos_image_t img;
    uint32_t perms;
    volatile int exit_req;
    volatile int done;
    int result;
    jmp_buf jb;
    TaskHandle_t task;
    TaskHandle_t waiter;
    alloc_hdr_t *allocs;
    FILE *files[APP_MAX_FILES];
    DIR *dirs[APP_MAX_DIRS];
    cpos_canvas_t *canvases[APP_MAX_CANVAS];
    int fds[APP_MAX_FDS];
    int prefs_open[8];
    int pwm_pin[8];
    int audio_on, mic_on;
    TaskHandle_t xtask[APP_MAX_TASKS];  /* extra tasks the app created */
    void *mutex[APP_MAX_MUTEX];
    void *mp3[APP_MAX_DECODERS];
    void *http;                          /* open HTTP request (esp_http_client_handle_t), netx.http_open */
} app_ctx_t;

extern app_ctx_t *g_app;
extern const cpos_api_t g_api;

/* runner.c */
int cpos_run_app(const char *path, const char **err); /* blocks until the app ends */
extern void (*cpos_before_app_start)(void);           /* called after loading, right before the app starts */
void cpos_boot_check(char *msg, size_t n);           /* crash report of the previous boot, if any */

/* services shared with the UI */
void cpos_net_fill(cpos_net_api_t *n);
void cpos_netx_fill(cpos_netx_api_t *x);
void cpos_audio_fill(cpos_audio_api_t *a);
void cpos_ble_fill(cpos_ble_api_t *a, cpos_crypto_api_t *c);
void cpos_ble_srv_fill(cpos_ble_srv_api_t *a);
void cpos_app_cleanup_ble(app_ctx_t *a);
void cpos_rtos_fill(cpos_rtos_api_t *a);
void cpos_rtos_exit_point(void);
void cpos_app_stop_tasks(app_ctx_t *a);
void cpos_app_cleanup_rtos(app_ctx_t *a);
void cpos_media_fill(cpos_media_api_t *a);
void cpos_intent_fill(cpos_intent_api_t *a);
void cpos_lora_fill(cpos_lora_api_t *a);
void cpos_app_cleanup_lora(app_ctx_t *a);
/* run one intent in the app at path; returns CPOS_INTENT_* and the value text */
int cpos_run_intent(const char *path, const char *name, const char *args, char *value, size_t vmax, uint32_t timeout_ms);
void cpos_app_cleanup_media(app_ctx_t *a);
void cpos_ui_beep(int hz, int ms);
void cpos_ui_audio_off(void);
void cpos_imu_fill(cpos_imu_api_t *a);
void cpos_app_cleanup_net(app_ctx_t *a);
void cpos_app_cleanup_audio(app_ctx_t *a);
void cpos_app_cleanup_gpio(app_ctx_t *a);
void cpos_app_cleanup_prefs(app_ctx_t *a);
int cpos_has_perm(uint32_t p);
void cpos_check_exit(void);

const cpos_api_t *cpos_api_get(void);
void cpos_app_release(app_ctx_t *a);

/* wifi service (shared by the OS UI and apps) */
typedef struct { char ssid[33]; int8_t rssi; uint8_t open; uint8_t channel; uint8_t bssid[6]; } cpos_scan_t;
int cpos_wifi_ensure(void);                        /* start the radio (idempotent); -1 = not enough RAM or driver error */
int cpos_wifi_scan_blocking(cpos_scan_t *out, int max);
int cpos_wifi_connect(const char *ssid, const char *pass, int timeout_ms); /* 0 on success */
void cpos_wifi_save(const char *ssid, const char *pass); /* remembers it (with the router's BSSID) and makes it the current one */
int cpos_wifi_load(char *ssid, char *pass);        /* 0 if credentials are stored (the current network) */
const ws_list_t *cpos_wifi_saved(void);            /* remembered networks, see wifi_store.h */
void cpos_wifi_forget(const char *ssid);
const char *cpos_wifi_current_ssid(void);

/* deep sleep after inactivity (sleep.c) */
int cpos_sleep_min(void);                          /* minutes, 0 = never */
void cpos_sleep_set_min(int minutes);
int cpos_sleep_in_apps(void);                      /* also sleep while an app is running */
void cpos_sleep_set_in_apps(int on);
void cpos_sleep_inhibit(int delta);                /* +1 / -1 around work that has no key presses (downloads, OTA) */
void cpos_sleep_now(void);
void cpos_sleep_start(void);                       /* the inactivity watcher task */
int cpos_wifi_autoconnect(int timeout_ms);
int cpos_wifi_is_connected(void);
void cpos_wifi_stop(void);
void cpos_net_background_connect(void);           /* saved network + time sync, in a task */
int cpos_net_background_busy(void);
int cpos_time_offset(void);                        /* hours from UTC */
void cpos_time_set_offset(int hours);               /* also applies it */
int cpos_time_valid(void);                          /* 1 once the clock was synced */
