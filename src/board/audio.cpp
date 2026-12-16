#include "board.hpp"
#include "breath.hpp"
#include "sound.hpp"

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/i2s.h>
#include <esp_rom_gpio.h>
#include <soc/gpio_sig_map.h>

#include <array>
#include <atomic>

namespace board {
namespace {

constexpr uint8_t dac = 0x18; // ES8311
constexpr uint8_t adc = 0x40; // ES7210
constexpr gpio_num_t amplifier = GPIO_NUM_7;
constexpr int mclk = 8;
constexpr int bclk = 9;
constexpr int lrck = 10;
constexpr int din = 11;
constexpr int dout = 12;
constexpr i2s_port_t port = I2S_NUM_0;
constexpr unsigned block_frames = 80;
constexpr unsigned dma_buffers = 6;
static_assert(touig::sound_rate == Breath::sample_rate);
constexpr unsigned fade_samples = Breath::sample_rate / 100;
constexpr uint32_t dma_ms = block_frames * dma_buffers * 1000 / Breath::sample_rate;

enum class Output { silent, starting, playing, draining };

struct Stereo {
    int16_t left;
    int16_t right;
};
static_assert(sizeof(Stereo) == 4);

struct Register {
    uint8_t address;
    uint8_t value;
};

bool installed = false;
bool microphone = false;
bool speaker = false;

std::atomic<unsigned> requested{static_cast<unsigned>(touig::Sound::none)};
std::atomic<bool> playing{false};
std::atomic<unsigned> fade_requested{0};
std::atomic<int> level{0};
std::atomic<unsigned> microphone_rms{0};

Output output = Output::silent;
uint32_t stage_since = 0;
uint32_t silent_since = 0;
unsigned fade_remaining = 0;
Synth synth;
std::array<Stereo, block_frames> tx{};
size_t tx_offset = sizeof(tx);
Breath left_mic;
Breath right_mic;

template<size_t N>
bool configure(uint8_t chip, const Register (&registers)[N]) {
    for (const auto reg : registers) {
        if (!write_register(chip, reg.address, reg.value)) {
            Serial.printf("Audio I2C 0x%02x: echec au registre 0x%02x\n", chip, reg.address);
            return false;
        }
    }
    return true;
}

bool init_dac() {
    if (!write_register(dac, 0x00, 0x1f)) return false;
    delay(5);
    // MCLK from ESP32, codec slave, 256 Fs, Philips I2S 16-bit. Bring up
    // the analog output at zero PCM with the external amplifier disabled.
    constexpr Register registers[]{
        {0x00, 0x00}, {0x01, 0x30},
        {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00},
        {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xff},
        {0x00, 0x80}, {0x01, 0x3f}, {0x09, 0x0c}, {0x0a, 0x0c},
        {0x0d, 0x01}, {0x0e, 0x02}, {0x12, 0x00}, {0x13, 0x10},
        {0x1c, 0x6a}, {0x37, 0x08}, {0x44, 0x00}, {0x32, 0xb3},
        {0x31, 0x00},
    };
    return configure(dac, registers);
}

bool init_adc() {
    if (!write_register(adc, 0x00, 0xff)) return false;
    delay(5);
    // MCLK at 256 Fs, slave, standard stereo I2S on SDOUT1. Both onboard
    // microphones are on ADC1/2. ADC3/4 remain powered down.
    constexpr Register registers[]{
        {0x00, 0x41}, {0x01, 0x3f}, {0x09, 0x30}, {0x0a, 0x30},
        {0x23, 0x2a}, {0x22, 0x0a}, {0x21, 0x2a}, {0x20, 0x0a},
        {0x08, 0x10}, {0x06, 0x00}, {0x07, 0x20}, {0x02, 0xc1}, {0x04, 0x01}, {0x05, 0x00},
        {0x11, 0x60}, {0x12, 0x00},
        {0x40, 0x43}, {0x41, 0x70}, {0x42, 0x70}, // 2.87 V bias
        {0x43, 0x1a}, {0x44, 0x1a}, {0x45, 0x00}, {0x46, 0x00}, // 30 dB
        {0x47, 0x08}, {0x48, 0x08}, {0x49, 0x08}, {0x4a, 0x08},
        {0x4b, 0x00}, {0x4c, 0xff},
        // ES7210 CLOCK_OFF: enable MCLK and both ADC12 clocks (bits 0,1,3).
        // Master-mode clocks and the unused ADC34 pair stay off.
        {0x01, 0x34},
        {0x00, 0x71}, {0x00, 0x41},
    };
    return configure(adc, registers);
}

void write_audio(uint32_t now) {
    if (fade_requested.exchange(0)) {
        if (output == Output::starting) {
            synth.start(touig::Sound::none);
        } else if (output == Output::playing && !fade_remaining) {
            fade_remaining = fade_samples;
        }
    }
    if (output == Output::silent && requested.load() != 0) {
        playing = true;
        const auto sound = static_cast<touig::Sound>(requested.exchange(0));
        synth.start(sound);
        gpio_set_level(amplifier, 1);
        output = Output::starting;
        stage_since = now;
    }
    if (output == Output::starting && now - stage_since >= 15) output = Output::playing;

    // Feed zeros before and after the clip. Keep any unwritten suffix for
    // the next tick and let the driver clear buffers if the task stalls.
    for (unsigned block = 0; block < 2; ++block) {
        if (tx_offset == sizeof(tx)) {
            if (output == Output::playing && !synth.active()) {
                output = Output::draining;
                stage_since = now;
            }
            for (auto& frame : tx) {
                int16_t pcm = output == Output::playing ? synth.next_sample() : 0;
                if (fade_remaining) {
                    pcm = static_cast<int16_t>(pcm * static_cast<int>(fade_remaining) / static_cast<int>(fade_samples));
                    if (--fade_remaining == 0) synth.start(touig::Sound::none);
                }
                frame = {pcm, pcm};
            }
            tx_offset = 0;
        }
        size_t written = 0;
        const auto* samples = reinterpret_cast<const uint8_t*>(tx.data());
        i2s_write(port, samples + tx_offset, sizeof(tx) - tx_offset, &written, 0);
        tx_offset += written;
        if (tx_offset != sizeof(tx)) break;
    }
    if (output == Output::draining && now - stage_since >= dma_ms + 10) {
        gpio_set_level(amplifier, 0);
        silent_since = now;
        output = Output::silent;
        playing = false;
    }
}

void read_audio(uint32_t now) {
    const bool measure = microphone && output == Output::silent && now - silent_since >= 150 + dma_ms;
    if (!measure) {
        left_mic.suppress();
        right_mic.suppress();
        level = 0;
        microphone_rms = 0;
    }

    // Consume every available buffer, including while the speaker is active.
    // The sample block is local and is only here to drain the I2S driver.
    std::array<Stereo, block_frames> samples;
    for (unsigned block = 0; block < dma_buffers; ++block) {
        size_t bytes = 0;
        i2s_read(port, samples.data(), sizeof(samples), &bytes, 0);
        if (bytes == 0) break;
        if (measure) {
            for (size_t i = 0; i < bytes / sizeof(Stereo); ++i) {
                left_mic.push(samples[i].left);
                right_mic.push(samples[i].right);
            }
        }
        if (bytes < sizeof(samples)) break;
    }
    if (measure) {
        level = std::max(left_mic.level(), right_mic.level());
        microphone_rms = std::max(left_mic.rms(), right_mic.rms());
    }
}

} // namespace

void audio_begin() {
    gpio_set_level(amplifier, 0);
    pinMode(amplifier, OUTPUT);
    gpio_hold_dis(amplifier);

    i2s_config_t config{};
    config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX);
    config.sample_rate = Breath::sample_rate;
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    config.dma_buf_count = dma_buffers;
    config.dma_buf_len = block_frames;
    config.tx_desc_auto_clear = true;
    config.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    config.bits_per_chan = I2S_BITS_PER_CHAN_16BIT;
    const i2s_pin_config_t pins{mclk, bclk, lrck, dout, din};

