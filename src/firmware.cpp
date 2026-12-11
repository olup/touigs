#include "game.hpp"

#include <Adafruit_ST7789.h>
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

#include <algorithm>
#include <cstdlib>

namespace {

constexpr uint8_t power_latch = 2;
constexpr uint8_t plus_button = 4;
constexpr uint8_t power_button = 5;
constexpr uint8_t speaker_enable = 7;

constexpr uint8_t lcd_cs = 21;
constexpr uint8_t lcd_clock = 38;
constexpr uint8_t lcd_data = 39;
constexpr uint8_t lcd_reset = 40;
constexpr uint8_t lcd_dc = 45;
constexpr uint8_t backlight = 46;
constexpr uint8_t backlight_pwm = 0;
constexpr uint8_t backlight_level = 38;

constexpr uint8_t i2c_sda = 42;
constexpr uint8_t i2c_scl = 41;
constexpr uint8_t touch_reset = 47;
constexpr uint8_t touch_irq = 48;
constexpr uint8_t touch_address = 0x15;
constexpr uint8_t imu_address = 0x6b;
constexpr int scale = 3;
constexpr int lcd_size = mousse::size * scale;

Adafruit_ST7789 lcd(&SPI, lcd_cs, lcd_dc, lcd_reset);
Preferences preferences;
mousse::Game game;
mousse::Frame frame;

bool imu_ready = false;
volatile bool touch_pending = false;
bool dirty = false;
bool storage_open = false;
bool shutting_down = false;
uint32_t last_touch = 0;
uint32_t next_save_attempt = 0;

struct Button {
    uint8_t pin;
    bool last_read = false;
    bool stable = false;
    uint32_t changed_at = 0;

    // Sample the boot state so holding PWR to turn on will not turn it back off.
    void begin() {
        pinMode(pin, INPUT_PULLUP);
        last_read = stable = digitalRead(pin) == LOW;
        changed_at = millis();
    }

    bool pressed(uint32_t now) {
        const bool reading = digitalRead(pin) == LOW;
        if (reading != last_read) {
            last_read = reading;
            changed_at = now;
        }
        if (last_read != stable && now - changed_at >= 30) {
            stable = last_read;
            return stable;
        }
        return false;
    }
};

Button plus{plus_button};
Button power{power_button};

bool read_registers(uint8_t address, uint8_t reg, uint8_t* data, size_t count) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(address, count) != count) {
        return false;
    }
    for (size_t i = 0; i < count; ++i) data[i] = Wire.read();
    return true;
}

