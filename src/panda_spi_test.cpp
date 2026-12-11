#include "demo.hpp"

#include <Adafruit_ST7789.h>
#include <Arduino.h>
#include <SPI.h>

namespace {

using mousse::panda::demo_frames;
using mousse::panda::demo_frames_per_clip;
using mousse::panda::demo_pose;
using mousse::panda::Panda;
using mousse::panda::frame_ms;

constexpr int lcd_cs = 21;
constexpr int lcd_clock = 38;
constexpr int lcd_data = 39;
constexpr int lcd_dc = 45;
constexpr int lcd_reset = 40;
constexpr int width = 240;
constexpr int scale = width / mousse::size;

Adafruit_ST7789 lcd(&SPI, lcd_cs, lcd_dc, lcd_reset);

struct Timings {
    uint32_t render_total = 0;
    uint32_t render_peak = 0;
    uint32_t lcd_total = 0;
    uint32_t lcd_peak = 0;
    unsigned over_budget = 0;
    unsigned frames = 0;

    void add(uint32_t render_us, uint32_t lcd_us) {
        render_total += render_us;
        lcd_total += lcd_us;
        render_peak = std::max(render_peak, render_us);
        lcd_peak = std::max(lcd_peak, lcd_us);
        over_budget += render_us + lcd_us > frame_ms * 1000;
        ++frames;
    }

    void report() const {
        Serial.printf("PANDA SPI OK frames=%u render_avg_us=%lu render_max_us=%lu "
                      "lcd_avg_us=%lu lcd_max_us=%lu over_100ms=%u free_heap=%u\n",
                      frames, static_cast<unsigned long>(render_total / frames),
                      static_cast<unsigned long>(render_peak),
                      static_cast<unsigned long>(lcd_total / frames),
                      static_cast<unsigned long>(lcd_peak), over_budget, ESP.getFreeHeap());
    }
};

void show_frame(const mousse::Frame& frame) {
    uint16_t line[width];
    lcd.startWrite();
    lcd.setAddrWindow(0, 0, width, width);
    for (int y = 0; y < mousse::size; ++y) {
        for (int x = 0; x < mousse::size; ++x) {
            std::fill_n(line + x * scale, scale, frame[y * mousse::size + x]);
        }
        for (int repeat = 0; repeat < scale; ++repeat) {
            lcd.writePixels(line, width, true, false);
        }
    }
    lcd.endWrite();
}

} // namespace

void setup() {
    Serial.begin(115200);
    SPI.begin(lcd_clock, -1, lcd_data, lcd_cs);
    lcd.init(width, width, SPI_MODE0);
    lcd.setRotation(2);
    lcd.invertDisplay(true);
    Serial.printf("PANDA ST7789 START cpu=%uMHz\n", ESP.getCpuFreqMHz());
}

void loop() {
    static Panda panda;
    static Timings timings;
    static unsigned frame_number = 0;

    const auto pose = demo_pose(frame_number);

    const uint32_t start = micros();
    const auto& frame = panda.draw(pose.clip, pose.index, pose.tilt);
    const uint32_t drawn = micros();
    show_frame(frame);
    const uint32_t sent = micros();
    timings.add(drawn - start, sent - drawn);
    ++frame_number;

    if (pose.index == demo_frames_per_clip - 1) {
        timings.report();
    }
    if (timings.frames == demo_frames) {
        timings = {};
    }

    const uint32_t elapsed_ms = (micros() - start) / 1000;
    delay(elapsed_ms < frame_ms ? frame_ms - elapsed_ms : 1);
}
