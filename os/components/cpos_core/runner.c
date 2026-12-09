/* Runs one app at a time in its own task, and puts everything back when it ends. */
#include "app_ctx.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_system.h"
#include "hal.h"
#include "esp_timer.h"
#include "xip.h"
#include "esp_heap_caps.h"
#include <string.h>

static const char *TAG = "runner";

#define CRASH_MAGIC 0xC5A5C0DEu
RTC_NOINIT_ATTR static uint32_t s_crash_magic;
RTC_NOINIT_ATTR static char s_crash_app[24];
#define XIP_MAGIC 0x58495021u
RTC_NOINIT_ATTR static uint32_t s_xip_flag; /* the app that was running executes from the flash cache */

void (*cpos_before_app_start)(void);

static void app_task(void *arg) {
    app_ctx_t *a = arg;
    if (setjmp(a->jb) == 0) a->result = a->img.entry(cpos_api_get());
    a->done = 1;
    xTaskNotifyGive(a->waiter);
    vTaskDelete(NULL);
}

void cpos_boot_check(char *msg, size_t n) {
    msg[0] = 0;
    esp_reset_reason_t r = esp_reset_reason();
    bool crash = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
    if (crash && s_crash_magic == CRASH_MAGIC && s_crash_app[0]) {
        s_crash_app[sizeof(s_crash_app) - 1] = 0;
        const char *why = r == ESP_RST_PANIC ? "crashed" : "hung";
        if (s_xip_flag == XIP_MAGIC) {
            /* it ran from flash: from now on this app (and, after two, every app) runs from RAM */
            cpos_xip_note_crash(s_crash_app);
            snprintf(msg, n, "%s %s from flash; it runs from RAM now", s_crash_app, why);
        } else
            snprintf(msg, n, "%s %s and the system restarted", s_crash_app, why);
    }
    s_xip_flag = 0;
    s_crash_magic = 0;
    s_crash_app[0] = 0;
}

int cpos_run_app(const char *path, const char **err) {
    static const char *e0;
    if (!err) err = &e0;
    app_ctx_t *a = heap_caps_calloc(1, sizeof(*a), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!a) { *err = "out of memory"; return -1; }
    int64_t t_load = esp_timer_get_time();
    cpos_app_header_t hdr;
    const char *herr = NULL;
    if (cpos_read_header(path, &hdr, &herr) == 0 && !(hdr.perms & CPOS_PERM_WIFI)) {
        /* an app without the wifi permission gets the WiFi driver's RAM: the radio goes off */
        for (int i = 0; i < 300 && cpos_net_background_busy(); i++) vTaskDelay(pdMS_TO_TICKS(50));
        cpos_wifi_stop();
    }
    /* escalera de reintentos: radio apagada primero (decenas de KB; la app la levanta sola si pide red),
     * y recién después los buffers del launcher (la app los vuelve a pedir, ganan poco) */
    if (cpos_load(path, &a->img, err)) {
        ESP_LOGW(TAG, "load %s failed, stopping WiFi and retrying", path);
        for (int i = 0; i < 300 && cpos_net_background_busy(); i++) vTaskDelay(pdMS_TO_TICKS(50));
        cpos_wifi_stop();
        if (cpos_load(path, &a->img, err)) {
            if (!cpos_before_app_start) {
                ESP_LOGW(TAG, "load %s failed: %s", path, *err);
                free(a);
                return -1;
            }
            ESP_LOGW(TAG, "load %s failed again, releasing launcher buffers", path);
            cpos_before_app_start();
            cpos_before_app_start = NULL;
            gfx_drop_spare();
            if (cpos_load(path, &a->img, err)) {
                ESP_LOGW(TAG, "load %s failed: %s", path, *err);
                free(a);
                return -1;
            }
        }
    }
    /* the caller's big buffers go only now, so the loaded image does not land in (and split) them */
    if (cpos_before_app_start) cpos_before_app_start();
    a->perms = a->img.header.perms;
    uint32_t stack = a->img.header.stack_size;
    if (stack < 4096) stack = 8192;
    if (stack > 32768) stack = 32768;
    for (int i = 0; i < 8; i++) a->pwm_pin[i] = -1;
    for (int i = 0; i < APP_MAX_FDS; i++) a->fds[i] = -1;
    a->waiter = xTaskGetCurrentTaskHandle();

    s_crash_magic = CRASH_MAGIC;
    s_xip_flag = a->img.xip ? XIP_MAGIC : 0;
    strlcpy(s_crash_app, a->img.header.name, sizeof(s_crash_app));
    cpos_xip_note_launch(a->img.header.name, a->img.xip, (unsigned)esp_get_free_heap_size(), (unsigned)((esp_timer_get_time() - t_load) / 1000),
                         (unsigned)a->img.code_size);
    g_app = a;
    ESP_LOGI(TAG, "APPMEM %s %s %s: free=%u int8_largest=%u exec_largest=%u exec_free=%u", a->img.header.name, a->img.header.version, a->img.xip ? "xip" : "ram", (unsigned)esp_get_free_heap_size(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_EXEC), (unsigned)heap_caps_get_free_size(MALLOC_CAP_EXEC));
    ESP_LOGI(TAG, "start %s (stack %u, free heap %u, largest block %u)", a->img.header.name, (unsigned)stack, (unsigned)esp_get_free_heap_size(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));

    if (xTaskCreatePinnedToCore(app_task, "app", stack, a, 5, &a->task, 1) != pdPASS) {
        g_app = NULL;
        cpos_unload(&a->img);
        free(a);
        *err = "cannot start task";
        return -1;
    }

    TickType_t req_at = 0;
    while (!a->done) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(30));
        if (a->done) break;
        if (!a->exit_req && hal_kbd_esc()) a->exit_req = 1;
        if (a->exit_req && !req_at) req_at = xTaskGetTickCount();
        if (a->exit_req && xTaskGetTickCount() - req_at > pdMS_TO_TICKS(2000)) {
            ESP_LOGE(TAG, "app did not stop, restarting");
            esp_restart();
        }
    }
    cpos_app_stop_tasks(a); /* before anything the tasks may use is released */
    int res = a->result;
    ESP_LOGI(TAG, "%s ended (%d)", a->img.header.name, res);
    cpos_app_release(a);
    cpos_unload(&a->img);
    g_app = NULL;
    if (s_xip_flag == XIP_MAGIC) cpos_xip_note_ok();
    s_xip_flag = 0;
    s_crash_magic = 0;
    free(a);
    return res;
}
