#ifndef CACTUS_STUB
#include "companion.hpp"
#include "update.hpp"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <atomic>
#include <algorithm>

namespace board::companion {
namespace {
constexpr char service_id[] = "09e47a10-0d8c-4027-ac5a-6c8c0f12aa01";
constexpr char time_id[]    = "09e47a11-0d8c-4027-ac5a-6c8c0f12aa01";
constexpr char report_id[]  = "09e47a12-0d8c-4027-ac5a-6c8c0f12aa01";
constexpr char ota_id[]     = "09e47a13-0d8c-4027-ac5a-6c8c0f12aa01";
NimBLECharacteristic* status = nullptr;
NimBLECharacteristic* ota = nullptr;
QueueHandle_t requests = nullptr;
std::atomic<bool> connected{false}, disconnected{false};
std::atomic<uint32_t> activity{0};
unsigned code = 0, failures = 0;
std::atomic<bool> authorized{false};

class Callbacks : public NimBLEServerCallbacks, public NimBLECharacteristicCallbacks {
    void onConnect(NimBLEServer*, NimBLEConnInfo&) override {
        activity = millis();
        connected = true;
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
        disconnected = true;
    }
    void onRead(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
        if (c == ota) {
            auto r = update::report(info.getMTU());
            if (!authorized) r.fill(0);
            c->setValue(r.data(),r.size());
        }
        if (authorized) activity = millis();
    }
    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
        const auto value = c->getValue();
        if (c == ota) {
            if (authorized && !disconnected) {
                activity = millis();
                update::receive(value.data(),value.size());
            }
            return;
        }
        Request request{};
        if (value.size() == request.size()) memcpy(request.data(), value.data(), request.size());
        xQueueSend(requests, &request, 0);
    }
} callbacks;

void reset_report(uint8_t result) {
    Report report{1, result};
    status->setValue(report.data(), report.size());
}
} // namespace

bool active() { return status != nullptr; }

void close() {
    if (!active()) return;
    NimBLEDevice::deinit(true);
    update::reset();
    status = ota = nullptr;
    code = 0;
    Serial.println("BLE ferme");
}

void open() {
    if (active()) { close(); return; }
    if (!requests) requests = xQueueCreate(3, sizeof(Request));
    if (!requests || !NimBLEDevice::init("Touigs")) {
        Serial.println("BLE indisponible");
        return;
    }
    xQueueReset(requests);
    disconnected = false;
    connected = false;
    authorized = false;
    failures = 0;
    code = 1000 + esp_random() % 9000;
    auto server = NimBLEDevice::createServer();
    server->advertiseOnDisconnect(false);
    server->setCallbacks(&callbacks, false);
    auto service = server->createService(service_id);
    auto clock = service->createCharacteristic(time_id, NIMBLE_PROPERTY::WRITE, 15);
    clock->setCallbacks(&callbacks);
    status = service->createCharacteristic(report_id, NIMBLE_PROPERTY::READ, 20);
    status->setCallbacks(&callbacks);
    ota = service->createCharacteristic(ota_id, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE |
                                            NIMBLE_PROPERTY::WRITE_NR, 244);
    ota->setCallbacks(&callbacks);
    reset_report(0);
    service->start();
    auto ad = NimBLEDevice::getAdvertising();
    ad->addServiceUUID(service_id);
    ad->setName("Touigs");
    activity = millis();
    if (!ad->start(30000)) { close(); return; }
    Serial.println("BLE Touigs visible 30 s");
}

std::optional<Sync> poll() {
    if (!active()) return {};
    const auto last = activity.load();
    if (disconnected || millis() - last >= (connected ? 60000u : 30000u)) {
        close();
        return {};
    }
    Request r;
    if (!authorized && xQueueReceive(requests, &r, 0) == pdPASS) {
        const auto sync = decode(r, code);
        if (!sync) {
            if (++failures >= 3) close();
            else reset_report(2);
            return {};
        }
        authorized = true;
        activity = millis();
        return sync;
    }
    return {};
}

void publish(const Report& report) {
    if (active() && authorized) status->setValue(report.data(), report.size());
}

void overlay(mousse::Frame& frame) {
    if (!active()) return;
    if (std::all_of(frame.begin(),frame.end(),[](uint16_t p) { return p == 0; })) return;
    const int left = frame[5*80+5] == 0xe945 ? 10 : 3;
    for (int j=0; j<5; ++j) for (int i=0; i<5; ++i)
        if ((i!=0 && i!=4) || (j!=0 && j!=4)) frame[(3+j)*80+left+i] = 0x223f;
    if (authorized) return;
    constexpr int x = 16;
    for (int j=0; j<15; ++j) for (int i=0; i<54; ++i)
        frame[(j+2)*80+x+i] = 0x2230;
    constexpr uint8_t bt[] = {4,6,5,21,14,4,14,21,5,6,4};
    for (int j=0;j<11;++j) for (int i=0;i<5;++i)
        if (bt[j] & (16>>i)) frame[(4+j)*80+x+4+i] = 0x867f;
    constexpr uint16_t glyphs[] = {075557,026227,071747,071717,055711,074717,074757,071111,075757,075717};
    unsigned n = code;
    for (int k=0;k<4;++k,n/=10) for (int j=0;j<10;++j) for (int i=0;i<6;++i)
        if (glyphs[n%10] & (1 << (14-j/2*3-i/2))) frame[(4+j)*80+x+43-9*k+i] = 0xffff;
}
} // namespace board::companion
#endif
