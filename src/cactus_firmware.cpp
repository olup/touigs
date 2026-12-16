#include "board/board.hpp"
#include "board/battery.hpp"
#include "board/companion.hpp"
#include "board/update.hpp"
#include "board/save_retry.hpp"
#include "board/sleep_clock.hpp"
#include "board/ota_clock.hpp"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <soc/soc_memory_types.h>
#include <sys/time.h>

#include <algorithm>
#include <atomic>
#include <memory>
#include <type_traits>

namespace {

constexpr uint32_t input_period_ms = 20;
constexpr uint32_t audio_period_ms = 5;
constexpr uint32_t frame_period_ms = 80;
constexpr int peripheral_core = 0;
constexpr unsigned input_queue_size = 16;

constexpr uint32_t show_frame = 1U << 0;
constexpr uint32_t write_save = 1U << 1;
constexpr uint32_t stop_panel = 1U << 2;

enum class WriteResult { idle, pending, success, failure };

struct Sample {
    uint32_t at;
    board::Input input;
};
static_assert(std::is_trivially_copyable_v<Sample>);

RTC_DATA_ATTR board::SleepClock sleep_clock{};
bool clock_known = false;
board::companion::Zone zone{};
bool synchronize = false;
bool storage_ok = false;
std::unique_ptr<touig::World> world;
board::SaveRetry save_retry;
board::Battery battery;
bool redraw_pending = true;
bool stopping = false;
bool cut_power = false;
bool save_again = false;
uint32_t last_draw = 0;

QueueHandle_t input_queue;
TaskHandle_t panel_task;
std::atomic<bool> stop_inputs{false};
std::atomic<bool> inputs_stopped{false};
std::atomic<bool> panel_busy{false};
std::atomic<bool> panel_stopped{false};
std::atomic<WriteResult> write_result{WriteResult::idle};
touig::Save save_job;
DRAM_ATTR mousse::Frame panel_frame;

#ifdef CACTUS_DIAG
struct Timing {
    uint32_t count = 0;
    uint32_t sum = 0;
    uint32_t max = 0;

    void add(uint32_t duration) {
        ++count;
        sum += duration;
        max = std::max(max, duration);
    }

