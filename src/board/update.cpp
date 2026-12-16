#ifndef CACTUS_STUB
#include "update.hpp"
#include "board.hpp"
#include "release_key.hpp"
#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_heap_caps.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <atomic>

// Arduino would otherwise accept an untested image before setup() reads the save.
extern "C" bool verifyRollbackLater() { return true; }

namespace board::update {
namespace {
Buffer image;
std::atomic<Phase> phase{Phase::idle};

bool authentic() {
    const auto* p = image.bytes;
    if (!valid_header(p,image.size)) return false;
    uint8_t hash[32];
    if (mbedtls_sha256_ret(p,48,hash,0)) return false;
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    const bool valid = !mbedtls_pk_parse_public_key(&key,signing_key,sizeof(signing_key)) &&
        !mbedtls_pk_verify(&key,MBEDTLS_MD_SHA256,hash,sizeof(hash),p+49,p[48]);
    mbedtls_pk_free(&key);
    return valid && !mbedtls_sha256_ret(p+header_size,image.size-header_size,hash,0) &&
        !std::memcmp(hash,p+16,sizeof(hash));
}

bool write_image() {
    const auto* next = esp_ota_get_next_update_partition(nullptr);
    const size_t size = image.size-header_size;
    if (!next || next == esp_ota_get_running_partition() || size > next->size) return false;
    esp_ota_handle_t h;
    if (esp_ota_begin(next,size,&h) != ESP_OK) return false;
    // Keep flash writes in internal RAM while the PSRAM cache is disabled.
    uint8_t chunk[1024];
    for (size_t pos=0; pos<size; pos+=sizeof(chunk)) {
        const size_t n = std::min(sizeof(chunk),size-pos);
        std::memcpy(chunk,image.bytes+header_size+pos,n);
        if (esp_ota_write(h,chunk,n) != ESP_OK) {
            esp_ota_abort(h);
            return false;
        }
        if (!(pos % 32768)) delay(1);
    }
    if (esp_ota_end(h) != ESP_OK) return false;
    for (size_t pos=0; pos<size; pos+=sizeof(chunk)) {
        const size_t n = std::min(sizeof(chunk),size-pos);
        if (esp_partition_read(next,pos,chunk,n) != ESP_OK ||
            std::memcmp(chunk,image.bytes+header_size+pos,n)) return false;
    }
    return esp_ota_set_boot_partition(next) == ESP_OK;
}
} // namespace

// Called by the BLE host only, except reset after the host has stopped.
// Once ready, only the game task inspects the image and changes the phase.
Status report(uint16_t mtu) {
    Status r{1, uint8_t(phase.load()), uint8_t(version),uint8_t(version>>8),uint8_t(version>>16),
             uint8_t(std::clamp<int>(mtu-8,15,236))};
    for (int i=0;i<4;i++) r[6+i] = uint8_t(image.used>>(8*i));
    return r;
}

void reset() {
    free(image.bytes);
    image = {};
    phase = Phase::idle;
}

void receive(const uint8_t* p, size_t n) {
    const auto state = phase.load();
    if (state == Phase::ready || state == Phase::installing || state == Phase::rebooting) return;
    if (n == 1 && p[0] == 4) { reset(); return; }
    if (n == 5 && p[0] == 1) {
        reset();
        const auto size = number(p+1);
        if (size <= header_size || size > slot_size+header_size) { phase = Phase::rejected; return; }
        auto bytes = static_cast<uint8_t*>(heap_caps_malloc(size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!bytes) { phase = Phase::memory; return; }
        image = {bytes,size,0};
        phase = Phase::receiving;
    } else if (state == Phase::receiving && n > 5 && p[0] == 2) {
        image.append(number(p+1),p+5,n-5);
    } else if (state == Phase::receiving && n == 1 && p[0] == 3 && image.size == image.used) {
        phase = Phase::ready;
    }
}

bool ready() { return phase == Phase::ready; }

void install(uint32_t mv, bool writable) {
    if (!ready()) return;
    phase = Phase::installing;
    if (mv < 3700 || mv > 4500) { phase = Phase::battery; return; }
    if (!authentic()) { phase = Phase::rejected; return; }
    if (!writable) { phase = Phase::save; return; }
    if (!write_image()) { phase = Phase::flash; return; }
    phase = Phase::rebooting;
    Serial.println("OTA verifiee, redemarrage");
    delay(1800);
    esp_restart();
}

bool pending_boot() {
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(),&state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY;
}

void confirm_boot(bool valid) {
    if (valid && esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) return;
    esp_ota_mark_app_invalid_rollback_and_reboot();
    abort();
}
} // namespace board::update
#endif
