/* The PET: experience earned by what the apps do. The rules live in pet_core.h (host tested); this file
   keeps the state in NVS ("os" / "pet") and gives it to the PET screen (cpos_ui/pet_ui.c). Flash writes are batched: at most
   one per minute while an app runs, plus one when the app closes. */
#include "pet.h"
#include "pet_core.h"
#include "esp_timer.h"
#include "nvs.h"
#include <string.h>

#define FLUSH_MS 60000

static pet_data s_d;
static pet_clock s_c;
static int s_loaded, s_dirty;
static uint32_t s_flush_at;

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void load(void) {
    if (s_loaded) return;
    s_loaded = 1;
    nvs_handle_t h;
    if (nvs_open("os", NVS_READONLY, &h) != ESP_OK) return;
    pet_data d;
    size_t n = sizeof d;
    if (nvs_get_blob(h, "pet", &d, &n) == ESP_OK && n == sizeof d) s_d = d;
    nvs_close(h);
}

void cpos_pet_flush(void) {
    if (!s_dirty) return;
    nvs_handle_t h;
    if (nvs_open("os", NVS_READWRITE, &h) == ESP_OK) {
        if (nvs_set_blob(h, "pet", &s_d, sizeof s_d) == ESP_OK && nvs_commit(h) == ESP_OK) s_dirty = 0;
        nvs_close(h);
    }
    s_flush_at = now_ms();
}

void cpos_pet_event(int kind) {
    load();
    uint32_t t = now_ms();
    pet_award(&s_d, &s_c, kind, t);
    s_dirty = 1;
    if ((uint32_t)(t - s_flush_at) >= FLUSH_MS) cpos_pet_flush();
}

const pet_data *cpos_pet_data(void) {
    load();
    return &s_d;
}