    uint32_t mean() const { return count ? sum / count : 0; }
};

portMUX_TYPE timing_lock = portMUX_INITIALIZER_UNLOCKED;
Timing spi_timing;
Timing draw_timing;
std::atomic<uint32_t> max_input_gap{0};
std::atomic<uint32_t> dropped_samples{0};
uint32_t max_update_lag = 0;
board::Input latest_input;
uint32_t report_at = 0;
unsigned bag_events = 0;
unsigned mute_events = 0;
unsigned rest_events = 0;
unsigned power_events = 0;
int peak_breath = 0;
int peak_motion = 0;
#endif

touig::Clock clock_at(uint32_t ms) {
    touig::Clock clock{ms, {}, TOUIG_BUILD_DAY};
    timeval time{};
    if (clock_known && gettimeofday(&time, nullptr) == 0) {
        clock.offset_change = board::advance_zone(zone, time.tv_sec);
        clock.local = int64_t(time.tv_sec) + zone.minutes * 60;
    }
    return clock;
}

void set_clock(int64_t seconds) {
    const timeval time{static_cast<time_t>(seconds), 0};
    clock_known = settimeofday(&time, nullptr) == 0;
    if (!clock_known) Serial.println("Reglage de l'heure impossible");
}

bool can_save(touig::Save& bytes) {
#ifdef CACTUS_STUB
    (void)bytes;
    Serial.println("Stub: sauvegarde desactivee");
    return false;
#else
    using State = board::LoadedSave::State;
    auto loaded = board::load();
    switch (loaded.state) {
        case State::absent:
            Serial.println("Sauvegarde absente");
            return true;
        case State::readable:
            bytes = std::move(loaded.bytes);
            Serial.println("Sauvegarde chargee");
            return true;
        case State::unreadable:
            Serial.println("Sauvegarde illisible");
            // Archive for recovery, but never overwrite an unknown future format.
            board::preserve(loaded.bytes);
            break;
        case State::error:
            break;
    }
    Serial.println("Sauvegarde desactivee pour cette session");
    return false;
#endif
}

void sample_inputs(void*) {
    TickType_t tick = xTaskGetTickCount();
    TickType_t next_sample = tick;
#ifdef CACTUS_DIAG
    uint32_t last_sample = millis();
#endif
    board::Input undelivered;
    while (!stop_inputs.load()) {
        const TickType_t now_tick = xTaskGetTickCount();
        if (static_cast<int32_t>(now_tick - next_sample) >= 0) {
            constexpr TickType_t interval = pdMS_TO_TICKS(input_period_ms);
            next_sample += interval;
            if (static_cast<int32_t>(now_tick - next_sample) >= 0) next_sample = now_tick + interval;
            const uint32_t now = millis();
            Sample sample{now, board::read_inputs(now)};
            sample.input.senses.bag |= undelivered.senses.bag;
            sample.input.senses.mute |= undelivered.senses.mute;
            sample.input.senses.rest |= undelivered.senses.rest;
            sample.input.cut_power |= undelivered.cut_power;
            sample.input.connect |= undelivered.connect;
            const bool delivered = xQueueSend(input_queue, &sample, 0) == pdPASS;
            undelivered = delivered ? board::Input{} : sample.input;
#ifdef CACTUS_DIAG
            max_input_gap = std::max(max_input_gap.load(), now - last_sample);
            if (!delivered) ++dropped_samples;
            last_sample = now;
#endif
        }
        board::audio_tick();
        vTaskDelayUntil(&tick, pdMS_TO_TICKS(audio_period_ms));
    }
    inputs_stopped = true;
    vTaskDelete(nullptr);
}

void panel_worker(void*) {
    for (;;) {
        uint32_t work = 0;
        xTaskNotifyWait(0, UINT32_MAX, &work, portMAX_DELAY);
        if (work & show_frame) {
#ifdef CACTUS_DIAG
            const uint32_t start = micros();
#endif
            board::display(panel_frame);
#ifdef CACTUS_DIAG
            const uint32_t duration = micros() - start;
            portENTER_CRITICAL(&timing_lock);
            spi_timing.add(duration);
            portEXIT_CRITICAL(&timing_lock);
#endif
            panel_busy = false;
        }
        if (work & write_save) {
            const bool saved = board::store(save_job);
            write_result = saved ? WriteResult::success : WriteResult::failure;
        }
        if (work & stop_panel) {
            board::display_off();
            panel_stopped = true;
            vTaskDelete(nullptr);
        }
    }
}

void request_save(uint32_t now) {
    if (write_result.load() != WriteResult::idle) save_again = true;
    save_retry.request(now);
}

void service_save(uint32_t now) {
    const auto result = write_result.load();
    if (result == WriteResult::pending) return;
    if (result != WriteResult::idle) {
        save_job.clear();
        write_result = WriteResult::idle;
        const bool saved = result == WriteResult::success;
        save_retry.complete(now, saved);
        if (!saved) {
            Serial.printf("Sauvegarde echouee (%u/%u)\n", save_retry.failures(),
                          board::SaveRetry::max_failures);
        }
        if (save_again) save_retry.request(now);
        save_again = false;
    }
    if (save_retry.due(now)) {
        save_job = world->save();
        write_result = WriteResult::pending;
        xTaskNotify(panel_task, write_save, eSetBits);
    }
}

void draw_frame(uint32_t now) {
    if (!redraw_pending || panel_busy.load() || now - last_draw < frame_period_ms) return;
    last_draw = now;
    redraw_pending = false;
#ifdef CACTUS_DIAG
    const uint32_t start = micros();
#endif
    const auto& frame = world->draw(battery.low);
    panel_frame = frame;
#ifndef CACTUS_STUB
    board::companion::overlay(panel_frame);
#endif
#ifdef CACTUS_DIAG
    draw_timing.add(micros() - start);
    static bool first_frame = true;
    if (first_frame) {
        first_frame = false;
#ifdef CACTUS_STUB
        constexpr char image_name[] = "Image de la mire";
#else
        constexpr char image_name[] = "Jet image et profondeur inline";
#endif
        Serial.printf("%s: %s. Copie ecran: %s (%u octets)\n", image_name,
                      esp_ptr_external_ram(frame.data()) ? "PSRAM" : "RAM interne",
                      esp_ptr_internal(panel_frame.data()) ? "RAM interne" : "PSRAM",
                      unsigned(sizeof(panel_frame)));
    }
#endif
    panel_busy = true;
    xTaskNotify(panel_task, show_frame, eSetBits);
}

void update_world(const Sample& sample) {
#ifdef CACTUS_DIAG
    max_update_lag = std::max(max_update_lag, static_cast<uint32_t>(millis() - sample.at));
    latest_input = sample.input;
    bag_events += sample.input.senses.bag;
    mute_events += sample.input.senses.mute;
    rest_events += sample.input.senses.rest;
    power_events += sample.input.cut_power;
    peak_breath = std::max(peak_breath, sample.input.senses.breath);
    peak_motion = std::max(peak_motion, sample.input.senses.motion);
#endif
    if (stopping) {
        if (sample.input.cut_power && !cut_power) board::silence();
        cut_power |= sample.input.cut_power;
        return;
    }

    auto senses = sample.input.senses;
#ifndef CACTUS_STUB
    if (sample.input.connect) {
        board::companion::open();
        redraw_pending = true;
    }
    senses.companion = board::companion::active();
    senses.synchronize = synchronize;
    synchronize = false;
#endif
    const auto response = world->update(clock_at(sample.at), senses);
    if (response.set_clock) { zone = {}; set_clock(*response.set_clock); }
    if (sample.input.senses.mute || sample.input.cut_power) board::silence();
    if (!sample.input.cut_power && response.sound != touig::Sound::none) board::play(response.sound);
    redraw_pending |= response.redraw;

    cut_power = sample.input.cut_power;
    stopping = response.sleep || cut_power;
    if (response.save || stopping) request_save(millis());
}

#ifdef CACTUS_DIAG
void report(uint32_t now, bool force = false) {
    const uint32_t elapsed = now - report_at;
    if (elapsed == 0 || (!force && elapsed < 5000)) return;
    report_at = now;

    portENTER_CRITICAL(&timing_lock);
    const auto spi = spi_timing;
    spi_timing = {};
    portEXIT_CRITICAL(&timing_lock);
    Serial.printf("fps=%.1f rendu_us=%u/%u SPI_us=%u/%u capteurs_ms_max=%u "
                  "update_retard_ms_max=%u lectures_perdues=%u\n",
                  spi.count * 1000.0 / elapsed, draw_timing.mean(), draw_timing.max,
                  spi.mean(), spi.max, max_input_gap.exchange(0), max_update_lag,
                  dropped_samples.exchange(0));
    draw_timing = {};
    max_update_lag = 0;

    const auto& senses = latest_input.senses;
    const auto finger = senses.finger.value_or(mousse::Point{-1, -1});
    const auto audio = board::audio_status();
    const auto battery_raw = analogRead(1);
    const auto battery_pin_mv = battery.millivolts / 3;
    Serial.printf("tilt=%d,%d motion=%d/%d bas=%d doigt=%d,%d PLUS=%u MINUS=%u PWR=%u/%u "
                  "souffle=%d/%d micro_rms=%u micro=%d HP=%d son=%d BAT_ADC=%u GPIO1_mV=%u BAT_mV=%u faible=%d\n",
                  senses.tilt_x, senses.tilt_y, senses.motion, peak_motion, senses.face_down,
                  finger.x, finger.y, bag_events, mute_events, rest_events, power_events,
                  audio.breath, peak_breath, audio.microphone_rms,
                  audio.microphone, audio.speaker, audio.playing,
                  battery_raw, battery_pin_mv, battery.millivolts, battery.low);
    Serial.printf("heure_connue=%d heap_interne=%u PSRAM=%u pile_jeu=%u pile_ecran=%u\n",
                  clock_known, heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  ESP.getFreePsram(), uxTaskGetStackHighWaterMark(nullptr),
                  uxTaskGetStackHighWaterMark(panel_task));
    bag_events = mute_events = rest_events = power_events = 0;
    peak_breath = peak_motion = 0;
}
#endif

void shut_down() {
#ifndef CACTUS_STUB
    board::companion::close();
#endif
    stop_inputs = true;
    xTaskNotify(panel_task, stop_panel, eSetBits);
    while (!inputs_stopped.load() || !panel_stopped.load()) delay(1);
    board::audio_off();
    board::inputs_off();
    // A long PWR press can still lead to deep sleep when USB powers the board.
    // Only the next boot can tell whether the RTC actually lost power.
    sleep_clock = {clock_known ? int64_t(time(nullptr)) : 0, zone};
    board::sleep(cut_power);
}

} // namespace

