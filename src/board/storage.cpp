#include "board.hpp"
#include "ota_clock.hpp"

#include <Arduino.h>
#include <nvs.h>
#include <nvs_flash.h>

#include <cstdio>

extern "C" esp_err_t __real_nvs_flash_init();

// Arduino 2.x erases the default partition on these two initialization
// errors. Keep the existing bytes so a later repair can recover them.
extern "C" esp_err_t __wrap_nvs_flash_init() {
    const auto error = __real_nvs_flash_init();
    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        return ESP_FAIL;
    }
    return error;
}

namespace board {
namespace {

constexpr char save_namespace[] = "cactus";
// Leave the previous firmware's save untouched, including during the first v9 commit.
constexpr char world_key[] = "world9";
constexpr char previous_key[] = "world8";
constexpr char legacy_key[] = "world";
constexpr size_t max_save_bytes = 20 * 1024; // Entire default NVS partition.

class Storage {
public:
    explicit Storage(nvs_open_mode_t mode) : result(nvs_open(save_namespace, mode, &handle)) {}
    ~Storage() { if (result == ESP_OK) nvs_close(handle); }
    Storage(const Storage&) = delete;
    Storage& operator=(const Storage&) = delete;

    nvs_handle_t handle = 0;
    const esp_err_t result;
};

esp_err_t write_blob(nvs_handle_t handle, const char* key, const touig::Save& bytes) {
    auto error = nvs_set_blob(handle, key, bytes.data(), bytes.size());
    if (error == ESP_OK) error = nvs_commit(handle);
    if (error != ESP_OK) Serial.printf("NVS %s: %s\n", key, esp_err_to_name(error));
    return error;
}

LoadedSave read_error(esp_err_t error) {
    Serial.printf("NVS lecture: %s\n", esp_err_to_name(error));
    return {LoadedSave::State::error, {}};
}

} // namespace

OtaClock load_ota_clock() {
    const Storage storage(NVS_READONLY);
    OtaClock clock{};
    size_t size = sizeof(clock);
    if (storage.result != ESP_OK || nvs_get_blob(storage.handle, "ota_clock1", &clock, &size) != ESP_OK ||
        size != sizeof(clock)) return {};
    return clock;
}

bool store_ota_clock(const OtaClock& clock) {
    const Storage storage(NVS_READWRITE);
    if (storage.result != ESP_OK || nvs_set_blob(storage.handle, "ota_clock1", &clock, sizeof(clock)) != ESP_OK ||
        nvs_commit(storage.handle) != ESP_OK) return false;
    const auto copy = load_ota_clock();
    return copy.local == clock.local && copy.transition == clock.transition &&
           copy.minutes == clock.minutes && copy.next_minutes == clock.next_minutes;
}

LoadedSave load() {
    using State = LoadedSave::State;
    const Storage storage(NVS_READONLY);
    if (storage.result == ESP_ERR_NVS_NOT_FOUND) return {State::absent, {}};
    if (storage.result != ESP_OK) return read_error(storage.result);

    size_t size = 0;
    const char* key = world_key;
    auto error = nvs_get_blob(storage.handle, key, nullptr, &size);
    if (error == ESP_ERR_NVS_NOT_FOUND) {
        key = previous_key;
        error = nvs_get_blob(storage.handle, key, nullptr, &size);
    }
    if (error == ESP_ERR_NVS_NOT_FOUND) {
        key = legacy_key;
        error = nvs_get_blob(storage.handle, key, nullptr, &size);
    }
    if (error == ESP_ERR_NVS_NOT_FOUND) return {State::absent, {}};
    if (error == ESP_ERR_NVS_TYPE_MISMATCH) return {State::unreadable, {}};
    if (error != ESP_OK) return read_error(error);
    if (size == 0) return {State::unreadable, {}};
    if (size > max_save_bytes) return read_error(ESP_ERR_NVS_INVALID_LENGTH);

    touig::Save bytes(size);
    error = nvs_get_blob(storage.handle, key, bytes.data(), &size);
    if (error != ESP_OK) return read_error(error);
    if (size != bytes.size()) return read_error(ESP_ERR_NVS_INVALID_LENGTH);
    const auto state = touig::World::readable(bytes) ? State::readable : State::unreadable;
    return {state, std::move(bytes)};
}

bool store(const touig::Save& save) {
    if (save.empty() || !touig::World::readable(save)) return false;
    const Storage storage(NVS_READWRITE);
    if (storage.result != ESP_OK) {
        Serial.printf("NVS ouverture: %s\n", esp_err_to_name(storage.result));
        return false;
    }
    if (write_blob(storage.handle, world_key, save) != ESP_OK) return false;
    size_t size = save.size();
    touig::Save check(size);
    return nvs_get_blob(storage.handle, world_key, check.data(), &size) == ESP_OK &&
           size == save.size() && check == save;
}

bool checkpoint(const touig::Save& save, bool verify_only) {
    constexpr char key[] = "ota_backup";
    if (save.empty() || !touig::World::readable(save)) return false;
    const Storage storage(verify_only ? NVS_READONLY : NVS_READWRITE);
    if (storage.result != ESP_OK) return false;
    if (!verify_only && write_blob(storage.handle, key, save) != ESP_OK) return false;
    size_t n = save.size();
    touig::Save copy(n);
    return nvs_get_blob(storage.handle,key,copy.data(),&n) == ESP_OK && n == save.size() && copy == save;
}

bool preserve(const touig::Save& save) {
    if (save.empty()) return false;
    const Storage storage(NVS_READWRITE);
    if (storage.result != ESP_OK) return false;

    for (unsigned index = 0; index < 128; ++index) {
        char key[16] = "corrupt";
        if (index) std::snprintf(key, sizeof(key), "corrupt%u", index);
        size_t size = 0;
        const auto error = nvs_get_blob(storage.handle, key, nullptr, &size);
        if (error == ESP_ERR_NVS_NOT_FOUND) {
            if (write_blob(storage.handle, key, save) != ESP_OK) return false;
            Serial.printf("Copie NVS conservee: %s\n", key);
            return true;
        }
        if (error == ESP_ERR_NVS_TYPE_MISMATCH) continue;
        if (error != ESP_OK) return false;

        // A reset between archiving and saving can leave an identical copy.
        if (size == save.size()) {
            touig::Save existing(size);
            if (nvs_get_blob(storage.handle, key, existing.data(), &size) != ESP_OK) return false;
            if (existing == save) return true;
        }
    }
    return false;
}

} // namespace board
