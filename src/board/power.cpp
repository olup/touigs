#include "board.hpp"

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

namespace board {
namespace {

constexpr gpio_num_t power_latch = GPIO_NUM_2;
constexpr gpio_num_t plus_button = GPIO_NUM_4;
constexpr gpio_num_t power_button = GPIO_NUM_5;

} // namespace

void keep_power_on() {
    // Preload the digital latch and configure its output while RTC hold still
    // drives the pad. Switch muxes before releasing hold so both sides are high.
    gpio_set_level(power_latch, 1);
    pinMode(power_latch, OUTPUT); // Selects the digital mux while hold is active.
    rtc_gpio_hold_dis(power_latch);
    gpio_deep_sleep_hold_dis();
}

void sleep(bool cut_power) {
    // A held wake button would immediately wake us. The physical PWR
    // switch also keeps the battery supply up until it is released.
    uint32_t released_at = millis();
    while (millis() - released_at < 30) {
        if (digitalRead(power_button) == LOW || (!cut_power && digitalRead(plus_button) == LOW)) {
            released_at = millis();
        }
        delay(5);
    }

    for (const auto pin : {plus_button, power_button}) {
        rtc_gpio_pullup_en(pin);
        rtc_gpio_pulldown_dis(pin);
    }
    ESP_ERROR_CHECK(esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON));
    uint64_t wake_mask = 1ULL << power_button;
    if (digitalRead(plus_button) == HIGH) wake_mask |= 1ULL << plus_button;
    ESP_ERROR_CHECK(esp_sleep_enable_ext1_wakeup(wake_mask, ESP_EXT1_WAKEUP_ANY_LOW));

    // Preload RTC output before changing muxes. USB can keep the MCU alive
    // after a battery cut, in which case deep sleep holds GPIO2 low.
    if (cut_power) gpio_set_level(power_latch, 0);
    rtc_gpio_set_level(power_latch, cut_power ? 0 : 1);
    rtc_gpio_set_direction(power_latch, RTC_GPIO_MODE_OUTPUT_ONLY);
    rtc_gpio_init(power_latch);
    rtc_gpio_hold_en(power_latch);
    gpio_deep_sleep_hold_en(); // Retain GPIO46 low while the LCD sleeps.
    esp_deep_sleep_start();
}

} // namespace board
