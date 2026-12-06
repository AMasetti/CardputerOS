/* Deep sleep. Wake sources: the keyboard controller's INT line (GPIO11, low on any key event) and the G0
   button (GPIO0, low when pressed), both through EXT1. The chip restarts from the reset vector on wake, so
   the OS comes back to the launcher; the key that woke it is not delivered to anything. */
#include "hal.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

void hal_deep_sleep(void) {
#ifdef CONFIG_CPOS_EMULATOR
    return; /* QEMU has no deep sleep: keep running */
#else
    hal_display_sleep();
    /* a key still held would wake the chip at once: wait for release (3 s at most) */
    for (int i = 0; i < 300 && (hal_kbd_any_down() || hal_btn_a()); i++) vTaskDelay(pdMS_TO_TICKS(10));
    hal_kbd_sleep_prepare();

    static const int wake_pins[] = {PIN_KB_INT, PIN_BTN_A};
    uint64_t mask = 0;
    for (unsigned i = 0; i < sizeof(wake_pins) / sizeof(wake_pins[0]); i++) {
        int p = wake_pins[i];
        rtc_gpio_init(p);
        rtc_gpio_set_direction(p, RTC_GPIO_MODE_INPUT_ONLY);
        rtc_gpio_pulldown_dis(p);
        rtc_gpio_pullup_en(p); /* both lines idle high; the pull-up must survive the sleep */
        mask |= 1ULL << p;
    }
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW);

    gpio_set_level(PIN_LCD_BL, 0); /* backlight stays dark during the sleep */
    gpio_hold_en(PIN_LCD_BL);
    gpio_deep_sleep_hold_en();
    esp_deep_sleep_start();
#endif
}