bool write_register(uint8_t address, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool init_imu() {
    uint8_t id = 0;
    if (!read_registers(imu_address, 0x00, &id, 1) || id != 0x05) return false;

    // CTRL1 enables register auto-increment and little-endian reads.
    // CTRL2 selects +/-2 g and 125 Hz. CTRL7 enables only the accelerometer.
    return write_register(imu_address, 0x08, 0x00) &&
           write_register(imu_address, 0x02, 0x40) &&
           write_register(imu_address, 0x03, 0x06) &&
           write_register(imu_address, 0x08, 0x01);
}

void IRAM_ATTR on_touch() {
    touch_pending = true;
}

mousse::Point read_tap(uint32_t now) {
    noInterrupts();
    const bool ready = touch_pending;
    touch_pending = false;
    interrupts();
    if (!ready || now - last_touch < 120) return {-1, -1};

    uint8_t data[6]{};
    if (!read_registers(touch_address, 0x01, data, sizeof(data)) || data[1] == 0) {
        return {-1, -1};
    }
    const int event = data[2] >> 6;
    if (event == 1) return {-1, -1};
    const int x = ((data[2] & 0x0f) << 8) | data[3];
    const int y = ((data[4] & 0x0f) << 8) | data[5];
    if (x >= lcd_size || y >= lcd_size) return {-1, -1};
    last_touch = now;
    return {x / scale, y / scale};
}

void read_tilt(mousse::Input& input) {
    uint8_t data[6]{};
    if (!imu_ready || !read_registers(imu_address, 0x35, data, sizeof(data))) return;

    const auto x = static_cast<int16_t>(data[0] | (data[1] << 8));
    const auto y = static_cast<int16_t>(data[2] | (data[3] << 8));
    const auto z = static_cast<int16_t>(data[4] | (data[5] << 8));
    input.tilt_x = std::clamp(x / 82, -100, 100);
    input.tilt_y = std::clamp(-y / 82, -100, 100);

    // The IMU is on the back of the LCD board, with +Z pointing out of the back.
    // In the ±2 g range one g is 16384 counts.
    constexpr int one_g = 16'384;
    input.face_down = z >= one_g * 3 / 4 && z <= one_g * 5 / 4 &&
                      std::abs(x) < one_g * 2 / 5 && std::abs(y) < one_g * 2 / 5;
}

void show_frame() {
    game.draw(frame);
    uint16_t line[lcd_size];
    lcd.startWrite();
    lcd.setAddrWindow(0, 0, lcd_size, lcd_size);
    for (int y = 0; y < mousse::size; ++y) {
        for (int x = 0; x < mousse::size; ++x) {
            const auto color = frame[y * mousse::size + x];
            std::fill_n(line + x * scale, scale, color);
        }
        for (int repeat = 0; repeat < scale; ++repeat) {
            lcd.writePixels(line, lcd_size, true, false);
        }
    }
    lcd.endWrite();
}

bool open_storage() {
    if (!storage_open) storage_open = preferences.begin("mousse", false);
    return storage_open;
}

mousse::Snapshot load_snapshot() {
    mousse::Snapshot saved{};
    if (!open_storage()) return {};
    const auto length = preferences.getBytesLength("pond");
    if (length != saved.size() && length != mousse::legacy_save_size) return {};
    if (preferences.getBytes("pond", saved.data(), length) != length) return {};
    if (length == mousse::legacy_save_size && saved[0] != 1) return {};
    return saved;
}

bool store_snapshot() {
    const auto saved = game.snapshot();
    return open_storage() && preferences.putBytes("pond", saved.data(), saved.size()) == saved.size();
}

void sleep_board() {
    lcd.enableSleep(true);
    detachInterrupt(digitalPinToInterrupt(touch_irq));

    // On battery PWR temporarily holds the supply up, so wait for its release.
    while (digitalRead(power_button) == LOW) delay(10);
    digitalWrite(power_latch, LOW);

    // USB can keep the ESP32 powered after dropping the battery latch.
    rtc_gpio_pullup_en(GPIO_NUM_5);
    rtc_gpio_pulldown_dis(GPIO_NUM_5);
    esp_sleep_enable_ext0_wakeup(GPIO_NUM_5, 0);
    esp_deep_sleep_start();
}

} // namespace

void setup() {
    pinMode(power_latch, OUTPUT);
    digitalWrite(power_latch, HIGH);
    rtc_gpio_deinit(GPIO_NUM_5);
    power.begin();
    plus.begin();
    pinMode(speaker_enable, OUTPUT);
    digitalWrite(speaker_enable, LOW);

    Serial.begin(115200);
    SPI.begin(lcd_clock, -1, lcd_data, lcd_cs);
    lcd.init(lcd_size, lcd_size, SPI_MODE0);
    lcd.setRotation(2); // Adafruit rotation 2 is Waveshare's unrotated RGB panel.
    lcd.invertDisplay(true);
    ledcSetup(backlight_pwm, 5000, 8);
    ledcAttachPin(backlight, backlight_pwm);
    ledcWrite(backlight_pwm, 0);

    Wire.begin(i2c_sda, i2c_scl, 400000);
    pinMode(touch_reset, OUTPUT);
    digitalWrite(touch_reset, LOW);
    delay(30);
    digitalWrite(touch_reset, HIGH);
    delay(50);
    pinMode(touch_irq, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(touch_irq), on_touch, FALLING);
    imu_ready = init_imu();
    if (!imu_ready) Serial.println("QMI8658 introuvable");

    game.wake(millis(), load_snapshot());
    game.update(millis());
    show_frame();
    ledcWrite(backlight_pwm, backlight_level);
}

void loop() {
    const uint32_t now = millis();
    if (!shutting_down) {
        mousse::Input input;
        input.tap = read_tap(now);
        input.blanket = plus.pressed(now);
        input.power = power.pressed(now);
        read_tilt(input);
        const auto effects = game.update(now, input);
        if (effects.redraw) show_frame();
        if (effects.save && !dirty) next_save_attempt = now;
        dirty |= effects.save;
        shutting_down = effects.sleep;
        if (shutting_down) ledcWrite(backlight_pwm, 0);
    }

    if (dirty && static_cast<int32_t>(now - next_save_attempt) >= 0) {
        dirty = !store_snapshot();
        if (dirty) {
            Serial.println("Nouvelle tentative de sauvegarde dans 1 s");
            next_save_attempt = now + 1000;
        }
    }
    if (shutting_down && !dirty) sleep_board();
    delay(10);
}