void setup() {
    board::keep_power_on();

    Serial.begin(115200);
    Serial.setTxTimeoutMs(2);
    const auto wake = esp_sleep_get_wakeup_cause();
    const int64_t rtc = time(nullptr);
    if (const auto resumed = sleep_clock.resume(esp_reset_reason() == ESP_RST_DEEPSLEEP, rtc)) {
        zone = sleep_clock.zone;
        if (*resumed == rtc) clock_known = true;
        else set_clock(*resumed);
    }
    board::inputs_begin();
    board::display_begin();
    board::audio_begin();

    touig::Save bytes;
    storage_ok = can_save(bytes);
    save_retry = board::SaveRetry(storage_ok);
#ifndef CACTUS_STUB
    const bool trial = board::update::pending_boot();
    if (trial) {
        if (!storage_ok || !board::checkpoint(bytes,true)) board::update::confirm_boot(false);
        const auto local = touig::World::saved_local(bytes);
        const int64_t current = time(nullptr);
        if (const auto resumed = board::after_update(esp_reset_reason() == ESP_RST_SW,
                                                     local.value_or(0), current, board::load_ota_clock())) {
            zone = resumed->zone;
            if (resumed->utc == current) clock_known = true;
            else set_clock(resumed->utc);
        }
    }
#ifdef TOUIG_BOOTSTRAP
    Serial.println("Touigs-154S3-USB");
#else
#define TOUIG_STR_(x) #x
#define TOUIG_STR(x) TOUIG_STR_(x)
    Serial.println("Touigs-154S3-" TOUIG_STR(TOUIG_RELEASE));
#endif
#endif
    Serial.printf("Reveil=%d EXT1=0x%llx heure_connue=%d\n", int(wake),
                  esp_sleep_get_ext1_wakeup_status(), clock_known);
    const auto internal_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const auto psram_before = ESP.getFreePsram();
    if (psramFound()) {
        // The Jet image and depth buffer are inline in the same object. Prefer
        // internal RAM for this construction, then restore the core's policy.
        heap_caps_malloc_extmem_enable(48 * 1024);
    }
    world = std::make_unique<touig::World>(clock_at(millis()), bytes);
    if (psramFound()) heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
    Serial.printf("World: RAM interne %ld octets, PSRAM %ld octets\n",
                  long(internal_before) - long(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                  long(psram_before) - long(ESP.getFreePsram()));

    input_queue = xQueueCreate(input_queue_size, sizeof(Sample));
    if (!input_queue) {
        Serial.println("Memoire insuffisante pour la file des capteurs");
        abort();
    }
    const auto panel_ok = xTaskCreatePinnedToCore(panel_worker, "ecran-nvs", 6144, nullptr,
                                                 1, &panel_task, peripheral_core);
    const auto inputs_ok = xTaskCreatePinnedToCore(sample_inputs, "capteurs", 4096, nullptr,
                                                  4, nullptr, peripheral_core);
    if (panel_ok != pdPASS || inputs_ok != pdPASS) {
        Serial.println("Memoire insuffisante pour demarrer les taches de la carte");
        abort();
    }
#ifndef CACTUS_STUB
    if (trial) {
        // Do not write a single byte of game data until the new build has read
        // the checkpoint, rebuilt a valid save and delivered its first frame.
        board::display(world->draw());
        board::update::confirm_boot(touig::World::readable(world->save()));
    }
#endif
    last_draw = millis() - frame_period_ms;
#ifdef CACTUS_DIAG
    report_at = millis();
#endif
}

void loop() {
    Sample sample;
    if (xQueueReceive(input_queue, &sample, pdMS_TO_TICKS(1)) == pdPASS) {
        update_world(sample);
        while (xQueueReceive(input_queue, &sample, 0) == pdPASS) update_world(sample);
    }
    const uint32_t now = millis();
    service_save(now);
    if (!stopping) {
        static uint32_t last_battery = 0;
        if (now - last_battery >= 1000) {
            last_battery = now;
            battery.sample(analogReadMilliVolts(1));
        }
#ifndef CACTUS_STUB
        namespace ble = board::companion;
        if (ble::active()) {
            if (const auto sync = ble::poll()) {
                set_clock(sync->utc);
                if (clock_known) {
                    zone = sync->zone;
                    synchronize = true;
                    Serial.println("BLE horloge synchronisee");
                } else ble::close();
                redraw_pending = true;
            }
            if (!ble::active()) redraw_pending = true;
            if (ble::active() && !synchronize && board::update::ready() && write_result.load() == WriteResult::idle &&
                !save_retry.pending() && !panel_busy.load()) {
                const auto snapshot = world->save();
                const auto local = touig::World::saved_local(snapshot);
                const bool saved = storage_ok && clock_known && local && board::checkpoint(snapshot,false) &&
                    board::store(snapshot) && board::store_ota_clock(board::OtaClock::capture(*local, zone));
                board::update::install(battery.millivolts,saved);
            }
            static uint32_t last_report = 0;
            if (ble::active() && clock_known && !synchronize && now - last_report >= 200) {
                last_report = now;
                ble::publish(ble::encode(world->dashboard(), battery.millivolts, battery.low,
                                         time(nullptr), zone.minutes));
            }
        }
#endif
        // Numeric diagnostics only, no audio samples leave the device.
        if (Serial) {
            static uint32_t last_health = 0;
            static unsigned peak_rms = 0;
            static int peak_wind = 0;
            const auto sound = board::audio_status();
            peak_rms = std::max(peak_rms, sound.microphone_rms);
            peak_wind = std::max(peak_wind, sound.breath);
            if (now - last_health >= 5000) {
                Serial.printf("jeu=0x%x reveil=%d heure_connue=%d utc=%ld micro_pic=%u souffle_pic=%d\n",
                              unsigned(board::update::version), int(esp_sleep_get_wakeup_cause()), clock_known, long(time(nullptr)), peak_rms, peak_wind);
                last_health = now;
                peak_rms = 0;
                peak_wind = 0;
            }
        }
        draw_frame(now);
    } else if (!save_retry.pending() && write_result.load() == WriteResult::idle &&
               !board::audio_status().playing) {
#ifdef CACTUS_DIAG
        report(now, true);
#endif
        shut_down();
    }
#ifdef CACTUS_DIAG
    report(now);
#endif
}