    auto error = i2s_driver_install(port, &config, 0, nullptr);
    installed = error == ESP_OK;
    if (installed) error = i2s_set_pin(port, &pins);
    if (error != ESP_OK) {
        Serial.printf("I2S: %s\n", esp_err_to_name(error));
        if (installed) i2s_driver_uninstall(port);
        installed = false;
        return;
    }
    i2s_zero_dma_buffer(port);
    speaker = init_dac();
    microphone = init_adc();
    Serial.printf("Audio ES8311=%s ES7210=%s\n", speaker ? "OK" : "erreur",
                  microphone ? "OK" : "erreur");
}

void audio_tick() {
    if (!installed) return;
    const uint32_t now = millis();
    if (speaker) write_audio(now);
    read_audio(now);
}

void play(touig::Sound sound) {
    if (speaker && sound != touig::Sound::none) requested = static_cast<unsigned>(sound);
}

void silence() {
    requested = 0;
    fade_requested = 1;
}

AudioStatus audio_status() {
    const bool active = playing.load() || requested.load() != 0;
    return {active ? 0 : level.load(), active ? 0 : microphone_rms.load(),
            microphone, speaker, active};
}

void audio_off() {
    gpio_set_level(amplifier, 0);
    gpio_hold_en(amplifier);
    if (!installed) return;
    if (speaker) {
        write_register(dac, 0x31, 0x60); // Mute DAC before removing clocks.
        write_register(dac, 0x0e, 0xff);
        write_register(dac, 0x0d, 0xfa);
    }
    if (microphone) {
        write_register(adc, 0x4b, 0xff);
        write_register(adc, 0x4c, 0xff);
        write_register(adc, 0x01, 0x1f);
    }
    i2s_stop(port);
    i2s_driver_uninstall(port);
    for (int pin : {mclk, bclk, lrck, dout}) {
        digitalWrite(pin, LOW);
        esp_rom_gpio_connect_out_signal(pin, SIG_GPIO_OUT_IDX, false, false);
        pinMode(pin, OUTPUT);
    }
}

} // namespace board
