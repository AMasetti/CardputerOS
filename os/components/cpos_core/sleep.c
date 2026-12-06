/* Deep-sleep service: the "Sleep after" setting, an inactivity watcher and the sleep itself.
   Policy (when to sleep) is in sleep_policy.h and is host-tested; the hardware part is hal_deep_sleep(). */
#include "app_ctx.h"
#include "hal.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "sdkconfig.h"

static const char *TAG = "sleep";
static volatile int s_inhibit;
static int s_min = -1;   /* minutes of inactivity, 0 = never; -1 = not loaded yet */
static int s_apps;       /* also sleep while an app is running */

static void load(void) {
    if (s_min >= 0) return;
    s_min = 0;
    s_apps = 0;
    nvs_handle_t h;
    if (nvs_open("sys", NVS_READONLY, &h) == ESP_OK) {
        int32_t v;
        if (nvs_get_i32(h, "sleep_min", &v) == ESP_OK) s_min = sp_sanitize(v);
        if (nvs_get_i32(h, "sleep_apps", &v) == ESP_OK) s_apps = v ? 1 : 0;
        nvs_close(h);
    }
}

static void store(const char *key, int v) {
    nvs_handle_t h;
    if (nvs_open("sys", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_i32(h, key, v);
    nvs_commit(h);
    nvs_close(h);
}

int cpos_sleep_min(void) { load(); return s_min; }
void cpos_sleep_set_min(int minutes) { load(); s_min = sp_sanitize(minutes); store("sleep_min", s_min); }
int cpos_sleep_in_apps(void) { load(); return s_apps; }
void cpos_sleep_set_in_apps(int on) { load(); s_apps = on ? 1 : 0; store("sleep_apps", s_apps); }

/* downloads and OS updates run with no key presses: they hold the sleep back */
void cpos_sleep_inhibit(int delta) {
    s_inhibit += delta;
    if (s_inhibit < 0) s_inhibit = 0;
}

void cpos_sleep_now(void) {
#ifdef CONFIG_CPOS_EMULATOR
    return;
#else
    ESP_LOGI(TAG, "deep sleep");
    if (g_app) { /* let the app close its files and give the hardware back first */
        g_app->exit_req = 1;
        for (int i = 0; i < 60 && g_app; i++) vTaskDelay(pdMS_TO_TICKS(50));
    }
    cpos_wifi_stop();
    hal_deep_sleep();
#endif
}

static void watcher(void *arg) {
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        load();
        if (sp_should_sleep(s_min, hal_idle_ms(), g_app != NULL, s_apps, s_inhibit)) cpos_sleep_now();
    }
}

void cpos_sleep_start(void) {
    static bool started;
    if (started) return;
    started = true;
    xTaskCreate(watcher, "sleepw", 3072, NULL, 3, NULL);
}
