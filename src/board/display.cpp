#include "board.hpp"

#include <Adafruit_ST7789.h>
#include <Arduino.h>
#include <SPI.h>
#include <driver/gpio.h>

#include <algorithm>

namespace board {
namespace {

constexpr uint8_t lcd_cs = 21;
constexpr uint8_t lcd_clock = 38;
constexpr uint8_t lcd_data = 39;
constexpr uint8_t lcd_reset = 40;
constexpr uint8_t lcd_dc = 45;
constexpr gpio_num_t backlight = GPIO_NUM_46;
constexpr uint8_t backlight_pwm = 0;
constexpr uint8_t backlight_level = 38;
constexpr uint32_t lcd_spi_hz = 32'000'000;
constexpr int scale = 3;
constexpr int lcd_size = mousse::size * scale;

Adafruit_ST7789 lcd(&SPI, lcd_cs, lcd_dc, lcd_reset);
bool lit = false;

} // namespace

void display_begin() {
    gpio_set_level(backlight, 0);
    pinMode(backlight, OUTPUT);
    gpio_hold_dis(backlight);
    SPI.begin(lcd_clock, -1, lcd_data, lcd_cs);
    lcd.init(lcd_size, lcd_size, SPI_MODE0);
    lcd.setSPISpeed(lcd_spi_hz);
    lcd.setRotation(2); // Waveshare's unrotated RGB panel.
    lcd.invertDisplay(true);

    ledcSetup(backlight_pwm, 5000, 8);
    ledcAttachPin(backlight, backlight_pwm);
    ledcWrite(backlight_pwm, 0);
}

void display(const mousse::Frame& frame) {
    // Scale one row at a time, then send all three copies in one SPI call.
    uint16_t rows[lcd_size * scale];
    lcd.startWrite();
    lcd.setAddrWindow(0, 0, lcd_size, lcd_size);
    for (int y = 0; y < mousse::size; ++y) {
        for (int x = 0; x < mousse::size; ++x) {
            std::fill_n(rows + x * scale, scale, frame[y * mousse::size + x]);
        }
        for (int repeat = 1; repeat < scale; ++repeat) {
            std::copy_n(rows, lcd_size, rows + repeat * lcd_size);
        }
        lcd.writePixels(rows, lcd_size * scale);
    }
    lcd.endWrite();
    if (!lit) {
        ledcWrite(backlight_pwm, backlight_level);
        lit = true;
    }
}

void display_off() {
    ledcWrite(backlight_pwm, 0);
    ledcDetachPin(backlight);
    gpio_set_level(backlight, 0);
    pinMode(backlight, OUTPUT);
    gpio_hold_en(backlight);
    lcd.enableSleep(true);
}

} // namespace board
