#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace board::update {

#define TOUIG_RELEASE 0x102
constexpr uint32_t release_version = TOUIG_RELEASE; // major.minor.patch in three bytes
#ifdef TOUIG_BOOTSTRAP
constexpr uint32_t version = 0;
#else
constexpr uint32_t version = release_version;
#endif
constexpr size_t header_size = 128, slot_size = 0x640000;
constexpr uint8_t magic[] = {'T','G','1','5','4','S','3',1};

inline uint32_t number(const uint8_t* p) {
    return p[0] | p[1]<<8 | p[2]<<16 | uint32_t(p[3])<<24;
}

inline bool valid_header(const uint8_t* bytes, size_t total) {
    return total > header_size && total <= slot_size+header_size &&
        !std::memcmp(bytes, magic, sizeof(magic)) &&
        number(bytes+8) > version && number(bytes+8) <= 0xffffff &&
        number(bytes+12) == total-header_size && bytes[128] == 0xe9 &&
        bytes[48] >= 8 && bytes[48] <= 72 &&
        std::all_of(bytes+49+bytes[48],bytes+128,[](uint8_t b){return b == 0;});
}

enum class Phase : uint8_t { idle, receiving, ready, installing, rebooting, rejected, battery, save, flash, memory };

struct Buffer {
    uint8_t* bytes = nullptr;
    uint32_t size = 0, used = 0;

    // Absolute offsets allow a lost BLE packet to be resent without gaps or duplicates.
    void append(uint32_t offset, const uint8_t* data, size_t length) {
        if (offset != used || length > size-used) return;
        std::memcpy(bytes+used,data,length);
        used += length;
    }
};

using Status = std::array<uint8_t,16>;
Status report(uint16_t mtu);
void receive(const uint8_t* packet, size_t length);
void reset();
bool ready();
void install(uint32_t mv, bool writable);
bool pending_boot();
void confirm_boot(bool valid);
} // namespace board::update
