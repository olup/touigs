#include "board.hpp"
#include "button.hpp"
#include "motion.hpp"
#include "touch.hpp"

#include <Arduino.h>
#include <Wire.h>

#include <algorithm>

namespace board {
namespace {

constexpr uint8_t i2c_sda = 42;
constexpr uint8_t i2c_scl = 41;
constexpr uint8_t touch_reset = 47;
constexpr uint8_t touch_irq = 48;
constexpr uint8_t touch_address = 0x15;
constexpr uint8_t imu_address = 0x6b;
constexpr uint8_t imu_irq = 6;
constexpr uint8_t minus_pin = 0;
constexpr uint8_t plus_pin = 4;
constexpr uint8_t power_pin = 5;

portMUX_TYPE touch_lock = portMUX_INITIALIZER_UNLOCKED;
bool touch_pending = false;
// The CST816 may not answer until the first contact. Once awake, sample it
// alongside the IMU so a swipe does not depend on every IRQ being delivered.
bool touch_configured = false;
constexpr uint8_t disable_auto_sleep = 0xfe;
#ifdef CACTUS_DIAG
uint8_t touch_id = 0;
unsigned touch_signals = 0, touch_packets = 0, touch_errors = 0;
unsigned touch_starts = 0, touch_samples = 0;
int last_x = -1, last_y = -1;
bool touching = false;
#endif
Touch touch;

Button minus_button;
Button plus_button;
Button power_button;

Motion motion;
MotionReading imu_sample;
bool imu_ready = false;
unsigned imu_errors = 0;
uint32_t next_imu_init = 0;
uint32_t imu_retry = 500;
uint32_t last_imu_sample = 0;

bool init_imu() {
    uint8_t id = 0;
    if (!read_registers(imu_address, 0x00, &id, 1) || id != 0x05) return false;

    // CTRL1 enables auto-increment and little-endian reads.
    // CTRL2 selects +/-2 g and 125 Hz. CTRL7 enables only the accelerometer.
    return write_register(imu_address, 0x08, 0x00) &&
           write_register(imu_address, 0x02, 0x40) &&
           write_register(imu_address, 0x03, 0x06) &&
           write_register(imu_address, 0x08, 0x01);
}

void IRAM_ATTR on_touch() {
    portENTER_CRITICAL_ISR(&touch_lock);
    touch_pending = true;
    portEXIT_CRITICAL_ISR(&touch_lock);
}

void read_touch(uint32_t now) {
    portENTER_CRITICAL(&touch_lock);
    const bool ready = touch_pending;
    touch_pending = false;
    portEXIT_CRITICAL(&touch_lock);

#ifdef CACTUS_DIAG
    if (ready) ++touch_signals;
#endif
    if (!ready && !touch_configured) return;

    uint8_t data[6]{};
    if (!read_registers(touch_address, 0x01, data, sizeof(data))) {
#ifdef CACTUS_DIAG
        ++touch_errors;
#endif
        touch_configured = false;
        return;
    }
#ifdef CACTUS_DIAG
    ++touch_packets;
#endif
    touch.packet(data, now);
    if (!touch_configured) {
        touch_configured = write_register(touch_address, disable_auto_sleep, 0xff);
    }
}

float read_axis(const uint8_t* data) {
    constexpr float counts_per_g = 16'384;
    return static_cast<int16_t>(data[0] | (data[1] << 8)) / counts_per_g;
}

void read_imu(uint32_t now) {
    if (!imu_ready) {
        if (static_cast<int32_t>(now - next_imu_init) < 0) return;
        imu_ready = init_imu();
        // A stuck bus blocks each attempt for a second, so retry less and less often.
        imu_retry = imu_ready ? 500 : std::min<uint32_t>(imu_retry * 2, 30'000);
        next_imu_init = millis() + imu_retry;
        if (imu_ready) Serial.println("QMI8658 initialise");
        return; // Give the first conversion one sample interval.
    }

    uint8_t data[6]{};
    if (read_registers(imu_address, 0x35, data, sizeof(data))) {
        const Acceleration sample{read_axis(data), read_axis(data + 2), read_axis(data + 4)};
        imu_sample = motion.update(sample, now - last_imu_sample);
        last_imu_sample = now;
        imu_errors = 0;
    } else {
        // Preserve the last orientation through a brief bus error. A stale
        // acceleration cannot contribute to a new shake.
        imu_sample.motion = 0;
        if (++imu_errors >= 3) {
            imu_ready = false;
            imu_sample = {};
            motion.reset();
            next_imu_init = now + 500;
            Serial.println("QMI8658 perdu, nouvelle initialisation dans 500 ms");
        }
    }
}

} // namespace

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

void inputs_begin() {
    for (uint8_t pin : {minus_pin, plus_pin, power_pin}) pinMode(pin, INPUT_PULLUP);
    const uint32_t now = millis();
    minus_button.begin(digitalRead(minus_pin) == LOW, now);
    plus_button.begin(digitalRead(plus_pin) == LOW, now);
    power_button.begin(digitalRead(power_pin) == LOW, now);
    pinMode(imu_irq, INPUT);

    Wire.begin(i2c_sda, i2c_scl, 400'000);
    Wire.setTimeOut(2);

    pinMode(touch_reset, OUTPUT);
    digitalWrite(touch_reset, LOW);
    delay(30);
    digitalWrite(touch_reset, HIGH);
    delay(100);
    pinMode(touch_irq, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(touch_irq), on_touch, FALLING);
    uint8_t id = 0;
    if (read_registers(touch_address, 0xa7, &id, 1)) {
        touch_configured = write_register(touch_address, disable_auto_sleep, 0xff);
    }
#ifdef CACTUS_DIAG
    touch_id = id;
    Serial.println("I2C au repos (CST816 peut dormir):");
    for (uint8_t address : {imu_address, uint8_t{0x18}, uint8_t{0x40}}) {
        Wire.beginTransmission(address);
        Serial.printf("  0x%02x: %s\n", address, Wire.endTransmission() == 0 ? "OK" : "sans reponse");
    }
#endif
    pinMode(1, INPUT);
    analogSetPinAttenuation(1, ADC_11db);
}

Input read_inputs(uint32_t now) {
    Input input;
    auto& senses = input.senses;
    senses.mute = minus_button.poll(digitalRead(minus_pin) == LOW, now) == Press::long_press;
    senses.mute_progress = minus_button.held_ms(now);
    senses.bag = plus_button.poll(digitalRead(plus_pin) == LOW, now) == Press::down;

    const auto power = power_button.poll(digitalRead(power_pin) == LOW, now);
    senses.rest = power == Press::short_press;
    input.cut_power = power == Press::long_press;

    read_touch(now);
    read_imu(now);
    senses.finger = touch.finger(now);
#ifdef CACTUS_DIAG
    if (senses.finger) {
        if (!touching) ++touch_starts;
        ++touch_samples;
        last_x = senses.finger->x;
        last_y = senses.finger->y;
    }
    touching = senses.finger.has_value();
    static uint32_t previous = 0;
    if (now - previous >= 3000) {
        previous = now;
        Serial.printf("TP id=0x%02x actif=%d irq=%u paquets=%u erreurs=%u contacts=%u points=%u dernier=%d,%d\n",
                      touch_id, touch_configured, touch_signals, touch_packets, touch_errors,
                      touch_starts, touch_samples, last_x, last_y);
    }
#endif
    senses.tilt_x = imu_sample.tilt_x;
    senses.tilt_y = imu_sample.tilt_y;
    senses.motion = imu_sample.motion;
    senses.face_down = imu_sample.face_down;
    senses.breath = audio_status().breath;
    return input;
}

void inputs_off() {
    detachInterrupt(digitalPinToInterrupt(touch_irq));
    write_register(imu_address, 0x08, 0x00);
    if (touch_configured || touch.finger(millis())) write_register(touch_address, 0xa5, 0x03);
}

} // namespace board
