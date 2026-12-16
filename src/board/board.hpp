#pragma once

#include "touig.hpp"

namespace board {

struct Input {
    touig::Senses senses;
    bool cut_power = false;
    bool connect = false;
};

struct LoadedSave {
    enum class State { absent, readable, unreadable, error };

    State state;
    touig::Save bytes;
};

struct AudioStatus {
    int breath;
    unsigned microphone_rms;
    bool microphone;
    bool speaker;
    bool playing;
};

void keep_power_on();
void sleep(bool cut_power);

void inputs_begin();
Input read_inputs(uint32_t now);
void inputs_off();

bool read_registers(uint8_t address, uint8_t reg, uint8_t* data, size_t count);
bool write_register(uint8_t address, uint8_t reg, uint8_t value);

void display_begin();
void display(const mousse::Frame& frame);
void display_off();

void audio_begin();
void audio_tick();
void audio_off();
void play(touig::Sound sound);
void silence();
AudioStatus audio_status();

LoadedSave load();
bool store(const touig::Save& save);
bool checkpoint(const touig::Save& save, bool verify_only);
bool preserve(const touig::Save& save);

} // namespace board
