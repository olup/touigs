#include "cactus.hpp"
#include <TrigLUT.hpp>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

struct Allocation { void* pointer = nullptr; size_t bytes = 0; };
std::array<Allocation, 128> watched{};
bool track = false;
size_t live = 0;
size_t peak = 0;
size_t count = 0;

void* allocate(size_t size) {
    auto* pointer = std::malloc(std::max(size, size_t{1}));
    if (!pointer) throw std::bad_alloc();
    if (track) {
        auto slot = std::find_if(watched.begin(), watched.end(), [](const auto& a) { return !a.pointer; });
        if (slot == watched.end()) std::abort();
        *slot = {pointer, size};
        live += size;
        peak = std::max(peak, live);
        ++count;
    }
    return pointer;
}

void release(void* pointer) {
    if (pointer && track) {
        const auto slot = std::find_if(watched.begin(), watched.end(),
                                       [pointer](const auto& a) { return a.pointer == pointer; });
        if (slot != watched.end()) {
            live -= slot->bytes;
            *slot = {};
        }
    }
    std::free(pointer);
}

} // namespace

void* operator new(size_t size) { return allocate(size); }
void* operator new[](size_t size) { return allocate(size); }
void operator delete(void* pointer) noexcept { release(pointer); }
void operator delete[](void* pointer) noexcept { release(pointer); }
void operator delete(void* pointer, size_t) noexcept { release(pointer); }
void operator delete[](void* pointer, size_t) noexcept { release(pointer); }

int main() {
    using namespace touig;
    using namespace touig::detail;
    constexpr Seconds local = 20'000 * day + 22 * hour;
    Record r;
    r.clock.last_system_at = local;
    r.clock.needs_at = {3 * day, 4 * day, 30 * hour};
    r.clock.wearing_hat = true;
    r.wearing_scarf = r.wearing_glasses = true;
    r.visit_days = 4;
    r.growth = Growth::bouquet;
    r.lantern = 1;
    r.memory_count = 6;
    r.packed_balloon = true;
    const auto fixture = encode(r);

    size_t retained;
    track = true;
    {
        World world({0, local}, fixture);
        retained = live;
        const auto allocations = count;
        Senses input;
        uint32_t now = 0;
        auto sample = [&] {
            world.update({now += 20, local}, input);
            world.draw();
        };
        for (int round = 0; round < 6; ++round) {
            input.bag = true;
            sample();
            input.bag = false;
            for (int item = 0; item < static_cast<int>(Item::none); ++item) {
                for (int angle = 0; angle < 6; ++angle) sample();
                input.finger = Point{40, 55};
                sample();
                input.finger = Point{40, 38};
                sample();
                input.finger = Point{40, 24};
                sample();
                input.finger.reset();
                sample();
            }
            input.bag = true;
            sample();
            input.bag = false;
            for (int tilt = -100; tilt <= 100; tilt += 10) {
                input.tilt_x = tilt;
                input.finger = Point{40, 35};
                sample();
            }
            input.finger.reset();
        }
        if (count != allocations) {
            std::fprintf(stderr, "update/draw a alloué %zu fois\n", count - allocations);
            return 1;
        }
    }
    {
        World opening({0, local});
        const auto initial = count;
        for (unsigned ms = 0; ms < 7500; ms += 50) {
            Senses input;
            if (ms == 3500) input.finger = Point{40, 42};
            opening.update({ms, local + ms / 1000}, input);
            opening.draw();
        }
        if (count != initial) {
            std::fprintf(stderr, "La première rencontre a alloué %zu fois\n", count - initial);
            return 1;
        }
    }
    {
        mousse::cactus::Cactus cactus;
        const auto allocations = count;
        for (unsigned stage = 0; stage < mousse::cactus::growth_stages; ++stage) {
            View view;
            view.growth = static_cast<Growth>(stage);
            view.mood = Mood::growth;
            view.patch = true;
            if (view.growth == Growth::fruit) view.ripeness = 3;
            for (unsigned i = 0; i <= 12; ++i) {
                view.mood_age = i * 50;
                cactus.draw(view, i);
            }
            view.item = Item::cake;
            view.phase = 1;
            view.scene_age = 1000;
            cactus.draw(view, 18);
            view = {};
            view.growth = static_cast<Growth>(stage);
            view.hat = view.scarf = view.glasses = view.flower = view.lantern = view.marble = true;
            view.light = Light::night;
            for (auto kind : {Item::water, Item::berry, Item::cake, Item::marble, Item::bubbles,
                              Item::blanket, Item::lantern, Item::hat, Item::glasses, Item::beanie, Item::scarf, Item::balloon, Item::patch, Item::statues, Item::melody, Item::ladybug, Item::harvest, Item::none}) {
                view.bag_item = kind;
                cactus.draw(view, 11);
                auto play = view;
                play.bag_item = Item::none;
                play.item = kind;
                if (kind == Item::balloon) play.balloon_left = balloon_lifetime;
                play.beanie = kind == Item::beanie;
                play.hat = !play.beanie;
                play.piece = {41, 69};
                play.blanket = kind == Item::blanket;
                play.game = toy_game(kind);
                cactus.draw(play, 12);
                if (kind == Item::cake) {
                    play.phase = 1;
                    play.mood = Mood::eat;
                    cactus.draw(play, 13);
                }
            }
        }
        if (count != allocations) {
            std::fprintf(stderr, "draw a alloué %zu fois pendant la croissance, le repas ou les changements d’accessoires\n", count - allocations);
            return 1;
        }
    }
    constexpr size_t tables = sizeof(Renderer::sin_table) + sizeof(Renderer::tan_table)
#if FLOAT_CAMERA_ANGLES && JET_COMPACT_TRIG_TABLE
        + sizeof(Renderer::float_sin_quarter) + sizeof(Renderer::float_sin_half_turn)
#elif FLOAT_CAMERA_ANGLES
        + sizeof(Renderer::float_sin_table)
#endif
#if FLOAT_CAMERA_ANGLES && FLOAT_TAN_CACHE_SCALE > 1
        + sizeof(Renderer::float_tan_table)
#endif
        ;
    std::printf("Cactus RAM (Mac, hors pile) : %zu instance au tas, %zu Jet partagé au tas, "
                "%zu tables Jet, %zu total avec World, %zu pic de construction, "
                "0 allocation dans update/draw\n",
                retained - live, live, tables, retained + sizeof(touig::World) + tables,
                peak + sizeof(touig::World) + tables);
    track = false;
}
