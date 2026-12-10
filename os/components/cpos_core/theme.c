/* The interface theme: what the user chose in System > Appearance, shared by the OS screens and apps. */
#include "theme.h"
#include "nvs.h"

static cpos_theme_t s_t;
static int s_built;

static void ensure(void) {
    if (!s_built) { theme_build(&s_t, 0, 0); s_built = 1; }
}

void cpos_theme_init(void) {
    uint8_t th = 0, ac = 0;
    nvs_handle_t h;
    if (nvs_open("os", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, "theme", &th);
        nvs_get_u8(h, "accent", &ac);
        nvs_close(h);
    }
    theme_build(&s_t, th, ac);
    s_built = 1;
}

const cpos_theme_t *cpos_theme(void) {
    ensure();
    return &s_t;
}

void cpos_theme_set(int theme, int accent, int save) {
    theme_build(&s_t, theme, accent);
    s_built = 1;
    if (!save) return;
    nvs_handle_t h;
    if (nvs_open("os", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, "theme", s_t.theme);
        nvs_set_u8(h, "accent", s_t.accent);
        nvs_commit(h);
        nvs_close(h);
    }
}

const char *cpos_theme_name(int i) { return TH_FAMILY[(unsigned)i % CPOS_THEME_COUNT].name; }
const char *cpos_accent_name(int i) { return TH_ACCENT[(unsigned)i % CPOS_ACCENT_COUNT].name; }

static void api_get(cpos_theme_t *out) {
    ensure();
    if (out) *out = s_t;
}

void cpos_theme_fill(cpos_theme_api_t *t) { t->get = api_get; }
