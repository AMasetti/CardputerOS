#include "hal.h"
#include "driver/gpio.h"
#include "sdkconfig.h"
#include "batt_curve.h"
#include "esp_timer.h"

#ifdef CONFIG_CPOS_EMULATOR
/* the emulator has no ADC calibration hardware: report a fixed battery and keep esp_adc out of the image */
int hal_batt_mv(void) { return 3900; }
#else
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;

static void adc_setup(void) {
    if (s_adc) return;
    adc_oneshot_unit_init_cfg_t u = {.unit_id = ADC_UNIT_1};
    if (adc_oneshot_new_unit(&u, &s_adc) != ESP_OK) return;
    adc_oneshot_chan_cfg_t c = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    adc_oneshot_config_channel(s_adc, ADC_CHANNEL_9, &c); /* GPIO10 */
    adc_cali_curve_fitting_config_t cc = {.unit_id = ADC_UNIT_1, .chan = ADC_CHANNEL_9, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    adc_cali_create_scheme_curve_fitting(&cc, &s_cali);
}

int hal_batt_mv(void) {
    adc_setup();
    if (!s_adc) return 0;
    int sum = 0, n = 0;
    for (int i = 0; i < 8; i++) {
        int raw, mv = 0;
        if (adc_oneshot_read(s_adc, ADC_CHANNEL_9, &raw) != ESP_OK) continue;
        if (s_cali) adc_cali_raw_to_voltage(s_cali, raw, &mv);
        else mv = raw * 3100 / 4095;
        sum += mv;
        n++;
    }
    return n ? (sum / n) * 2 : 0; /* resistor divider 1:2 */
}

#endif

/* The reading is smoothed and mapped with a LiPo curve (batt_curve.h). The UI asks on every redraw, so the
   ADC is sampled at most every 2 s and the last percentage is returned in between. */
static batt_state_t st;

int hal_batt_pct(void) {
    static int cached = -1;
    static int64_t last_us;
    int64_t now = esp_timer_get_time();
    if (cached >= 0 && now - last_us < 2000000) return cached;
    last_us = now;
    cached = batt_update(&st, hal_batt_mv());
    return cached;
}

/* 0 discharging, 1 charging, 2 full: inferred from the voltage (the Cardputer has no charge-status line) */
int hal_batt_charging(void) {
    hal_batt_pct(); /* keeps the state fresh */
    return st.chg;
}

#ifdef CONFIG_CPOS_EMULATOR
int hal_btn_a(void) { return 0; } /* the emulator reads every pin as low */
#else
int hal_btn_a(void) {
    int down = gpio_get_level(PIN_BTN_A) == 0;
    if (down) hal_activity();
    return down;
}
#endif
