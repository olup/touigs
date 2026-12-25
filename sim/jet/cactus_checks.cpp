#include "cactus_checks.hpp"
#include "cactus.hpp"
#include "board/motion.hpp"
#include "touig_sound.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>

namespace {

using namespace touig;
using namespace touig::detail;
using mousse::cactus::Cactus;
using mousse::cactus::Consumable;
using mousse::cactus::season_of_month;
using mousse::cactus::seasonal_weather;

constexpr Seconds date = 20'000 * day;
constexpr Seconds afternoon = date + 18 * hour;
constexpr const char* names[] = {"libre", "soif", "faim", "bille", "statues", "mélodie", "bulles",
                                  "hoquet", "plume", "visite", "histoire", "bronze", "pluie", "feuille", "fredonne", "câlin", "dodo", "rosée", "goûter", "coccinelle", "panier"};
constexpr const char* items[] = {"gobelet", "baie", "gâteau", "bulles", "bille", "couverture", "chapeau", "lanterne", "lunettes", "bonnet", "écharpe", "ballon", "pansement", "statues", "mélodie", "pots", "panier"};
static_assert(std::size(items) == static_cast<unsigned>(Item::none));


void expect(bool passed, const char* message) {
    if (!passed) throw std::runtime_error(message);
}

Save bytes(std::string_view text) { return {text.begin(), text.end()}; }

struct Driver {
    std::optional<Seconds> local;
    uint32_t ms;
    std::unique_ptr<Session> play;
    Response result{};

    explicit Driver(std::optional<Seconds> time = afternoon, const Save& saved = {}, uint32_t start = 0)
        : local(time), ms(start), play(std::make_unique<Session>(Clock{ms, local}, saved)) {}

    static Save anchored(Record record, Seconds time) {
        record.clock.last_system_at = time;
        record.last_visit = record.last_moment = record.clock.observed_at;
        return encode(record);
    }

    explicit Driver(Record record, Seconds time = afternoon) : Driver(time, anchored(record, time)) {}

    void step(Senses s = {}, unsigned dt = 20) {
        ms += dt;
        result = play->update({ms, local}, s);
        if (result.set_clock) local = result.set_clock;
    }

    void hold(unsigned duration, Senses s = {}) {
        for (unsigned elapsed = 0; elapsed < duration; elapsed += 20) step(s);
    }

    void tap(Point p, Senses touch = {}) {
        touch.finger = p;
        step(touch);
        touch.finger.reset();
        step(touch);
    }

    void meet() {
        if (view().arrival != Arrival::star) return;
        hold(3300);
        tap({40, 42});
        expect(view().arrival == Arrival::hello && !state().first_cuddle, "Touch did not introduce Mousse");
    }

    void stroke(Point start = {40, 35}) {
        for (int i = 0; i <= 12; ++i) {
            Senses touch;
            touch.finger = Point{start.x, start.y + i / 2};
            step(touch);
        }
        step();
    }

    void bag() { Senses s; s.bag = true; step(s); }
    void rest() { Senses s; s.rest = true; step(s); hold(660); }
    void reload() { play = std::make_unique<Session>(Clock{ms, local}, play->save()); }

    void swipe(int dy = -28) {
        Senses s;
        s.finger = Point{40, 40};
        step(s);
        s.finger->y += dy;
        step(s);
        step();
        hold(240);
    }

    void offer(Item item) {
        if (view().bag_item == Item::none) bag();
        for (unsigned i = 0; view().bag_item != item && i < std::size(items); ++i) swipe();
        expect(view().bag_item == item, "Bag item is missing");
        tap({40, 40});
    }

    const Record& state() const { return play->state(); }
    View view() const { return play->view(); }
};

Record fixture(Moment moment = Moment::free) {
    Driver original;
    original.meet();
    // meet() releases the finger 20 ms after the greeting starts.
    original.hold(3'180);
    auto r = original.state();
    r.activity = {};
    r.moment = r.previous = moment;
    if (is_invitation(moment)) r.growth = games[static_cast<unsigned>(offered(moment))].stage;
    r.moment_started = r.greeting;
    r.trace = r.keepsake = Gesture::none;
    r.mood = Mood::neutral;
    return r;
}

void check_gestures() {
    struct Trace {
        Gestures recognizer;
        Tick t = 0;
        unsigned strokes = 0, tickles = 0, shakes = 0, dizzy = 0, blows = 0, hides = 0;
        unsigned rocks = 0;
        Signals last{};
        void hold(unsigned ms, Senses s = {}, bool body = true) {
            for (unsigned elapsed = 0; elapsed < ms; elapsed += 20) {
                last = recognizer.sample(t += 20, 20, s, Gestures::Context::idle, body);
                strokes += last.stroke;
                tickles += last.tickle;
                shakes += last.shake;
                dizzy += last.dizzy;
                blows += last.blow;
                hides += last.long_hide;
                if (last.rock) rocks = last.rocks;
            }
        }
    };
    Trace table;
    Senses offset;
    offset.tilt_x = 38;
    offset.tilt_y = -31;
    table.hold(1'200, offset);
    expect(!table.last.activity && table.last.x == 0 && table.last.y == 0, "Rest angle read as tilt");
    offset.tilt_x = 70;
    table.hold(20, offset);
    expect(table.last.activity && table.last.x >= 28 && table.shakes == 0, "Tilt not relative to neutral");
    table.hold(1'460, offset);
    expect(table.last.x >= 28, "Brief held tilt moved the neutral pose");
    table.hold(20, offset);
    expect(!table.last.moving && !table.last.activity && table.last.x == 0,
           "Stable idle pose did not become neutral after 1.5 seconds");
    table.recognizer.begin_activity();
    offset.tilt_x = 48;
    const auto frozen = table.recognizer.sample(table.t += 20, 20, offset, Gestures::Context::activity, true);
    for (unsigned i = 1; i <= 1'000; ++i) {
        const auto still = table.recognizer.sample(table.t += 20, 20, offset, Gestures::Context::activity, true);
        expect(still.x == frozen.x && still.y == frozen.y, "Neutral drifted during a game");
    }
    Gestures entry;
    Senses recent;
    Signals calibrated;
    entry.begin_activity();
    for (Tick t = 20; t <= 300; t += 20) {
        recent.tilt_x = t % 40 ? 68 : 64;
        calibrated = entry.sample(t, 20, recent, Gestures::Context::activity, false);
        expect(!calibrated.moving && !calibrated.activity && calibrated.tilt_ready == (t == 300),
               "Entry tilt calibration counted as a gesture or skipped the quiet window");
    }
    recent.tilt_x = 66;
    calibrated = entry.sample(320, 20, recent, Gestures::Context::activity, false);
    expect(calibrated.x == 0, "Entry calibration did not average the quiet pose");

    Trace touch;
    Senses finger;
    finger.finger = Point{40, 35};
    touch.hold(60, finger);
    finger.finger = Point{52, 35};
    touch.hold(260, finger);
    touch.hold(20);
    expect(!touch.strokes && !touch.tickles, "Horizontal swipe misread as caress or tap");
    finger.finger = Point{40, 35};
    for (int i = 0; i < 4; ++i) {
        touch.hold(40, finger);
        touch.hold(100);
    }
    expect(touch.tickles == 1 && touch.strokes == 0, "Four taps did not tickle exclusively");
    for (int i = 0; i < 4; ++i) {
        touch.hold(40, finger, false);
        touch.hold(100);
    }
    for (int i = 0; i < 4; ++i) {
        touch.hold(40, finger);
        touch.hold(540);
    }
    expect(touch.tickles == 1 && touch.strokes == 0, "Off-body or spaced taps became a tickle");
    touch.hold(200, finger);
    finger.finger = Point{40, 39};
    touch.hold(20, finger);
    expect(touch.strokes == 0, "Caress fired short of five pixels");
    finger.finger = Point{40, 40};
    touch.hold(20, finger);
    expect(touch.strokes == 1 && touch.last.stroke, "Five-pixel caress did not respond at threshold");
    touch.hold(20);
    touch.hold(80, finger);
    finger.finger = Point{40, 34};
    touch.hold(80, finger);
    touch.hold(260, finger);
    touch.hold(20);
    expect(touch.strokes == 1 && touch.tickles == 1, "A fast drag followed by a hold became a caress or a tickle");

    // A real swipe can cross the sprout in just a few 20 ms samples.
    Trace across;
    for (int y : {9, 17, 26, 34, 41, 52, 62}) {
        finger.finger = Point{40 + y / 12, y};
        across.hold(20, finger, y >= 26 && y <= 41);
    }
    expect(across.strokes == 1, "Quick pass through the face missed or counted twice");
    across.hold(20);
    expect(!across.last.tap, "A caress became a tap on release");

    Trace rub;
    for (int y = 24; y <= 46; ++y) {
        finger.finger = Point{40, y};
        rub.hold(40, finger);
    }
    expect(rub.strokes == 1, "One slow pass counted twice");
    for (int y = 46; y >= 24; --y) {
        finger.finger = Point{40, y};
        rub.hold(20, finger);
    }
    expect(rub.strokes == 2, "Return pass without lifting the finger missed");

    Trace move;
    Senses motion;
    move.hold(1'000);
    motion.motion = 61;
    move.hold(300, motion);
    expect(move.shakes == 0, "Shake early");
    move.hold(20, motion);
    expect(move.shakes == 1 && move.last.shake, "Shake missed 300 ms threshold");
    move.hold(2'200, motion);
    expect(move.dizzy == 1 && move.rocks == 0, "Continuous shaking missed dizziness");
    move.hold(20);
    motion.motion = 60;
    move.hold(400, motion);
    expect(move.shakes == 1, "Shake fired at motion 60");

    Trace rocking;
    rocking.hold(1'000);
    for (int i = 0; i <= 10; ++i) {
        motion.motion = 0;
        motion.tilt_x = i % 2 ? -40 : 40;
        rocking.hold(580, motion);
        if (i == 4) expect(rocking.rocks == 4, "Four half-swings missing");
    }
    expect(rocking.rocks == 10 && !rocking.shakes, "Rocking and shaking overlapped");
    for (int i = 0; i < 12; ++i) {
        motion.tilt_x = i % 2 ? -80 : 80;
        rocking.hold(100, motion);
    }
    expect(rocking.rocks == 10 && rocking.last.rocks == 0, "Fast or steep tilts counted as rocking");

    Trace breath;
    Senses air;
    air.breath = 56;
    breath.hold(100, air);
    breath.hold(20);
    breath.hold(200, air);
    expect(breath.blows == 0, "Short noise counted as breath");
    breath.hold(20, air);
    expect(breath.blows == 1 && breath.last.blow, "Breath missed 200 ms threshold");
    breath.hold(600, air);
    expect(breath.blows == 1, "One breath triggered multiple times");
    air.breath = 55;
    breath.hold(500, air);
    expect(breath.blows == 1, "Breath fired at level 55");

    Trace peek;
    Senses down;
    down.face_down = true;
    peek.hold(780, down);
    peek.hold(20);
    peek.hold(30'020, down);
    peek.hold(20);
    expect(peek.hides == 1, "Long hide did not trigger sleep once");

    Driver asleep(fixture(), date + 20 * hour);
    asleep.rest();
    expect(asleep.view().asleep && asleep.view().off && asleep.result.sleep, "PWR failed to tuck and save");
    expect(!asleep.play->update({asleep.ms + 20, asleep.local}, {}).redraw, "World kept running after sleep");
    asleep.reload();
    asleep.bag();
    expect(asleep.view().bag_item == Item::blanket, "Sleeping bag contains more than the blanket");
    asleep.swipe();
    expect(asleep.view().bag_item == Item::blanket, "Sleeping bag can scroll to other items");
    asleep.bag();
    asleep.hold(340, [] { Senses s; s.motion = 81; return s; }());
    expect(asleep.view().asleep && asleep.view().mood == Mood::grumble, "Shake did not cause a sleeping grumble");
    asleep.hold(220, air = [] { Senses s; s.breath = 80; return s; }());
    expect(asleep.view().asleep && asleep.view().mood == Mood::blow, "Sleeping blow did not move the blanket");
    for (int i = 0; i < 4; ++i) asleep.tap({40, 38});
    expect(asleep.view().asleep && asleep.view().mood == Mood::scratch, "Sleeping tickle woke the cactus");
    asleep.hold(1'000, down);
    asleep.step();
    expect(asleep.view().asleep && asleep.view().mood == Mood::scratch, "Sleeping peek changed the scene");
    asleep.stroke();
    expect(asleep.view().asleep, "One caress woke the cactus");
    asleep.stroke();
    expect(!asleep.view().asleep && asleep.view().mood == Mood::wake, "Two caresses failed to wake the cactus");

    for (auto stage : {Growth::sprout, Growth::branch, Growth::blossom, Growth::bouquet, Growth::fruit}) {
        auto r = fixture();
        r.growth = stage;
        Driver pet(r, date + 20 * hour);
        pet.rest();
        pet.reload();
        auto swipe = [&](int x) {
            for (int y : {6, 14, 23, 31, 39, 48, 57, 67}) {
                Senses s;
                s.finger = Point{x, y};
                pet.step(s);
            }
            pet.step();
        };
        swipe(3);
        expect(pet.view().asleep && !pet.view().rising_hearts[0], "Swipe in the sky counted");
        swipe(39);
        expect(pet.view().asleep && pet.view().rising_hearts[0] && !pet.state().visit_days,
               "First sleeping stroke should give one heart without care credit");
        pet.hold(3600);
        swipe(42);
        expect(pet.view().asleep, "Expired stroke still woke the pet");
        swipe(42);
        expect(!pet.view().asleep && pet.view().mood == Mood::wake, "Two short passes failed to wake the pet");
        pet.hold(3100);
        swipe(40);
        expect(pet.view().rising_hearts[0] && pet.state().visit_days == 1,
               "An awake caress missed the heart or the care day");
    }

    Driver daytime(fixture());
    daytime.hold(60'000);
    expect(!daytime.view().off && daytime.view().mood == Mood::yawn, "No yawn at one minute of idle time");
    daytime.step({}, 1'800);
    expect(daytime.result.sleep && daytime.result.save, "Idle yawn did not request save and sleep");
}

void launch(Driver& d, Game g) {
    d.tap(thought_center);
    expect(d.view().game == g && d.state().energy == 2, "Invitation did not start game and spend one energy");
}

void marble_step(Driver& d) {
    const auto& a = d.state().activity;
    Senses s;
    if (a.phase == 1) {
        s.tilt_x = a.step % 2 ? 48 : -48;
        const int y = a.y / marble_scale - marble_goal.y;
        s.tilt_y = y < -2 ? 30 : y > 2 ? -30 : 0;
    }
    d.step(s);
}

void check_marble_pace() {
    Driver player(fixture(Moment::marble));
    player.hold(1'000);
    launch(player, Game::marble);
    const auto start = player.ms;
    auto turn_at = start;
    for (unsigned exchange = 0; player.ms - start < 18'000 && player.view().game == Game::marble;) {
        const auto& a = player.state().activity;
        if (a.phase == 0 || a.step != exchange) {
            exchange = a.step;
            turn_at = player.ms + 200;
        }
        if (player.ms < turn_at) player.step();
        else marble_step(player);
    }
    expect(player.view().game == Game::none && player.view().mood == Mood::cheer,
           "Marble did not finish in 18 seconds with steering");
    const auto duration = player.ms - start;
    expect(duration >= 12'000, "Marble finished in under 12 seconds");
    std::printf("Bille, trois échanges en %u ms.\n", duration);

    // A toddler only rocks the box from side to side, and still has to win.
    Driver toddler(fixture(Moment::marble));
    toddler.hold(1'000);
    launch(toddler, Game::marble);
    toddler.hold(500); // The game first takes the resting pose as level.
    const auto began = toddler.ms;
    while (toddler.ms - began < 59'000 && toddler.view().game == Game::marble) {
        Senses rock; rock.tilt_x = (toddler.ms - began) / 700 % 2 ? -45 : 45;
        toddler.step(rock);
    }
    expect(toddler.view().game == Game::none && toddler.view().mood == Mood::cheer,
           "Marble never ends for a child who only rocks the box");

    Driver absent(fixture(Moment::marble));
    absent.hold(1'000);
    launch(absent, Game::marble);
    absent.hold(50'000);
    expect(absent.view().game == Game::marble, "Marble was won without playing");
}

void check_activity_neutral() {
    Driver watering(fixture(Moment::thirst));
    watering.hold(600);
    Senses pose; pose.tilt_y = 70;
    watering.hold(3'000, pose);
    pose.bag = true;
    watering.step(pose);
    pose.bag = false;
    pose.finger = Point{40, 40};
    watering.step(pose);
    pose.finger.reset();
    watering.step(pose);
    watering.hold(720, pose);
    expect(watering.view().item == Item::water && !watering.view().wet && watering.view().phase == 0,
           "Holding the box still poured water");

    Driver changed(fixture());
    changed.hold(320);
    pose.tilt_y = 0;
    pose.tilt_x = -45;
    pose.bag = true;
    changed.step(pose);
    pose.bag = false;
    changed.tap({40, 40}, pose);
    changed.hold(200, pose);
    expect(changed.view().tilt_x == 0 && !changed.view().wet && changed.view().phase == 0,
           "Water interpreted the pose during entry calibration");
    changed.hold(100, pose);
    pose.tilt_x = -17;
    changed.hold(1'800, pose);
    expect(changed.view().wet && changed.view().tilt_x >= 24,
           "An intentional pour lost its tilt while the object was active");

    Driver game(fixture(Moment::statues));
    game.hold(320);
    pose.tilt_x = 45;
    game.tap(thought_center, pose);
    game.hold(220, pose);
    expect(game.view().game == Game::statues && game.view().tilt_x == 0 && !game.state().activity.charge,
           "Game counted a new holding pose as movement");
    game.hold(100, pose);
    pose.tilt_x = 10;
    game.hold(1'600, pose);
    expect(game.view().tilt_x <= -30, "Game accepted another neutral pose mid-play");

    Driver sun(std::nullopt);
    pose.tilt_x = 65;
    sun.hold(1'900, pose);
    expect(sun.view().tilt_x == 0 && !sun.view().sun_progress,
           "Sun picker counted the initial holding pose as a choice");
    pose.tilt_x = 35;
    sun.hold(2'040, pose);
    expect(sun.local && *sun.local == 13 * hour, "Sun picker re-centered during the chosen tilt");
}

void check_blanket_rocking() {
    // Feed the same accelerometer filter as the handheld, including its motion envelope.
    const auto sway = [](float offset, float amplitude, int period_ms, bool moving_at_selection) {
        Driver d(fixture());
        d.bag();
        for (unsigned i = 0; d.view().bag_item != Item::blanket && i < std::size(items); ++i) d.swipe();
        expect(d.view().bag_item == Item::blanket, "Blanket missing");
        board::Motion filter;
        const auto sample = [&](int ms) {
            const float x = offset + amplitude * std::sin(6.2831853f * ms / period_ms);
            const auto reading = filter.update({x, 0, -std::sqrt(1 - x*x)}, 20);
            Senses s;
            s.tilt_x = reading.tilt_x;
            s.motion = reading.motion;
            s.face_down = reading.face_down;
            return s;
        };
        for (int ms = -600; ms < 0; ms += 20) d.step(sample(moving_at_selection ? ms : 0));
        d.tap({40, 40}, sample(0));
        for (int ms = 20; ms <= 3 * period_ms && !d.view().asleep; ms += 20) d.step(sample(ms));
        return d.view().asleep;
    };
    expect(sway(0, .35f, 1000, true), "Rocking immediately while selecting the blanket was ignored");
    expect(sway(0, .14f, 1000, false), "Gentle rocking was ignored");
    expect(sway(0, .68f, 1000, false), "Wide rocking was interrupted near the extremes");
    expect(sway(.38f, .24f, 1000, true), "Rocking with an off-center grip was ignored");
    expect(sway(0, .35f, 660, false), "Brisk rocking was ignored");
    expect(sway(0, .35f, 2800, false), "Slow rocking was ignored");
    expect(!sway(0, .05f, 1000, false), "Small hand tremors counted as rocking");
    expect(!sway(0, .40f, 260, false), "Rapid shaking counted as rocking");

    Driver d(fixture());
    d.offer(Item::blanket);
    const auto lean = [&](int x, unsigned ms = 500) {
        Senses s;
        s.tilt_x = x;
        d.hold(ms, s);
    };
    lean(30); lean(-30); lean(30); lean(-30, 3000);
    lean(30); lean(-30);
    expect(!d.view().asleep, "Rocking progress survived a long pause");
    d.bag();
    d.offer(Item::blanket);
    lean(30); lean(-30); lean(30); lean(-30);
    expect(!d.view().asleep, "Taking off the blanket kept rocking progress");
    lean(30);
    expect(d.view().asleep, "Rocking did not resume after putting the blanket back on");
}

void check_activity_rocking() {
    const auto rock = [](Driver& player) {
        for (int i = 0; i <= 10; ++i) {
            Senses lean; lean.tilt_x = i % 2 ? -42 : 42; lean.motion = 24;
            for (int elapsed = 0; elapsed < 580; elapsed += 20) {
                player.step(lean);
                expect(player.view().mood != Mood::yawn && player.result.sound != Sound::yawn &&
                       !player.view().asleep && player.state().trace != Gesture::rock,
                       "Movement during play was recognized as rocking");
            }
        }
    };
    Driver statues(fixture(Moment::statues));
    statues.hold(1'000);
    launch(statues, Game::statues);
    rock(statues);
    Driver marble(fixture(Moment::marble));
    marble.hold(1'000);
    launch(marble, Game::marble);
    rock(marble);
    Driver cake(fixture());
    cake.hold(1'000);
    cake.offer(Item::cake);
    rock(cake);
}

void check_games() {
    for (const auto game : {Game::marble, Game::statues, Game::bubbles}) {
        const auto moment = games[static_cast<unsigned>(game)].invitation;
        Driver d(fixture(moment));
        d.hold(1'000);
        launch(d, game);
        Senses interaction;
        if (game == Game::marble) {
            // Let the first marble roll away, then play the automatic return.
            bool returned = false;
            for (int i = 0; i < 300 && !returned; ++i) {
                const int x = d.view().piece.x;
                d.step();
                returned = x > 65 && d.view().piece.x == marble_goal.x;
            }
            expect(returned && d.state().activity.step == 0,
                   "Lost marble did not come back");
            for (int i = 0; i < 300 && d.state().activity.step < 1; ++i) marble_step(d);
            expect(d.state().activity.step == 1, "Marble did not return to the catch zone");
            const auto pose = d.view().piece;
            d.reload();
            expect(d.view().piece.x == pose.x && d.view().piece.y == pose.y && d.state().activity.step == 1,
                   "Marble position or score lost after save");
            d.hold(1'000);
            for (int i = 0; i < 900 && d.view().game == game; ++i) marble_step(d);
            expect(d.view().game == Game::none && d.view().marble && d.view().mood == Mood::cheer &&
                   d.view().trick == Trick::catch_marble,
                   "Three exchanges did not finish marble");
        } else if (game == Game::statues) {
            interaction.motion = 26;
            d.hold(460, interaction);
            expect(d.state().activity.step == 1, "Snail did not move with eyes closed");
            while (d.state().activity.phase == 0) d.step();
            d.hold(380, interaction);
            expect(d.state().activity.step == 1 && d.state().activity.phase == 1, "Statues lacked 400 ms grace");
            d.hold(80, interaction);
            expect(d.state().activity.step == 1 && d.state().activity.phase == 2 && d.view().mood == Mood::laugh,
                   "Snail must hide without losing a step");
            d.reload();
            expect(d.state().activity.phase == 2, "Snail shell phase lost after save");
            for (int i = 0; i < 2'000 && d.view().game == game; ++i) {
                d.step(d.state().activity.phase == 0 ? interaction : Senses{});
            }
            expect(d.view().game == Game::none && d.view().mood == Mood::cheer, "First race did not finish");
        } else {
            interaction.breath = 80;
            d.hold(240, interaction);
            expect(d.state().activity.step == 1, "Blowing did not spawn bubbles");
            expect(World::readable(d.play->save()), "A v9 save during bubble creation failed validation");
            d.hold(380);
            d.tap(d.view().bubbles[0]);
            expect(d.state().activity.bubbles[0].popped, "A small bubble resisted the finger");
            d.reload();
            expect(d.view().bubble_mask == 14, "Bubble positions or popped state were lost");
            d.tap(d.view().bubbles[3]);
            expect(d.view().game == Game::none && d.view().mood == Mood::cheer, "The star bubble did not finish bubbles");
            expect(d.view().bubble_mask == 6, "Small bubbles vanished with the star");
            d.tap(d.view().bubbles[1]);
            expect(d.view().bubble_mask == 4, "Remaining bubbles were not playable");
            d.hold(3'300);
            expect(!d.view().bubble_mask, "Small bubbles never floated away");
            Driver no_mic(fixture(moment));
            launch(no_mic, game);
            no_mic.tap({61, 58});
            no_mic.hold(380);
            no_mic.tap(no_mic.view().bubbles[3]);
            expect(no_mic.view().game == Game::none, "Bubble game required a microphone");
        }

        expect(d.state().packed_balloon, "Completed game did not earn a balloon");
        expect(d.view().replay == game && d.state().visit_days == 1, "Game did not earn its replay or visit");
        if (game == Game::statues) {
            d.tap(replay_center);
            d.reload();
            expect(d.view().rematch, "Replay lost its longer course");
            for (int i = 0; i < 2'000 && d.state().activity.step < 4 && d.view().game == game; ++i)
                d.step(d.state().activity.phase == 0 ? interaction : Senses{});
            expect(d.view().game == game && d.state().activity.step == 4, "Rematch finished before step five");
        }
        Driver abandon(fixture(moment));
        launch(abandon, game);
        if (game == Game::marble) abandon.hold(480);
        if (game == Game::statues) {
            Senses move; move.motion = 27; abandon.hold(540, move);
        }
        if (game == Game::bubbles) abandon.tap({64, 59});
        abandon.bag();
        expect(!abandon.state().packed_balloon, "Quitting a game earned a balloon");
        expect(abandon.view().game == Game::none && abandon.view().bag_item == (game == Game::bubbles ? Item::none : Item::water) &&
               abandon.state().energy == 2, "Bag did not abandon the game cleanly");
        abandon.reload();
        expect(abandon.view().game == Game::none && abandon.state().energy == 2, "Abandoned game returned after save");
    }
    Driver free(fixture(Moment::statues));
    free.hold(200);
    expect(free.view().thought_opacity == 32, "Invitation did not fade in");
    free.hold(6'200);
    expect(free.view().thought_opacity > 0 && free.view().thought_opacity < 32, "Missing fade-out");
    free.hold(420);
    expect(free.view().moment == Moment::free, "Invitation remained after seven visible seconds");
    free.tap(thought_center);
    expect(free.view().game == Game::none, "Expired invitation still captured taps");
    auto blank = fixture(Moment::statues);
    blank.replay = Game::none;
    Driver bag(blank);
    bag.offer(Item::marble);
    bag.bag();
    expect(!bag.state().visit_days && bag.state().replay == Game::none, "Opening a game counted as playing");
    bag.offer(Item::bubbles);
    bag.tap({61, 58});
    bag.hold(380);
    bag.tap(bag.view().bubbles[3]);
    expect(bag.view().replay == Game::bubbles, "Replay still shows the invitation instead of the bag game");
    bag.rest();
    bag.reload();
    bag.tap(replay_center);
    expect(bag.view().game == Game::none, "An invisible replay responded during the greeting");
    bag.hold(3'000);
    bag.tap(replay_center);
    expect(bag.view().game == Game::none, "Temporary replay shortcut survived the next visit");
}

void check_play_progression() {
    // All ways into play must agree, including after a save in the bag.
    constexpr unsigned masks[]{8, 11, 15, 31, 63};
    for (unsigned stage = 0; stage < std::size(masks); ++stage) {
        auto r = fixture();
        r.growth = static_cast<Growth>(stage);
        Driver d(r);
        d.bag();
        unsigned seen = 0;
        for (unsigned i = 0; i < bag_order.size(); ++i) {
            const auto g = toy_game(d.view().bag_item);
            if (g != Game::none) {
                seen |= 1u << static_cast<unsigned>(g);
                d.reload();
                expect(toy_game(d.view().bag_item) == g, "Reload moved the selected toy");
                d.tap({40,35});
                expect(d.view().game == g, "Game did not start from its toy");
                d.bag();
                expect(!d.state().visit_days && !d.state().packed_balloon, "Cancelling awarded care or a balloon");
                if (g == Game::bubbles) d.bag();
                expect(toy_game(d.view().bag_item) == g, "Bag lost the cancelled toy");
            }
            d.swipe();
            if (d.view().bag_item == Item::water) break;
        }
        expect(seen == masks[stage], "Wrong set of unlocked toys");
        unsigned invited = 0;
        for (unsigned i = 0; i < std::size(games); ++i) {
            r.surprise_in = r.calm_in = 1;
            r.has_moment = 0;
            r.ended = 1;
            Driver next(r);
            r = next.state();
            const auto game = offered(r.moment);
            expect(unlocked(game, r.growth), "Locked invitation");
            invited |= 1u << static_cast<unsigned>(game);
        }
        expect(invited == seen, "Invitation deck skipped an unlocked toy");
    }
}

void check_new_games() {
    for (auto stage : {Growth::blossom, Growth::bouquet, Growth::fruit}) {
        auto r = fixture(Moment::melody);
        r.growth = stage;
        r.mute = stage == Growth::bouquet;
        Driver d(r);
        launch(d, Game::melody);
        auto listen = [&] {
            std::array<int, 5> heard{};
            unsigned n = 0;
            int last = -1;
            for (int i = 0; i < 400 && d.view().phase != 2; ++i) {
                d.step();
                const auto v = d.view();
                if (r.mute) expect(d.result.sound == Sound::none, "Muted song made a sound");
                if (v.note >= 0 && last != v.note) {
                    expect(n < heard.size(), "Extra note");
                    heard[n++] = v.note;
                    if (!r.mute)
                        expect(d.result.sound == static_cast<Sound>(static_cast<int>(Sound::low) + v.note),
                               "Sound and movement disagree");
                }
                last = v.note;
            }
            expect(n == d.view().length && d.view().phase == 2, "Song did not hand over to the child");
            return heard;
        };
        auto first = listen();
        d.tap({lane_x((first[0] + 1) % 3), 64});
        expect(!d.state().visit_days && d.view().phase == 3, "Wrong note earned credit");
        d.reload();
        for (unsigned n = 2; n <= last_phrase(stage); ++n) {
            const auto notes = listen();
            expect(d.view().length == n && notes[0] == first[0] && notes[1] == first[1], "Lost the melody");
            for (unsigned j = 0; j < n; ++j) {
                d.tap({lane_x(notes[j]), 67});
                d.hold(240);
                expect(World::readable(d.play->save()), "Invalid melody save");
            }
            d.hold(460);
        }
        expect(d.view().game == Game::none && d.view().replay == Game::melody &&
               d.state().packed_balloon && d.state().visit_days == 1, "Song did not finish");
    }
    Driver pots(fixture(Moment::ladybug));
    launch(pots, Game::ladybug);
    for (bool again : {false,true}) {
        int bug = pots.view().lane;
        pots.tap({lane_x(bug),64});
        pots.hold(1800);
        for (unsigned i = 0; i < swaps(again); ++i) {
            expect(pots.view().phase == 1, "Wrong number of swaps");
            const int left = pots.view().pair;
            if (bug == left || bug == left+1) bug = left + (bug == left);
            if (!i) pots.reload();
            pots.hold(swap_ms(again));
        }
        expect(pots.view().phase == 2 && pots.view().lane == bug, "Lost bug during shuffle");
        pots.tap({lane_x((bug+1)%3), 68});
        expect(pots.view().phase == 3 && pots.view().game == Game::ladybug, "Wrong pot ended play");
        pots.hold(930);
        pots.tap({lane_x(bug), 69});
        pots.hold(1260);
        expect(pots.view().game == Game::none && pots.view().replay == Game::ladybug &&
               pots.state().visit_days == 1 && pots.state().packed_balloon, "No reward for finding bug");
        if (!again) pots.tap(replay_center);
    }

    auto ripe = fixture(Moment::harvest);
    ripe.fruit_days = 2;
    Driver fruit(ripe);
    fruit.hold(400);
    launch(fruit, Game::harvest);
    Senses still;
    still.tilt_x = fruit.view().lane ? -36 : 36;
    fruit.hold(5500,still);
    expect(!fruit.view().step && !fruit.state().visit_days, "Basket collected fruit without movement");
    for (bool again : {false,true}) {
        unsigned red = 0, gold = 0;
        for (int i = 0; i < 9 && fruit.view().game != Game::none; ++i) {
            const auto v = fruit.view();
            expect(v.rematch == again, "Incorrect harvest order");
            if (v.falling_gold && gold < unsigned(again)) ++gold;
            if (!v.falling_gold && red < (again ? 2u : 3u)) ++red;
            Senses tilt;
            tilt.tilt_x = v.lane ? 36 : -36;
            fruit.hold(fall_ms(again), tilt);
            if (!i) { fruit.reload(); fruit.hold(360); }
            if (fruit.view().game != Game::none)
                expect(fruit.view().step == red+gold && fruit.view().golden == gold, "Wrong basket count");
        }
        expect(red + gold == 3 && fruit.view().game == Game::none && fruit.state().visit_days == 1 &&
               fruit.state().packed_balloon && fruit.view().replay == Game::harvest, "Harvest did not finish");
        if (!again) { fruit.hold(400); fruit.tap(replay_center); }
    }
    fruit.hold(5100);
    expect(fruit.view().giving, "Replaying permanently hid the ripe fruit");
}

void roll_berry(Driver& d) {
    d.offer(Item::berry);
    d.hold(320);
    Senses lean;
    lean.tilt_x = 45;
    d.hold(1'100, lean);
    d.hold(100);
}

void check_bag_carousel() {
    Driver d(fixture());
    d.bag();
    const auto drag = [&](int x, int y) {
        Senses touch;
        touch.finger = Point{x, y};
        d.step(touch);
    };
    expect(d.view().bag_above == Item::patch && d.view().bag_below == Item::berry,
           "The strip showed locked items");
    drag(38, 42);
    drag(40, 30);
    expect(d.view().bag_offset == -12 && d.view().bag_item == Item::water, "Bag did not follow finger");
    drag(42, 16);
    expect(d.view().bag_item == Item::berry && d.state().bag_item == Item::water,
           "Preview changed the selection before release");
    drag(40, 42);
    d.step();
    expect(d.view().bag_item == Item::water, "Returning to the start offered or changed the object");
    for (const Point p : {Point{40, 34}, Point{40, 43}, Point{62, 42}}) {
        drag(40, 40);
        drag(p.x, p.y);
        d.step();
        d.hold(240);
        expect(d.view().bag_item == Item::water && !d.view().bag_offset,
               "Short or horizontal drag offered or changed the object");
    }
    d.tap({67, 66});
    d.tap({40, 5});
    expect(d.view().bag_item == Item::water, "Tapped a preview or the old arrow");
    drag(40, 36);
    drag(40, 26);
    d.step();
    expect(d.state().bag_item == Item::berry, "Swipe did not commit on release");
    d.hold(160);
    expect(d.view().bag_item == Item::berry && d.view().bag_offset < 0, "Missing gentle rebound");
    d.hold(80);
    expect(!d.view().bag_offset, "Bag did not come to rest");
    d.swipe(28);
    expect(d.view().bag_item == Item::water, "Downward swipe did not go back");
    drag(40, 37);
    drag(42, 10);
    d.bag();
    d.step();
    d.bag();
    expect(d.view().bag_item == Item::water && !d.view().bag_offset, "Closing the bag left it moving");
    d.tap({18, 30});
    expect(d.view().bag_item == Item::none && d.view().item == Item::water,
           "Wide center tap did not offer the object");
}

void check_items() {
    Driver waiting(fixture(Moment::thirst));
    waiting.hold(6'820);
    expect(waiting.view().moment == Moment::free && waiting.state().ignored[1] == 1,
           "Fading a need should count once");
    waiting.tap(thought_center);
    expect(waiting.view().bag_item == Item::none, "Hidden thought opened the bag");
    Driver corner(fixture(Moment::hunger));
    corner.tap({67, 37});
    expect(corner.view().bag_item == Item::none, "Old thought position still opened bag");
    corner.tap({78, 2});
    expect(corner.view().bag_item == Item::berry, "Tap just outside the cloud missed");
    Driver thirsty(fixture(Moment::thirst));
    thirsty.hold(1'000);
    thirsty.tap(thought_center);
    expect(thirsty.view().bag_item == Item::water, "Thought bubble did not open the cup");
    thirsty.tap({40, 40});
    Senses lean;
    lean.tilt_x = 44;
    thirsty.hold(580, lean);
    expect(!thirsty.view().wet && thirsty.view().moment == Moment::thirst, "Water worked before pouring");
    thirsty.hold(60, lean);
    expect(thirsty.view().wet && thirsty.view().moment == Moment::free, "Pouring did not satisfy thirst");
    thirsty.hold(2'000, lean);
    expect(thirsty.view().phase == 5 && thirsty.view().mood == Mood::laugh, "Too much water did not trigger puddles");
    thirsty.step();
    expect(thirsty.view().item == Item::none, "Straightening did not stop pouring");
    thirsty.reload();
    expect(thirsty.view().wet, "Damp soil lost after reload");
    thirsty.local = afternoon + 6 * hour;
    thirsty.step();
    expect(!thirsty.view().wet, "Damp soil lasted over six hours");

    Driver hungry(fixture(Moment::hunger));
    hungry.hold(1'000);
    hungry.tap(thought_center);
    expect(hungry.view().bag_item == Item::berry, "Hunger did not select berry in bag");
    hungry.bag();
    for (int i = 0; i < 3; ++i) roll_berry(hungry);
    expect(hungry.view().seed && hungry.state().berry_count == 0 && hungry.view().moment == Moment::free,
           "Rolling three berries did not leave a seed and satisfy hunger");
    const auto planted = hungry.state().seed_at;
    hungry.local = afternoon + (day - afternoon % day) - 1;
    hungry.step();
    expect(hungry.view().seed && !hungry.view().flower, "Seed flowered before tomorrow");
    hungry.local = *hungry.local + 1;
    hungry.step();
    expect(!hungry.view().seed && hungry.view().flower && planted != 0, "Seed did not flower next day");

    auto sweet = fixture(Moment::hunger);
    sweet.favorite = 1;
    sweet.disliked = 0;
    Driver cake(sweet);
    cake.offer(Item::cake);
    cake.tap({64, 54});
    expect(cake.view().item == Item::cake && cake.view().phase == 1 && cake.view().cream && cake.view().hearts &&
           cake.view().moment == Moment::free, "Touch fallback did not light up favorite cake");
    cake.hold(19'960);
    expect(cake.view().item == Item::cake, "Balloon ended early");
    cake.hold(40);
    expect(cake.view().item == Item::none && !cake.view().cakes && cake.view().cream, "Balloon or refill incorrect");
    cake.offer(Item::cake);
    expect(cake.view().bag_item == Item::cake && !cake.view().cakes, "Empty cake was accepted");
    cake.bag();
    cake.reload();
    expect(cake.view().cream, "Cream moustache disappeared on reload");
    cake.stroke();
    expect(!cake.view().cream, "Caress did not wipe cream");
    cake.local = afternoon + day;
    cake.step();
    expect(cake.view().cakes, "Cake did not refill in one day");
    cake.offer(Item::cake);
    Senses breath; breath.breath = 80;
    cake.hold(220, breath);
    expect(cake.view().phase == 1, "Breath failed to extinguish the birthday candle");

    Driver disliked(sweet);
    disliked.hold(1'000);
    roll_berry(disliked);
    expect(disliked.view().mood == Mood::grimace && disliked.state().berry_count == 1,
           "Disliked berry did not trigger an accepting grimace");

    auto rewards = fixture();
    rewards.growth = Growth::branch;
    rewards.memory_count = 6;
    rewards.visit_days = 5;
    Driver late(rewards, date + 22 * hour);
    late.hold(1'000);
    late.offer(Item::hat);
    expect(late.view().hat, "Hat did not turn on after first branch");
    late.offer(Item::glasses);
    expect(late.view().hat && late.view().glasses && late.view().bag_item == Item::none,
           "Glasses displaced the hat or left the bag open");
    late.offer(Item::lantern);
    expect(late.view().lantern, "Night lantern did not light");
    late.reload();
    expect(late.view().hat && late.view().lantern && late.view().glasses, "Accessory was lost on reload");
    late.offer(Item::blanket);
    expect(late.view().blanket && !late.view().asleep, "Blanket skipped the rocking gesture");
    late.hold(1'000);
    for (int i = 0; i <= 4; ++i) {
        lean.tilt_x = i % 2 ? -40 : 40;
        late.hold(580, lean);
        if (i < 4) expect(!late.view().asleep, "Plaid skipped a half-swing");
    }
    expect(late.view().asleep, "Blanket and four half-swings did not put the cactus to sleep");
    late.reload();
    expect(late.view().asleep && !late.view().glasses && late.state().wearing_glasses,
           "Sleeping should put glasses aside until morning");
    late.local = date + day + 7 * hour;
    late.step();
    expect(!late.view().asleep && late.view().lantern, "Cactus did not wake in the morning");

    expect(late.view().glasses, "Glasses did not return after waking");
    late.offer(Item::glasses);
    late.reload();
    expect(!late.view().glasses && late.view().hat, "Removing glasses affected the hat");

    Driver from_bag(fixture(Moment::marble));
    from_bag.offer(Item::bubbles);
    expect(from_bag.view().game == Game::bubbles, "Bubble bottle did not start its game");
    from_bag.tap({40, 40});
    from_bag.hold(450);
    expect(from_bag.view().bubble_mask, "No active bubbles before PLUS");
    from_bag.bag();
    expect(from_bag.view().game == Game::none && !from_bag.view().bubble_mask &&
           from_bag.view().bag_item == Item::none, "PLUS should dismiss bubbles in one press");
    from_bag.reload();
    from_bag.bag();
    expect(from_bag.view().bag_item == Item::bubbles, "Next PLUS should open the bag");
    from_bag.offer(Item::marble);
    expect(from_bag.view().game == Game::marble && from_bag.view().marble, "Bag marble did not start its game");
    from_bag.bag();
    from_bag.swipe();
    expect(from_bag.view().bag_item == Item::statues, "Branch did not unlock statues");

    Driver cancel(fixture());
    cancel.offer(Item::blanket);
    cancel.bag();
    expect(cancel.view().bag_item == Item::none && !cancel.view().blanket &&
           cancel.view().item == Item::none, "PLUS should remove the blanket in one press");
    cancel.reload();
    expect(!cancel.view().blanket && !cancel.view().asleep, "Blanket stuck after closing the bag");
    cancel.offer(Item::blanket);
    cancel.hold(45'020);
    expect(!cancel.view().blanket && !cancel.view().asleep, "Blanket stuck after timeout");

    Driver noon_nap(fixture());
    Senses down;
    down.face_down = true;
    noon_nap.hold(30'020, down);
    noon_nap.step();
    expect(noon_nap.view().asleep, "Leaving the box face down did not cause a nap");
    noon_nap.local = afternoon + 2 * hour - 1;
    noon_nap.step();
    expect(noon_nap.view().asleep, "Nap ended before two hours");
    noon_nap.local = *noon_nap.local + 1;
    noon_nap.step();
    expect(!noon_nap.view().asleep, "Nap failed to end after two hours");
}

struct Life {
    unsigned needs = 0, invitations = 0, surprises = 0, calm = 0, stories = 0;
    unsigned offered_games = 0;
    bool successive_needs = false;
    bool successive_calm = false;
    Moment last = Moment::free;
    std::string sequence;

    void add(int date_index, int at, Moment m) {
        needs += is_need(m);
        invitations += is_invitation(m);
        calm += is_calm(m);
        stories += m == Moment::story;
        surprises += m >= Moment::hiccup && m <= Moment::visitor;
        if (is_invitation(m)) offered_games |= 1u << static_cast<unsigned>(offered(m));
        successive_needs |= is_need(m) && is_need(last);
        successive_calm |= is_calm(m) && is_calm(last);
        if (m != Moment::free) last = m;
        if (!sequence.empty()) sequence += " · ";
        sequence += "J" + std::to_string(date_index + 1) + " " + std::to_string(at) + "h " + names[static_cast<unsigned>(m)];
    }
};

enum class Profile { daily, frequent, rare, bedtime, away, weekly, four_days };

Life life(Profile profile) {
    Save saved;
    Life result;
    const auto visit = [&](int day_index, int at) {
        Driver d(date + day_index * day + at * hour, saved);
        d.meet();
        d.hold(3'020);
        const auto moment = d.view().moment;
        result.add(day_index, at, moment);
        if (moment == Moment::thirst) {
            d.tap(thought_center);
            d.tap({40, 40});
            Senses s; s.tilt_x = 40;
            d.hold(700, s);
            d.step();
        } else if (moment == Moment::hunger) {
            roll_berry(d);
        } else if (moment == Moment::story) {
            d.tap({40, 13});
        } else {
            d.stroke();
        }
        if (profile == Profile::bedtime) {
            d.local = date + day_index * day + 20 * hour;
            d.rest();
            expect(d.view().asleep && d.result.sleep, "Daily bedtime failed");
        } else if (profile != Profile::away) {
            d.rest();
        }
        saved = d.play->save();
    };
    if (profile == Profile::away) {
        visit(0, 18);
        visit(30, 18);
        return result;
    }
    const int interval = profile == Profile::weekly ? 7 : profile == Profile::four_days ? 4 : 1;
    for (int d = 0; d < (interval > 1 ? 91 : 28); d += interval) {
        if (profile == Profile::rare && d % 3 != 0) continue;
        if (profile == Profile::frequent) {
            visit(d, 8);
            visit(d, 13);
        }
        visit(d, 18);
    }
    return result;
}

void check_life() {
    const auto daily = life(Profile::daily);
    expect(daily.needs <= 14 && !daily.successive_needs && daily.invitations >= 6 && daily.offered_games == 11,
           "Daily life did not offer the three unlocked games, space needs, or offer six invitations");
    expect(!daily.successive_calm, "Two quiet moments occurred in a row");
    expect(!daily.stories, "Shelves came back during daily play");
    for (const auto profile : {Profile::frequent, Profile::rare, Profile::bedtime}) {
        const auto run = life(profile);
        if (!(run.needs && run.invitations && run.surprises && run.calm)) {
            std::fprintf(stderr, "%s\n", run.sequence.c_str());
        }
        expect(run.needs && run.invitations && run.surprises && run.calm,
               "A regular profile lost a category of recurring moment");
    }
    const auto away = life(Profile::away);
    expect(!away.stories && away.needs == 1, "A 30-day absence should offer one need, with no collection");
    for (auto profile : {Profile::weekly, Profile::four_days}) {
        const auto run = life(profile);
        expect(!run.stories && run.needs && run.invitations >= 2 && !run.successive_needs,
               "Occasional visits lost their variety");
    }
}

void check_time_and_saves() {
    constexpr Seconds old = 1'600'000'000;
    constexpr Seconds grown = old + 50 * day;
    const auto times = std::to_string(old) + " " + std::to_string(grown) + " " +
                       std::to_string(grown) + " " + std::to_string(grown + hour) + " " +
                       std::to_string(grown + 2 * hour) + " 0 1 1";
    const auto stock = " " + std::to_string(grown + 4 * hour) + " " + std::to_string(grown + hour) +
                       " " + std::to_string(grown + 2 * hour) + " 1";
    for (const auto version : {1, 2, 3}) {
        auto body = "cactus-v" + std::to_string(version) + " " + times;
        if (version >= 2) body += stock;
        if (version == 3) body += " " + std::to_string(grown + 365 * day);
        const auto input = bytes(body + "\n");
        expect(World::readable(input), "Legacy save rejected");
        const auto expected = decode(input);
        World migrated({0, version == 3 ? grown + 365 * day : grown}, input);
        const auto output = migrated.save();
        expect(std::equal(output.begin(), output.begin() + 10, "cactus-v9\n"), "V9 file header missing");
        auto again = decode(output);
        expect(again && expected && again->growth == Growth::blossom && again->clock.request == Condition::hungry &&
               again->clock.observed_at == expected->clock.observed_at && again->clock.born_at == old &&
               again->clock.last_system_at == expected->clock.last_system_at &&
               again->clock.needs_at == expected->clock.needs_at && again->clock.asleep &&
               again->clock.refill_at == expected->clock.refill_at &&
               again->clock.wearing_hat == (version >= 2), "Migration lost old age, inventory, sleep or clock");
        for (size_t i = 0; i < output.size(); ++i) {
            auto damaged = output;
            damaged[i] ^= 0x80;
            expect(!World::readable(damaged), "A damaged v9 byte was accepted");
        }
        auto truncated = output;
        truncated.pop_back();
        expect(!World::readable(truncated), "Truncated v9 was accepted");
    }
    // Frozen v4 save from e8a9f60. Keep the original offsets and checksum.
    Save v4(387, 0);
    const auto put = [&](size_t offset, std::initializer_list<uint8_t> bytes) {
        std::copy(bytes.begin(), bytes.end(), v4.begin() + offset);
    };
    put(0, {99, 97, 99, 116, 117, 115, 45, 118, 52, 10});
    put(47, {1});
    put(152, {255, 255, 255, 255, 255, 255, 255, 255});
    put(172, {211, 73, 232, 123, 14, 0, 2});
    put(259, {4, 8, 0, 1, 2, 3, 0, 1, 2, 3, 4, 5, 4, 8});
    put(353, {1});
    put(361, {3, 4, 2, 0, 0, 1, 0, 0, 0, 0, 0, 1});
    put(383, {173, 124, 202, 39});
    const auto migrated = decode(v4);
    expect(migrated && migrated->visit_days == 14 && migrated->growth == Growth::blossom && migrated->memory_count == 2 &&
           migrated->clock.wearing_hat && migrated->cream && !migrated->hide_visits && !migrated->found_this_visit &&
           !migrated->activity.rematch, "V4 progress lost on migration");
    // Same pet in v5, after learning the hiding trick. Both slots are empty.
    Save v5(v4.begin(), v4.end() - 4);
    v5[8] = '5';
    v5.insert(v5.end(), {2, 1, 0, 0x22, 0x37, 0x01, 0x87});
    const auto previous = decode(v5);
    expect(previous && previous->hide_visits == 2 && previous->found_this_visit &&
           previous->clock.wearing_hat && !previous->wearing_glasses &&
           previous->bag_item == Item::none && previous->activity.item == Item::none &&
           migrated->bag_item == Item::none && migrated->activity.item == Item::none,
           "Legacy empty slots turned into glasses or lost progress");
    // v6 appended the outfit and used slot 11 for "none", now the balloon.
    Save v6(v5.begin(), v5.end() - 4);
    v6[8] = '6';
    v6[260] = v6[272] = 11;
    v6.insert(v6.end(), {1, 0, 1, 0, 34, 181, 85, 115});
    const auto dressed = decode(v6);
    expect(dressed && dressed->wearing_glasses && dressed->wearing_scarf &&
           dressed->bag_item == Item::none && dressed->activity.item == Item::none &&
           !dressed->packed_balloon && !dressed->balloon_until, "V6 empty slots turned into balloons");
    // Real v7 bytes, before the patch took the old empty slot.
    Save v7(403, 0);
    const auto old_bytes = [&](size_t offset, std::initializer_list<uint8_t> values) {
        std::copy(values.begin(), values.end(), v7.begin() + offset);
    };
    old_bytes(0, {99, 97, 99, 116, 117, 115, 45, 118, 55, 10});
    old_bytes(19, {117, 18});
    old_bytes(26, {32, 45});
    old_bytes(29, {103});
    old_bytes(72, {16, 100, 19});
    old_bytes(105, {117, 18});
    old_bytes(152, {14});
    old_bytes(160, {32, 78});
    old_bytes(168, {32, 253});
    old_bytes(172, {211, 73, 232, 123, 4});
    old_bytes(178, {1});
    old_bytes(182, {10});
    old_bytes(259, {4, 12});
    old_bytes(262, {1, 2, 3});
    old_bytes(266, {1, 2, 3, 4, 5, 4, 12});
    old_bytes(353, {1});
    old_bytes(361, {3, 4, 6});
    old_bytes(366, {1});
    old_bytes(378, {1});
    old_bytes(386, {1});
    old_bytes(388, {1});
    old_bytes(390, {1});
    old_bytes(399, {202, 56, 199, 178});
    const auto old_save = decode(v7);
    expect(old_save && old_save->memory_count == 6 && old_save->packed_balloon &&
           old_save->legacy_glasses && !old_save->patch && old_save->bag_item == Item::none &&
           old_save->activity.item == Item::none && old_save->moment == Moment::free &&
           old_save->wearing_scarf && old_save->wearing_glasses, "v7 migration changed inventory");
    Driver legacy(afternoon, v7);
    legacy.offer(Item::lantern);
    expect(legacy.view().lantern && !legacy.view().cakes && legacy.state().visit_days == 4, "Lost old lamp or refill");
    legacy.local = afternoon + 17 * hour;
    legacy.step();
    expect(legacy.view().cakes == 1, "Old cooldown not honoured");
    legacy.reload();
    expect(legacy.view().cakes == 1, "Reload repeated an old refill");
    legacy.local = afternoon + 36 * hour;
    legacy.step();
    expect(legacy.view().cakes == 2, "Old cooldown did not switch to mornings");
    // Frozen v8 pet in the retired game, with clothes and cake stock.
    Save v8(454, 0);
    std::copy_n("cactus-v8\n", 10, v8.begin());
    for (int i : {152, 406, 434}) std::fill_n(v8.begin()+i, 8, 255);
    const auto old8 = [&](int i, std::initializer_list<uint8_t> b) {
        std::copy(b.begin(), b.end(), v8.begin()+i);
    };
    old8(172, {211,73,232,123,21,0,3,0,0,0,5});
    old8(257, {8,0,2,13,0,1,2,3,0,1,2,3,4,5,2,13});
    old8(353,{1}); old8(361,{3,4,0,0,0,1}); old8(388,{1}); old8(405,{2});
    old8(450,{67,177,163,159});
    const auto old_pet = decode(v8);
    expect(old_pet && old_pet->growth == Growth::bouquet && old_pet->visit_days == 21 &&
           old_pet->wearing_scarf && old_pet->cakes == 2 && old_pet->moment == Moment::free &&
           old_pet->activity.game == Game::none && old_pet->replay == Game::none &&
           old_pet->bag_item == Item::none && old_pet->trace == Gesture::none, "Lost v8 pet or started a locked game");
    v4.back() ^= 1;
    expect(!World::readable(v4), "Damaged v4 progress accepted");
    v4[271] = static_cast<uint8_t>(Game::statues);
    v4[315] = 4;
    put(383, {167, 234, 85, 158});
    const auto race = decode(v4);
    expect(race && race->activity.step == 4 && race->activity.rematch, "V4 race lost its last step");
    auto invalid = *migrated;
    invalid.hide_visits = 3;
    expect(!World::readable(encode(invalid)), "Impossible ritual counter accepted");
    expect(World::readable({}) && !World::readable(bytes("cactus-v8 33 33")) &&
           !World::readable(bytes("cactus-v1 9223372036854775808")), "Malformed version or integer accepted");

    Driver revised;
    revised.meet();
    const auto start = revised.state().clock.observed_at;
    revised.local = afternoon + 366 * day;
    revised.step();
    expect(revised.state().clock.observed_at == start && revised.result.save, "Forward wall clock anomaly aged the cactus");
    revised.local = afternoon;
    revised.step();
    expect(revised.state().clock.observed_at == start && revised.result.save, "Backward wall clock moved the game");
    revised.local = afternoon + 365 * day;
    revised.step();
    expect(revised.state().clock.observed_at == start + 365 * day && revised.view().growth == Growth::sprout,
           "A year without visits did not count correctly or caused growth");

    Driver calendar(fixture());
    calendar.stroke();
    calendar.local = afternoon + 2'000 * day;
    calendar.stroke();
    expect(calendar.state().visit_days == 1, "An ignored jump unlocked an extra visit day");
    calendar.local = afternoon;
    calendar.step();
    calendar.local = afternoon + day;
    calendar.stroke();
    expect(calendar.state().visit_days == 2, "Visit days stalled after a clock correction");

    Driver wrap(afternoon, encode(fixture()), std::numeric_limits<uint32_t>::max() - 150);
    Senses breath; breath.breath = 80;
    const auto tick = wrap.state().tick;
    wrap.hold(220, breath);
    expect(wrap.ms < 100 && wrap.state().tick == tick + 220 && wrap.view().mood == Mood::blow,
           "Monotonic rollover broke gesture timing");
    Senses mute; mute.mute = true;
    wrap.step(mute);
    expect(wrap.result.save && wrap.result.sound == Sound::none && wrap.view().muted, "Mute did not suppress audio");
    wrap.reload();
    Senses shake; shake.motion = 81;
    wrap.hold(340, shake);
    expect(wrap.view().muted && wrap.result.sound == Sound::none && wrap.view().mood == Mood::dance,
           "Muted game lost setting or failed to animate");

    for (const auto& [lean, hour_of_day] : {std::pair{-56, 8}, {-24, 13}, {25, 19}, {56, 22}}) {
        Driver unknown(std::nullopt);
        expect(unknown.view().sun, "Unknown time did not ask for sun");
        unknown.hold(1'000);
        Senses tilt; tilt.tilt_x = lean; tilt.motion = 15;
        unknown.hold(2'100, tilt);
        expect(unknown.view().sun, "Sun accepted before holding still");
        tilt.motion = 0;
        unknown.hold(1'980, tilt);
        expect(unknown.view().sun, "Sun accepted before two seconds");
        unknown.hold(60, tilt);
        expect(unknown.local && *unknown.local == hour_of_day * hour && !unknown.view().sun &&
               unknown.state().clock.observed_at == 0, "Sun slot returned the wrong clock or absence");
    }

    // Board with no RTC date or working tilt sensor. A touch alone must suffice.
    Session first({0, {}, 20'000}, {});
    Senses tap;
    tap.finger = Point{30, 24};
    first.update({20, {}}, tap);
    const auto picked = first.update({40, {}}, {}).set_clock;
    expect(picked && *picked == date + 13 * hour && !first.view().sun, "Touch did not select noon");
    unsigned seasons = 0;
    Save rolling = first.save();
    for (int i = 1; i <= 365; ++i) {
        Session resumed({0, *picked + i * day}, rolling);
        seasons |= 1u << static_cast<unsigned>(resumed.state().season);
        expect(resumed.view().weather != Weather::snow || resumed.state().season == Season::winter,
               "Approximate clock produced snow outside winter");
        rolling = resumed.save();
    }
    expect(seasons == 15, "Approximate calendar did not cycle through all seasons");

    auto cold = fixture();
    cold.season = Season::winter;
    cold.local_day = 20'000;
    cold.has_date = 1;
    Driver after_cut(std::nullopt, encode(cold));
    after_cut.hold(5'000);
    expect(after_cut.view().sun, "Sun picker accepted before the child tilted");

    Driver bedtime(std::nullopt, encode(cold));
    bedtime.tap({30, 24});
    expect(bedtime.local == date + 13 * hour, "Manual clock missing before sleep");
    bedtime.rest();
    expect(bedtime.result.sleep, "PWR failed to request deep sleep");
    const auto saved = bedtime.play->save();
    Driver resumed(*bedtime.local + 90, saved);
    expect(!resumed.view().sun && resumed.state().approximate &&
           resumed.state().clock.observed_at == bedtime.state().clock.observed_at + 90,
           "A timed wake must skip the sun picker and count the sleep once");
    Driver unpowered(std::nullopt, saved);
    expect(unpowered.view().sun, "A save alone cannot recover the time after power loss");
    Senses noon;
    noon.tilt_x = -24;
    after_cut.hold(2'100, noon);
    expect(after_cut.local && after_cut.state().season == Season::winter &&
           after_cut.state().clock.observed_at == cold.clock.observed_at,
           "Power cut lost season or invented absence");
    const auto forecast = after_cut.view().weather;
    after_cut.local = *after_cut.local + 7 * hour;
    after_cut.step();
    expect(after_cut.view().weather == forecast, "Weather changed within the same day");

    for (unsigned month = 1; month <= 12; ++month) {
        unsigned snow = 0;
        for (unsigned d = 0; d < 16; ++d) snow += seasonal_weather(d, season_of_month(month)) == Weather::snow;
        expect(snow == (month <= 2 || month == 12 ? 1u : 0u), "Snow escaped the winter months");
    }
}

void check_growth_and_surprises() {
    auto record = fixture();
    record.clock.observed_at = 93 * day;
    record.clock.needs_at = {93 * day, 93 * day, 0};
    record.visit_days = 3;
    Driver late(record);
    late.hold(1'000);
    expect(late.view().growth == Growth::sprout, "Three visits allowed the first branch");
    late.stroke();
    expect(late.view().growth == Growth::branch && late.view().mood == Mood::growth,
           "Fourth visit did not animate the first branch");
    late.stroke();
    expect(late.state().visit_days == 4, "A second caress counted the same day twice");
    for (unsigned i = 1; i <= 20; ++i) {
        late.local = afternoon + i * day;
        late.reload();
        late.hold(3100);
        late.stroke();
        if (i == 6) expect(late.view().growth == Growth::blossom, "Tenth visit did not grow flower");
    }
    expect(late.view().growth == Growth::bouquet, "Frequent visits did not grow bouquet");
    late.local = afternoon;
    late.step();
    expect(late.view().growth == Growth::bouquet, "Changing the clock shrank the cactus");
    for (const auto& [age, count, stage] : {std::tuple{14 * day, 4, Growth::branch},
                                           {42 * day, 10, Growth::blossom}, {90 * day, 16, Growth::bouquet},
                                           {150 * day, 24, Growth::fruit}}) {
        auto almost = fixture();
        almost.growth = static_cast<Growth>(static_cast<unsigned>(stage) - 1);
        almost.clock.observed_at = age - 1;
        almost.clock.needs_at = {age, age, 0};
        almost.visit_days = count;
        Driver d(almost);
        d.step();
        expect(d.view().growth != stage, "Growth occurred before the minimum age");
        d.local = afternoon + 1;
        d.step();
        expect(d.view().growth != stage, "A birthday without care granted a stage");
        d.stroke();
        expect(d.view().growth == stage, "Growth age threshold missed");
    }

    auto r = fixture(Moment::hiccup);
    Driver hic(r);
    hic.hold(1'800);
    expect(hic.view().mood == Mood::hiccup && hic.result.sound == Sound::hiccup, "Hiccup did not jump on its second beat");
    Senses s; s.face_down = true;
    hic.hold(880, s);
    hic.step();
    expect(hic.view().moment == Moment::hiccup, "A short turnover changed the hiccup");
    Driver hic_drink(r);
    hic_drink.hold(1'020);
    hic_drink.offer(Item::water);
    s = {}; s.tilt_y = 40;
    hic_drink.hold(660, s);
    expect(hic_drink.view().moment == Moment::free, "Water did not cure the hiccup");
    Driver hic_rock(r);
    hic_rock.hold(1'020);
    for (int i = 0; i <= 4; ++i) {
        s = {}; s.tilt_x = i % 2 ? -40 : 40;
        hic_rock.hold(580, s);
    }
    expect(hic_rock.view().moment == Moment::free, "Rocking did not cure the hiccup");
    Driver hic_wait(r);
    for (int i = 0; i < 6; ++i) { hic_wait.hold(10'000); hic_wait.tap({20, 72}); }
    expect(hic_wait.view().moment == Moment::free, "Hiccup did not expire after a minute");

    Driver feather(fixture(Moment::feather));
    s = {}; s.breath = 80;
    feather.hold(220, s);
    expect(feather.view().moment == Moment::free && feather.view().mood == Mood::blow, "Feather resisted breath");
    Driver sneeze(fixture(Moment::feather));
    sneeze.hold(9'800);
    expect(sneeze.view().mood == Mood::sneeze, "Feather did not cause an eventual sneeze");
    Driver guest(fixture(Moment::visitor));
    guest.tap({13, 61});
    expect(guest.view().visitor_loop, "Visitor did not loop after touch");
    guest.hold(2'620);
    expect(guest.view().moment == Moment::free, "Visitor did not leave");
    Driver calm(fixture(Moment::leaf));
    calm.stroke();
    expect(calm.view().hearts && calm.state().visit_days == 1, "Quiet caress failed to leave an extra cuddle");

    Save save;
    for (int i = 0; i < 24; ++i) {
        Driver visitor(afternoon + i * 7 * day, save);
        visitor.meet();
        visitor.hold(3'020);
        expect(!visitor.state().memory_count && visitor.state().moment != Moment::story &&
               !visitor.state().visit_days, "Absence awarded a gift or care day");
        visitor.rest();
        save = visitor.play->save();
    }

    Driver energy(fixture(Moment::marble));
    launch(energy, Game::marble);
    for (unsigned i = 0; i < 3; ++i) {
        energy.bag();
        energy.offer(Item::marble);
    }
    expect(energy.state().energy == 0 && energy.view().game == Game::marble && energy.view().tired,
           "Exhaustion stopped play or wrapped energy around");
    energy.local = afternoon + 3 * hour;
    energy.step();
    expect(energy.state().energy == 3, "Three hours did not restore energy");
}

void check_shared_days() {
    // One favourite ritual per save, with no attempt to anticipate invitations.
    enum class Ritual { stroke, dance, tickle, berry, drink, rock, blanket };
    for (const auto ritual : {Ritual::stroke, Ritual::dance, Ritual::tickle,
                              Ritual::berry, Ritual::drink, Ritual::rock, Ritual::blanket}) {
        Save saved;
        for (unsigned i = 0; i < 28; ++i) {
            Driver d(afternoon + i * day, saved);
            d.meet();
            d.hold(3'200);
            Senses s;
            switch (ritual) {
                case Ritual::stroke: d.stroke({38, 32}); break;
                case Ritual::dance:
                    s.motion = 82;
                    for (int j = 0; j < 3; ++j) { d.hold(320, s); d.step(); }
                    break;
                case Ritual::tickle:
                    for (int j = 0; j < 4; ++j) { d.tap({38, 33}); d.hold(140); }
                    break;
                case Ritual::berry: roll_berry(d); break;
                case Ritual::drink:
                    d.offer(Item::water);
                    s.tilt_x = 40;
                    d.hold(780, s);
                    d.step();
                    break;
                case Ritual::blanket:
                case Ritual::rock:
                    if (ritual == Ritual::blanket) d.offer(Item::blanket);
                    for (int j = 0; j < 11; ++j) {
                        s.tilt_x = j % 2 ? -40 : 40;
                        d.hold(500, s);
                    }
                    break;
            }
            d.hold(2'000);
            d.rest();
            saved = d.play->save();
            expect(d.state().visit_days == i + 1, "An unprompted ritual did not count exactly once");
        }
        auto progress = decode(saved);
        expect(progress && progress->growth == Growth::branch && progress->memory_count == 0,
               "Growth depended on the choice of ritual");
    }
}

void check_balloon() {
    const auto play = [](Driver& d) {
        d.offer(Item::bubbles);
        d.tap({61, 58});
        d.hold(380);
        d.tap(d.view().bubbles[3]);
        expect(d.view().game == Game::none, "Bubble game did not finish");
    };
    Driver d(fixture());
    play(d);
    d.bag();
    expect(d.view().bag_item == Item::balloon, "The new balloon was not presented");
    d.bag();
    play(d);
    expect(!(d.state().pending_gifts & gift_bit(Item::balloon)), "The same balloon was presented twice");
    d.rest();
    constexpr auto given = afternoon + 10 * day;
    Driver gift(given, d.play->save());
    gift.hold(3'200);
    expect(gift.state().packed_balloon && !gift.view().balloon_left, "Packed balloon expired");
    gift.offer(Item::balloon);
    expect(!gift.state().packed_balloon && gift.view().balloon_left == 36 * hour &&
           gift.view().bag_item == Item::none && gift.view().mood == Mood::cheer,
           "Offering a balloon failed");
    gift.hold(1'200);
    gift.tap(mousse::cactus::balloon_center(gift.view(), gift.play->frame()));
    expect(gift.view().mood == Mood::laugh && gift.view().balloon_bop_ms == 0,
           "Touching the balloon did not make it bounce");
    play(gift);
    expect(!gift.state().packed_balloon, "Another balloon was earned while one was tied to the pot");
    gift.rest();
    Driver next(given + 35 * hour, gift.play->save());
    expect(next.view().balloon_left == hour, "Balloon timer restarted after sleep");
    next.reload();
    expect(next.view().balloon_left == hour, "Reload changed balloon lifetime");
    Driver expired(given + 36 * hour, next.play->save());
    expect(!expired.view().balloon_left && !expired.state().packed_balloon, "Balloon outlived its deadline");
    expired.hold(3'200);
    play(expired);
    expect(expired.state().packed_balloon, "A new balloon could not be earned");
}

void check_wardrobe() {
    // The same short visit on scattered days earns a hat, not a streak.
    Save progress;
    unsigned shared = 0;
    for (int day_index : {0, 3, 10}) {
        Driver d(afternoon + day_index * day, progress);
        d.meet();
        d.hold(3'200);
        d.stroke();
        d.stroke();
        expect(d.state().visit_days == ++shared, "Repeated gestures earned an extra day");
        expect(bool(d.state().pending_gifts & gift_bit(Item::beanie)) == (shared == 3),
               "Beanie did not unlock on the third shared day");
        d.rest();
        progress = d.play->save();
    }
    const auto earned = decode(progress);
    expect(earned && earned->growth == Growth::sprout, "A long break accelerated growth");

    // A single short visit every four days is enough to discover the wardrobe.
    for (int i = 0; i < 32; ++i) {
        Driver visit(afternoon + (14 + i * 4) * day, progress);
        visit.hold(3'200);
        visit.stroke();
        visit.rest();
        progress = visit.play->save();
    }
    Driver returning(afternoon + 142 * day, progress);
    returning.hold(3'200);
    expect(returning.view().growth == Growth::bouquet && !returning.state().memory_count &&
               returning.state().visit_days == 35, "Infrequent visits stalled progress");
    returning.offer(Item::beanie);
    returning.offer(Item::scarf);
    returning.offer(Item::glasses);
    returning.reload();
    expect(returning.view().beanie && returning.view().scarf && returning.view().glasses,
           "The outfit did not survive reloading after months of visits");

    auto r = fixture(Moment::thirst);
    r.visit_days = 3;
    r.pending_gifts = gift_bit(Item::beanie);
    Driver d(r);
    d.hold(500); // Learn the resting position before tipping the cup.
    d.bag();
    expect(d.view().bag_item == Item::water, "New clothes took priority over a drink");
    d.tap({40, 40});
    Senses sip;
    sip.tilt_x = 40;
    d.hold(850, sip);
    d.step();
    expect(d.view().wet && d.view().moment == Moment::free, "The drink did not finish");
    d.reload();
    d.bag();
    expect(d.view().bag_item == Item::beanie, "The gift was lost during care");
    d.tap({40, 40});
    expect(d.view().beanie && !d.view().hat && !d.state().pending_gifts, "Beanie not equipped");
    d.hold(1'800);
    const auto pom = mousse::cactus::play_targets(d.view(), d.play->frame()).hat;
    d.tap(pom);
    expect(d.view().trick == Trick::pompom && d.view().mood == Mood::laugh,
           "Tapping the pompom did not make the sprout laugh");
    d.hold(940);
    expect(d.view().trick == Trick::none, "The pompom kept bouncing");
    d.bag();
    expect(d.view().bag_item == Item::beanie, "Bag forgot last selection");
    d.swipe();
    expect(d.view().bag_item == Item::water, "The sprout could browse locked accessories");

    auto grown = fixture();
    grown.clock.observed_at = 14 * day;
    grown.visit_days = 4;
    grown.memory_count = 1; // grandfather the scarf from a legacy shelf
    Driver outfit(grown);
    outfit.stroke();
    expect(outfit.state().pending_gifts & gift_bit(Item::hat), "Branch did not reveal the hat");
    outfit.bag();
    expect(outfit.view().bag_item == Item::glasses, "Fifth day did not reveal the glasses");
    outfit.tap({40, 40});
    outfit.offer(Item::hat);
    outfit.offer(Item::scarf);
    outfit.offer(Item::beanie);
    outfit.reload();
    expect(outfit.view().glasses && outfit.view().scarf && outfit.view().beanie && !outfit.view().hat,
           "Beanie should only replace the party hat");
    outfit.offer(Item::hat);
    expect(outfit.view().hat && !outfit.view().beanie && outfit.view().scarf && outfit.view().glasses,
           "Party hat should only replace the beanie");
    outfit.offer(Item::scarf);
    outfit.offer(Item::glasses);
    outfit.offer(Item::hat);
    outfit.reload();
    expect(!outfit.view().hat && !outfit.view().beanie && !outfit.view().scarf && !outfit.view().glasses,
           "Unable to go back to the original outfit");
}

void check_rituals() {
    const auto find = [](Driver& d) {
        d.hold(3'100);
        for (int i = 0; i < 4; ++i) {
            d.tap({38, 33});
            d.hold(140);
        }
        expect(d.view().trick == Trick::tickled, "Missing tickle laugh");
        d.hold(700);
        expect(d.view().trick == Trick::hiding, "Did not hide after tickling");
        d.tap({32, 53});
        expect(d.view().trick == Trick::pop && d.view().side == -1, "Did not spring up under the finger");
    };
    auto r = fixture();
    r.surprise_in = 4;
    r.calm_in = 2;
    Driver first(r, date + 8 * hour);
    find(first);
    first.reload();
    find(first);
    expect(first.state().visit_days == 1 && first.state().hide_visits == 1,
           "Reload counted twice as a new visit");
    first.rest();
    Driver second(date + 12 * hour, first.play->save());
    find(second);
    expect(second.state().hide_visits == 2 && second.state().visit_days == 1,
           "Two visits in one day should teach one trick and count one day");
    second.rest();
    const auto known = second.play->save();
    Driver third(date + 16 * hour, known);
    expect(third.view().trick == Trick::hiding && !third.state().hide_visits &&
           third.state().invitation_cursor == second.state().invitation_cursor,
           "Familiar greeting missing or consumed another invitation");
    third.hold(2'800);
    expect(third.view().trick == Trick::pop && third.view().side == 1 && !third.state().found_this_visit,
           "Waiting should end the trick without teaching it");
    third.hold(1'000);
    expect(third.view().trick == Trick::none && third.view().moment == Moment::free,
           "Familiar greeting did not leave time for free play");
    Driver cuddle(date + 16 * hour, known);
    cuddle.stroke({40, 43});
    expect(cuddle.view().trick == Trick::none && cuddle.view().mood == Mood::stroke, "Cannot interrupt with a stroke");
    Driver absent(date + 30 * day, known);
    expect(absent.view().trick == Trick::none && absent.state().hide_visits == 2,
           "The trick interrupted a long absence or was forgotten");

    Driver direct(fixture());
    Senses cover;
    cover.face_down = true;
    direct.hold(900, cover);
    direct.step();
    expect(direct.view().replay == Game::none && !direct.view().asleep && !direct.state().visit_days,
           "A short turnover gave care credit or launched a game");

    Driver drink(fixture());
    drink.hold(1'000);
    drink.offer(Item::water);
    Senses lean;
    lean.tilt_x = 45;
    drink.hold(2'750, lean);
    drink.step();
    expect(drink.view().trick == Trick::puddle && drink.state().visit_days == 1, "Missing spill");
    drink.tap({20, 72});
    drink.hold(660);
    expect(drink.view().side == -1 && drink.view().mood == Mood::laugh, "Missing splash reply");
    drink.hold(5'500);
    expect(drink.view().trick == Trick::none, "Puddle never dried");

    r.weather = Weather::rain;
    r.memories = Record{}.memories;
    std::swap(r.memories[0], r.memories[4]);
    r.memory_count = 1;
    Driver boat(r);
    boat.hold(500);
    boat.tap(boat_dock);
    for (int i = 0; i < 10; ++i) {
        lean.tilt_x *= -1;
        boat.hold(500, lean);
    }
    expect(boat.view().trick == Trick::boat && !boat.view().asleep, "Sailing turned into rocking to sleep");
    boat.hold(7'100);
    expect(boat.view().trick == Trick::none, "Boat not put away");

    r.growth = Growth::blossom;
    r.clock.wearing_hat = true;
    Driver hat(r);
    Senses puff;
    puff.breath = 80;
    hat.hold(240, puff);
    hat.hold(600);
    expect(hat.view().trick == Trick::slipped_hat && !hat.view().firefly_mask, "Hat did not catch the breath");
    hat.tap(mousse::cactus::play_targets(hat.view(), hat.play->frame()).hat);
    expect(hat.view().trick == Trick::none && !hat.view().firefly_mask, "Hat did not straighten");
    hat.tap(mousse::cactus::play_targets(hat.view(), hat.play->frame()).flower);
    expect(hat.view().firefly_mask == 1, "Flower lost its firefly with a hat on");
}

void check_arrival() {
    Driver cold(std::nullopt);
    expect(cold.view().sun && cold.view().arrival == Arrival::none, "Star hid the clock picker");
    cold.tap({71, 22});
    expect(cold.local && cold.view().arrival == Arrival::star, "Sun picker skipped the opening");
    Senses mute;
    mute.mute = true;
    cold.step(mute);
    for (unsigned n = 0; n < 3000 && !cold.view().off; ++n) {
        cold.step();
        expect(cold.result.sound == Sound::none, "Opening ignored mute");
    }
    expect(cold.result.sleep && cold.result.save && cold.state().first_cuddle &&
           !cold.view().asleep && !cold.state().visit_days, "Unopened present lost its first meeting");
    Driver unwrapped(*cold.local + 12 * day, cold.play->save());
    expect(unwrapped.view().arrival == Arrival::star && !unwrapped.state().clock.observed_at &&
           unwrapped.view().cakes == 1, "The pet aged before the first meeting");
    unwrapped.tap({1,1});
    unwrapped.hold(2600);
    expect(unwrapped.view().arrival == Arrival::hello && unwrapped.view().muted &&
           !unwrapped.state().visit_days, "Early touch got lost or awarded care");
    unwrapped.reload();
    unwrapped.hold(3100);
    expect(unwrapped.view().arrival == Arrival::none && unwrapped.view().moment == Moment::cuddle,
           "Restart during emergence repeated the opening");
    unwrapped.stroke();
    expect(unwrapped.view().moment == Moment::bubbles && unwrapped.state().visit_days == 1,
           "First stroke did not start play");
    unwrapped.rest();
    Driver reset(std::nullopt, unwrapped.play->save());
    reset.tap({28,25});
    expect(reset.view().arrival == Arrival::none && reset.state().visit_days == 1,
           "Resetting the clock repeated the opening");
    Driver prepare;
    prepare.hold(1800);
    expect(prepare.result.sound == Sound::drop, "Missing landing sound");
    prepare.rest();
    prepare.reload();
    expect(prepare.view().arrival == Arrival::star, "PWR skipped the opening");
    prepare.bag();
    expect(prepare.view().bag_item == Item::water && !prepare.state().first_cuddle, "PLUS did not skip the opening");
}

void check_care_cycle() {
    Driver first;
    first.meet();
    first.hold(3100);
    expect(first.view().moment == Moment::cuddle && first.view().cakes == 1, "Newborn missing its first cuddle");
    first.stroke();
    expect(first.view().moment == Moment::bubbles && first.view().care_ms, "Cuddle did not invite play");
    Driver d(fixture());
    d.offer(Item::patch);
    d.hold(600);
    d.reload();
    expect(d.view().patch && !d.state().visit_days, "Sticker counted as care or was lost");
    d.offer(Item::patch);
    expect(!d.view().patch, "Sticker could not be removed");
    d.offer(Item::balloon);
    expect(!d.view().knows_balloon && d.view().hint && !d.state().visit_days, "Mystery spent a gift");
    d.tap({40,30});
    expect(d.view().game == Game::bubbles, "Mystery did not launch bubbles");
    d.tap({61,58});
    d.hold(420);
    d.tap(d.view().bubbles[3]);
    d.offer(Item::balloon);
    d.reload();
    d.offer(Item::balloon);
    expect(d.view().knows_balloon && !d.view().packed_balloon && d.view().hint &&
           d.view().balloon_left == balloon_lifetime, "Empty balloon became unknown or attached twice");
    Driver cake(fixture());
    cake.offer(Item::cake);
    cake.bag();
    expect(cake.view().cakes == 1, "Abandoned candle took a serving");
    cake.offer(Item::cake);
    cake.tap({40,30});
    cake.local = date + day + 6*hour - 1;
    cake.step();
    expect(!cake.view().cakes, "Refilled before 6 am");
    ++*cake.local;
    cake.step();
    cake.reload();
    expect(cake.view().cakes == 1, "Missed morning or double refill");
    cake.local = afternoon + 10*day;
    cake.step();
    expect(cake.view().cakes == 2, "Morning stock did not cap at two");
    Driver rest(fixture(Moment::thirst));
    rest.stroke();
    rest.hold(12300);
    expect(rest.state().ignored[1] == 1 && rest.state().visit_days == 1, "Cuddling erased thirst");
    auto r = rest.state();
    r.ignored[1] = 2;
    r.clock.needs_at = {3*day, 0, 0};
    r.previous = Moment::free;
    Driver sip(afternoon + 4*hour, Driver::anchored(r, afternoon));
    sip.hold(3200);
    expect(sip.view().moment == Moment::sip, "Repeated thirst wasn't resolved autonomously");
    sip.hold(1300);
    expect(!sip.state().ignored[1] && sip.state().visit_days == 1 &&
           sip.state().clock.needs_at[1] == 4*day + 4*hour, "Autonomous care awarded a day or stayed due");

    auto next = afternoon;
    Save save;
    for (auto stage : {Growth::branch, Growth::blossom, Growth::bouquet, Growth::fruit}) {
        save = practice_visits(save, next);
        Driver p(next, save);
        p.hold(3100);
        expect(p.view().growth < stage, "Simulator skipped the last gesture");
        p.stroke();
        expect(p.view().growth == stage, "Accelerated visits did not prepare a growth gesture");
        save = p.play->save();
    }
    Driver ripe(next+day, save);
    ripe.hold(3100);
    ripe.stroke();
    expect(ripe.view().ripeness == 2, "Fruit didn't ripen");
    Driver gift(next+2*day, ripe.play->save());
    gift.hold(3100);
    gift.stroke();
    gift.hold(13000);
    expect(gift.view().giving, "No gift from Mousse");
    gift.rest();
    Driver return_visit(next+3*day, gift.play->save());
    return_visit.hold(3100);
    expect(return_visit.view().giving, "Fruit lost on leaving");
    auto waiting = return_visit.state();
    waiting.clock.needs_at[0] = waiting.clock.observed_at;
    waiting.previous = Moment::free;
    Driver later(next+4*day, encode(waiting));
    later.hold(3100);
    expect(is_need(later.view().moment) && !later.view().giving,
           "Unclaimed fruit blocked ordinary needs");
    later.hold(12100);
    expect(later.view().giving, "Fruit disappeared after a need");
    return_visit.tap(fruit_hand);
    save = return_visit.play->save();
    for (int i = 1; i <= 7; ++i) {
        Driver repeat(next+(3+i)*day, save);
        repeat.hold(3100);
        repeat.stroke();
        expect(repeat.view().ripeness == 3 ? i == 7 : i < 7, "Wrong second harvest date");
        save = repeat.play->save();
    }
    auto bedtime = fixture(Moment::bedtime);
    Driver tired(bedtime);
    tired.tap(thought_center);
    expect(tired.view().bag_item == Item::blanket, "Moon did not open blanket");
    Driver regular(afternoon);
    regular.meet();
    regular.hold(3100);
    regular.stroke();
    auto old = regular.play->save();
    for (int i = 0; i < 6; ++i) {
        Driver reset(std::nullopt, old);
        reset.tap({11,25});
        reset.stroke();
        expect(reset.state().visit_days == 1 && reset.view().cakes == 1 &&
               !reset.state().clock.observed_at, "Restart minted a reward or aged the pet");
        old = reset.play->save();
    }
    auto last = fixture();
    last.clock.observed_at = 14 * day;
    last.visit_days = 3;
    Driver interrupted(last);
    interrupted.offer(Item::cake);
    interrupted.tap({45,35});
    expect(interrupted.state().growth_pending && interrupted.view().growth == Growth::sprout,
           "Cake animation was interrupted by growth");
    interrupted.rest();
    interrupted.reload();
    interrupted.hold(3100);
    expect(interrupted.view().growth == Growth::branch && !interrupted.state().growth_pending,
           "Pending growth was lost in sleep");
}

void check_companion() {
    Driver slow(fixture());
    for (int i = 0; i < 5; ++i) {
        slow.stroke();
        expect(!slow.view().heart_burst, "Spaced strokes triggered a burst");
        slow.hold(1'200);
    }
    Driver quick(fixture());
    quick.stroke();
    quick.stroke();
    const auto trail = quick.view().rising_hearts;
    expect(trail[0] && trail[1] && *trail[0] > *trail[1] && !quick.view().heart_burst,
           "A new stroke reset the preceding heart");
    quick.stroke();
    expect(quick.view().heart_burst == 0 && !quick.view().star_burst_ms, "Quick caresses did not burst alone");
    quick.hold(1'060);
    expect(quick.view().heart_burst == 11, "Second hop ended too early");
    quick.hold(100);
    expect(!quick.view().heart_burst && quick.view().rising_hearts[2], "Incorrect burst lifetime");
    quick.hold(220);
    expect(!quick.view().rising_hearts[2], "Rising heart never cleared");
    Senses shake;
    shake.motion = 82;
    for (int i = 0; i < 3; ++i) {
        quick.hold(320, shake);
        quick.step();
    }
    expect(quick.view().star_burst_ms && !quick.view().heart_burst, "Quick shakes did not burst alone");
    quick.rest();
    quick.reload();
    expect(!quick.view().star_burst_ms, "Burst leaked across visits");
    quick.hold(13'000);
    expect(quick.state().mood == Mood::dance && quick.state().visit_days == 1, "Missing spontaneous imitation");

    for (auto stage : {Growth::sprout, Growth::branch, Growth::blossom, Growth::bouquet, Growth::fruit}) {
        auto r = fixture();
        r.growth = stage;
        Driver player(r);
        const auto targets = mousse::cactus::play_targets(player.view(), player.play->frame());
        player.tap(targets.paw);
        expect(player.view().waving == (stage >= Growth::branch), "Wrong age for high five");
        player.hold(1'800);
        expect(!player.view().waving, "High five never ended");
        player.tap(targets.flower);
        const int mask = stage >= Growth::bouquet ? 7 : stage == Growth::blossom ? 1 : 0;
        expect(player.view().firefly_mask == mask, "Wrong number of fireflies");
        if (!mask) continue;
        for (int i = 0; i < 3 && player.view().firefly_mask; ++i) player.tap(player.view().fireflies[i]);
        expect(!player.view().firefly_mask && player.view().hearts && player.view().mood == Mood::cheer,
               "Last firefly did not celebrate");
        Senses puff;
        puff.breath = 80;
        player.hold(240, puff);
        expect(player.view().firefly_mask == mask, "Breath did not release fireflies");
        player.hold(10'020);
        expect(!player.view().firefly_mask, "Uncaught fireflies stayed on screen");
    }
}

void check_sound() {
    for (unsigned i = 1; i <= static_cast<unsigned>(Sound::high); ++i) {
        const auto sound = static_cast<Sound>(i);
        const auto frames = sound_samples(sound);
        expect(frames > 1'000 && frames < 40'000 && sound_sample(sound, 0) == 0 && sound_sample(sound, frames) == 0,
               "Sound envelope or duration invalid");
        int energy = 0;
        for (uint32_t j = 0; j < frames; ++j) {
            const int sample = std::abs(sound_sample(sound, j));
            expect(sample < 8'000, "Sound exceeded soft volume limit");
            energy += sample;
        }
        expect(energy > 15'000, "Sound is silent");
    }
}

bool green(uint16_t pixel) {
    const int r = pixel >> 11;
    const int g = (pixel >> 5) & 63;
    const int b = pixel & 31;
    return g > 2 * r + 5 && g > 2 * b + 5;
}

template <typename Draw>
void stage_scenes(Growth stage, Draw draw) {
    View base;
    base.growth = stage;
    if (stage == Growth::fruit) base.ripeness = 3;
    auto v = base;
    draw("au repos", v, 17);
    v.moment = Moment::bubbles; v.tilt_x = 100;
    draw("bulle de pensée", v, 4);
    v = base; v.hat = v.cream = true;
    draw("chapeau et moustache", v, 17);
    v = base; v.beanie = v.scarf = true; v.glasses = stage >= Growth::branch;
    draw("bonnet et écharpe", v, 17);
    v.mood = Mood::laugh; v.trick = Trick::pompom; v.trick_age = v.mood_age = 150;
    draw("pompon", v, 3);
    v = base; v.asleep = v.blanket = true; v.light = Light::evening; v.tilt_x = -42;
    draw("sous la couverture", v, 17);
    v = base; v.patch = true;
    if (stage == Growth::fruit) v.ripeness = 3;
    draw("pansement", v, 17);
    v = base; v.mood = Mood::growth; v.mood_age = 150;
    draw("il grandit", v, 17);
    for (const int tilt : {-100, 100}) {
        v = base; v.cream = v.hat = true; v.tilt_x = tilt; v.tilt_y = -100;
        v.mood = Mood::reunion; v.mood_age = 300;
        draw(tilt < 0 ? "saut à gauche" : "saut à droite", v, 17);
        v.mood = Mood::neutral; v.item = Item::cake; v.phase = 1; v.scene_age = 1000;
        draw(tilt < 0 ? "gonflé à gauche" : "gonflé à droite", v, 17);
        v.item = Item::none; v.mood = Mood::laugh; v.trick = Trick::pop;
        v.trick_age = v.mood_age = 300; v.side = tilt < 0 ? -1 : 1;
        draw("sortie du pot après la cachette", v, 6);
    }
}

void check_buffer_alignment() {
    // The board's heap may place a Cactus at any multiple of its own alignment.
    alignas(16) static unsigned char memory[sizeof(Cactus) + 16];
    for (size_t offset = 0; offset < 16; offset += alignof(Cactus)) {
        const auto cactus = new (memory + offset) Cactus;
        const auto address = reinterpret_cast<uintptr_t>(cactus->draw(View{}, 0).data());
        const auto start = reinterpret_cast<uintptr_t>(cactus);
        expect(address % 16 == 0, "Frame is not aligned for the ESP32-S3 SIMD stores");
        expect(address >= start && address + 2 * sizeof(Frame) <= start + sizeof(Cactus),
               "Frame and depth leave the Cactus object");
        cactus->~Cactus();
    }
}

void check_framing() {
    Cactus cactus;
    constexpr uint16_t face_ink = 0x31c8;
    for (unsigned stage = 0; stage < mousse::cactus::growth_stages; ++stage) {
        const auto growth = static_cast<Growth>(stage);
        stage_scenes(growth, [&](const char* name, const View& v, unsigned frame) {
            const auto& pixels = cactus.draw(v, frame);
            for (int i = 0; i < mousse::size; ++i) {
                for (const int index : {i, i * mousse::size, i * mousse::size + mousse::size - 1,
                                        (mousse::size - 1) * mousse::size + i}) {
                    const auto pixel = pixels[index];
                    const int g = (pixel >> 5) & 63;
                    const bool pink = (pixel >> 11) >= 18 && g < 2 * (pixel >> 11) - 6 && g < 2 * (pixel & 31) - 3;
                    if (green(pixel) || pink) {
                        throw std::runtime_error(std::string("Cactus clipped in ") + name);
                    }
                }
            }
        });
        for (unsigned mood = 0; mood <= static_cast<unsigned>(Mood::hum); ++mood) {
            for (int tilt : {-100, 0, 100}) {
                View v;
                v.growth = growth;
                v.mood = static_cast<Mood>(mood);
                v.mood_age = 300;
                v.tilt_x = tilt;
                v.tilt_y = -tilt;
                const auto& pixels = cactus.draw(v, 18);
                unsigned inside = 0, outside = 0;
                for (int i = 0; i < mousse::size * mousse::size; ++i) {
                    if (pixels[i] != face_ink) continue;
                    if (mousse::cactus::cactus_contains(v, 18, {i % mousse::size, i / mousse::size})) ++inside;
                    else ++outside;
                }
                if (inside < 12 || outside > 2) {
                    throw std::runtime_error("Face left the cactus at stage " + std::to_string(stage) +
                                             ", mood " + std::to_string(mood) + ", tilt " + std::to_string(tilt));
                }
            }
        }
    }
}

void check_rendered_growth() {
    Cactus cactus;
    constexpr int target[] = {25, 33, 38, 39, 41};
    int previous_height = 0;
    for (unsigned stage = 0; stage < mousse::cactus::growth_stages; ++stage) {
        View v;
        v.growth = static_cast<Growth>(stage);
        const auto& frame = cactus.draw(v, 0);
        int top = 80, bottom = 0, left = 80, right = 0;
        for (int y = 0; y < 80; ++y) {
            for (int x = 0; x < 80; ++x) {
                if (!green(frame[y * 80 + x])) continue;
                top = std::min(top, y);
                bottom = std::max(bottom, y);
                left = std::min(left, x);
                right = std::max(right, x);
            }
        }
        const int height = bottom - top + 1;
        expect(height > previous_height && std::abs(height - target[stage]) <= 2,
               "Rendered cactus heights must grow through 25, 33, 38 and 39 pixels");
        if (stage == 0) expect(std::abs(height - (right - left + 1)) <= 5, "Sprout silhouette is not round");
        previous_height = height;
        auto record = fixture();
        record.growth = v.growth;
        Driver player(record);
        player.stroke({40, top - 10});
        expect(player.view().mood != Mood::stroke, "Caress did not follow the growing top");
        player.stroke({40, top + 2});
        expect(player.view().mood == Mood::stroke, "No caress near the rendered top");
        Driver off_body(record);
        // Touches count up to 7 pixels around the plant, the width of a child's fingertip.
        off_body.stroke({40, bottom + 9});
        off_body.stroke({left - 10, top + 6});
        expect(off_body.view().mood == Mood::neutral, "Caress outside the rendered plant counted");
    }
}

void check_companion_art() {
    Cactus cactus;
    View v;
    v.growth = Growth::blossom;
    const auto flower_x = [&] {
        const auto tip = mousse::cactus::play_targets(v, 0).flower;
        const auto& pixels = cactus.draw(v, 0);
        // A lit mesh has different RGB565 shades as it rotates. The golden
        // centre must stay under the finger throughout the movement.
        unsigned gold = 0;
        for (int y = tip.y - 2; y <= tip.y + 2; ++y) {
            for (int x = tip.x - 2; x <= tip.x + 2; ++x) {
                const auto color = pixels[y * 80 + x];
                gold += (color >> 11) >= 23 && ((color >> 5) & 63) >= 36 && (color & 31) < 20;
            }
        }
        expect(gold >= 3, "Flower tap missed the pollen");
        return tip.x;
    };
    const int rest = flower_x();
    v.mood = Mood::blow;
    v.mood_age = 500;
    expect(flower_x() >= rest + 6, "Blowing must bend the whole cactus");
    v.mood_age = 1000;
    expect(flower_x() == rest, "Cactus did not settle after the gust");
    v.hat = true;
    expect(flower_x() > rest, "The party hat covered the flower");

    for (auto stage : {Growth::sprout, Growth::branch, Growth::blossom, Growth::bouquet, Growth::fruit}) {
        for (int tilt : {-100, 0, 100}) {
            v = {};
            v.growth = stage;
            v.hat = true;
            v.tilt_x = tilt;
            v.tilt_y = -100;
            v.mood = Mood::reunion;
            v.mood_age = 300;
            const auto& jump = cactus.draw(v, 17);
            expect(std::all_of(jump.begin(), jump.begin() + 80, [&](auto p) { return p == jump[0]; }),
                   "Hat left the frame during a jump");
            v.mood = Mood::blow;
            v.mood_age = 850;
            v.trick = Trick::slipped_hat;
            v.trick_age = 850;
            const auto tap = mousse::cactus::play_targets(v, 17).hat;
            const auto& slipped = cactus.draw(v, 17);
            expect(tap.x >= 3 && tap.y >= 3 && tap.x < 77 && tap.y < 77, "Slipped hat is unreachable");
            int felt = 0;
            for (int y = tap.y - 3; y <= tap.y + 3; ++y) {
                for (int x = tap.x - 3; x <= tap.x + 3; ++x) {
                    const auto p = slipped[y * 80 + x];
                    felt += (p >> 11) >= 20 && ((p >> 5) & 63) < 30;
                }
            }
            expect(felt >= 8, "Slipped hat left its touch target");
        }
    }

    v = {};
    v.mood = Mood::eat;
    v.mood_age = 100;
    const Frame bite = cactus.draw(v, 0);
    const auto berry_pixels = [](const Frame& pixels, int y0, int y1) {
        unsigned count = 0;
        for (int y = y0; y < y1; ++y) {
            for (int x = 33; x <= 47; ++x) {
                const auto c = pixels[y * 80 + x];
                count += (c >> 11) >= 19 && ((c >> 5) & 63) < 23 && (c & 31) >= 9;
            }
        }
        return count;
    };
    expect(berry_pixels(bite, 41, 58) >= 10, "No berry on its way to the mouth");
    v.mood_age = 250;
    const auto& last_bite = cactus.draw(v, 0);
    expect(berry_pixels(last_bite, 30, 45) > 3 && !berry_pixels(last_bite, 49, 58),
           "Berry did not reach the mouth");
    v.mood_age = 500;
    const auto& crumbs = cactus.draw(v, 0);
    expect(std::count(crumbs.begin(), crumbs.end(), 0xc30c) == 3, "Missing berry crumbs");

    for (unsigned i = 0; i < static_cast<unsigned>(Item::none); ++i) {
        v = {};
        v.bag_item = static_cast<Item>(i);
        v.knows_balloon = v.packed_balloon = true;
        const Frame front = cactus.draw(v, 0);
        v.bag_age = bag_turn_frames / 4;
        const auto& turned = cactus.draw(v, 0);
        const auto label = front.begin() + 63 * 80;
        expect(std::count(label, front.end(), 0x29a8) > 40, "Missing bag label");
        expect(std::equal(label, front.end(), turned.begin() + 63 * 80), "Bag label moved with the model");
        expect(!std::equal(front.begin(), label, turned.begin()), "Bag model did not turn");
    }
}

void check_marble_art() {
    Cactus cactus;
    View v;
    v.growth = Growth::branch;
    v.game = Game::marble;
    v.piece = {62, 70};
    const Frame right = cactus.draw(v, 0);
    v.step = 1;
    const auto& left = cactus.draw(v, 0);
    expect(std::equal(right.begin(), right.begin() + 64 * 80, left.begin()), "Marble target overlaps the pot wall");
    const auto at = [](const Frame& frame, int dx) {
        return frame[marble_goal.y * 80 + marble_goal.x + dx];
    };
    expect(at(right, 9) == at(left, -9) && at(right, 9) != at(left, 9) && at(left, -9) != at(right, -9),
           "Marble target stayed on the same side");
    v.piece = {40, 62};
    const Frame behind = cactus.draw(v, 0);
    v.piece = {40, 72};
    const Frame in_front = cactus.draw(v, 0);
    for (int y = 60; y <= 64; ++y) {
        for (int x = 38; x <= 42; ++x) {
            expect(behind[y * 80 + x] == in_front[y * 80 + x], "Marble showed through the pot");
        }
    }
    const auto centre = in_front[72 * 80 + 40];
    expect((centre & 31) > (centre >> 11), "Rolling marble missed the catch zone");
}

void check_scarf_art() {
    Cactus cactus;
    View v;
    v.growth = Growth::blossom;
    const auto bare = cactus.draw(v, 0);
    v.scarf = true;
    expect(bare != cactus.draw(v, 0), "Scarf invisible");
}

void write_scene(Cactus& cactus, const char* name, const View& view, unsigned tick) {
    const auto& frame = cactus.draw(view, tick);
    std::array<uint8_t, mousse::size * 2> row{};
    for (int y = 0; y < mousse::size; ++y) {
        for (int x = 0; x < mousse::size; ++x) {
            const auto color = frame[y * mousse::size + x];
            row[x * 2] = static_cast<uint8_t>(color);
            row[x * 2 + 1] = static_cast<uint8_t>(color >> 8);
        }
        expect(std::fwrite(row.data(), 1, row.size(), stdout) == row.size(), "Cannot write RGB565 scene");
    }
    std::fprintf(stderr, "%s\n", name);
}

void check_dst() {
    for (const int shift : {3600, -3600}) {
        // Only 30 real seconds elapse across the gap or repeated hour.
        const auto start = date + (shift > 0 ? 2 : 3)*hour - 15;
        auto record = fixture();
        record.clock.observed_at = 10*day + start % day;
        record.day_phase = 0;
        record.cakes = 0;
        record.last_morning = morning_at(record.clock.observed_at, record.day_phase);
        record.clock.needs_at.fill(record.clock.observed_at + day);
        const auto saved = Driver::anchored(record, start);
        const Clock after{30'000, start + 30 + shift, 0, shift};
        Session wake(after, saved);
        Session live({0, start}, saved);
        live.update(after, {});
        for (auto* session : {&live, &wake}) {
            const auto& d = session->state();
            expect(!session->view().sun && d.clock.observed_at == record.clock.observed_at + 30 &&
                   d.clock.last_system_at == *after.local && d.cakes == 0 &&
                   d.visit_days == record.visit_days, "DST changed age, refills or care");
            expect((d.clock.observed_at + d.day_phase) % day == *after.local % day,
                   "Morning did not follow local time");
            Session again({0, *after.local + 1}, session->save());
            expect(again.state().clock.observed_at == record.clock.observed_at + 31,
                   "Offset jump counted twice");
        }
    }
}

void check_ble_sync() {
    Senses parent;
    parent.companion = parent.synchronize = true;
    World fresh(Clock{0,{}});
    const auto response = fresh.update({20,afternoon},parent);
    expect(response.save && fresh.dashboard().first_cuddle && fresh.dashboard().age_days == 0,
           "Pairing must not skip the first cuddle");
    expect(World::saved_local(fresh.save()) == afternoon, "OTA lost the synchronized clock");
    const auto first = decode(fresh.save());
    expect(first && !first->approximate && first->clock.last_system_at == afternoon,
           "BLE must replace the sun picker with a precise clock");
    auto record = fixture();
    record.visit_days = 3;
    const auto save = Driver::anchored(record, afternoon);
    World w({0,afternoon},save);
    const auto before = w.dashboard();
    w.update({20,afternoon + 30*day},parent);
    w.update({40,afternoon - hour},parent);
    const auto after = decode(w.save());
    expect(after && after->clock.observed_at == record.clock.observed_at &&
           after->clock.last_system_at == afternoon-hour && w.dashboard().care_days == before.care_days,
           "Corrections must neither age the pet nor grant care");
    w.update({60,afternoon-hour+1},{});
    expect(decode(w.save())->clock.observed_at == record.clock.observed_at+1,
           "Game clock should continue after synchronizing");
}

} // namespace

touig::Save practice_visits(const touig::Save& initial, int64_t& local) {
    auto saved = initial;
    Driver start(local, saved);
    if (start.view().arrival == Arrival::star) {
        start.meet();
        start.hold(hello_ms);
        saved = start.play->save();
    }
    for (unsigned i = 0; i < 180; ++i) {
        local += day;
        Driver visit(local, saved);
        const auto& state = visit.state();
        const auto stage = static_cast<unsigned>(state.growth);
        if (state.growth_pending || stage == std::size(milestones) ||
            (state.clock.observed_at - state.clock.born_at >= milestones[stage].age &&
             state.visit_days + 1u >= milestones[stage].days)) return saved;
        visit.hold(3100);
        visit.stroke();
        visit.rest();
        saved = visit.play->save();
    }
    throw std::runtime_error("Progression bloquée pendant l’essai");
}

void touig_seasons() {
    for (int step : {1, 3, 4, 7}) {
        Save saved;
        std::array<int, 4> reached{};
        int days = 0, picked = -1;
        Growth previous = Growth::sprout;
        for (int i = 0; i <= 180; i += step) {
            Driver visit(afternoon + i * day, saved);
            visit.meet();
            visit.hold(3100);
            if (visit.view().moment == Moment::hunger) roll_berry(visit);
            else if (visit.view().moment == Moment::thirst) {
                visit.tap(thought_center);
                visit.tap({40, 35});
                Senses tilt; tilt.tilt_x = 40;
                visit.hold(800, tilt);
                visit.step();
            } else visit.stroke();
            visit.hold(1800);
            expect(visit.state().visit_days == ++days, "Accelerated visit lost a care day");
            if (previous != visit.view().growth) {
                const auto k = static_cast<unsigned>(previous);
                expect(k < reached.size() && static_cast<unsigned>(visit.view().growth) == k + 1,
                       "Skipped a growth stage");
                const auto& state = visit.state();
                expect(state.invitation_cursor < state.invitations.size() &&
                       games[static_cast<unsigned>(state.invitations[state.invitation_cursor])].stage == state.growth,
                       "New game missing at growth");
                reached[k] = i;
                previous = visit.view().growth;
            }
            if (visit.view().giving) {
                visit.tap(fruit_hand);
                if (picked < 0) picked = i;
                expect(visit.view().flower && !visit.view().giving, "Fruit didn't open");
            }
            visit.rest();
            saved = visit.play->save();
            expect(World::readable(saved), "Invalid save in the six-month simulation");
        }
        const int expected[][4] = {{14,42,90,150}, {15,42,90,150}, {16,44,92,152}, {21,63,105,161}};
        const int row = step == 1 ? 0 : step == 3 ? 1 : step == 4 ? 2 : 3;
        expect(std::equal(reached.begin(), reached.end(), expected[row]), "Growth calendar mismatch");
        expect(picked == reached.back()+2*step, "First fruit was not available on the third care date");
        std::printf("Tous les %d j • %d visites • branche J+%d • fleur J+%d • bouquet J+%d • fruit J+%d • offert J+%d\n",
                    step, days, reached[0], reached[1], reached[2], reached[3], picked);
    }
}

void check_touig() {
    // Exercise the same cold start as --life before any draw initializes Jet.
    check_life();
    check_ble_sync();
    check_dst();
    check_arrival();
    check_care_cycle();
    touig_seasons();
    check_rendered_growth();
    check_activity_neutral();
    check_activity_rocking();
    check_blanket_rocking();
    check_companion_art();
    check_marble_art();
    check_scarf_art();
    check_marble_pace();
    check_gestures();
    check_games();
    check_play_progression();
    check_new_games();
    check_bag_carousel();
    check_items();
    check_shared_days();
    check_balloon();
    check_wardrobe();
    check_rituals();
    check_companion();
    check_time_and_saves();
    check_growth_and_surprises();
    check_sound();
    check_buffer_alignment();
    check_framing();
    touig::World real_world({0, afternoon});
    const Frame awake = real_world.draw();
    const auto before_alert = real_world.save();
    const Frame low = real_world.draw(true);
    int dots = 0;
    for (int i = 0; i < int(low.size()); ++i) {
        if (awake[i] == low[i]) continue;
        ++dots;
        const int x = i % mousse::size, y = i / mousse::size;
        expect(x >= 3 && x <= 7 && y >= 3 && y <= 7, "Low battery changed the scene");
    }
    expect(dots == 21 && real_world.draw() == awake && real_world.save() == before_alert,
           "Low battery should only overlay a red dot");
    Cactus screen;
    View hidden;
    hidden.hidden = true;
    expect(screen.draw(hidden, 0, true) == Frame{}, "Battery lit a hidden screen");
    Senses buttons; buttons.bag = true;
    expect(real_world.update({20, afternoon}, buttons).redraw && real_world.draw() != awake &&
           World::readable(real_world.save()), "World adapter failed to render or save the bag");
    std::puts("Mousse vérifié : gestes, jeux, sac, visites, surprises, croissance, horloges, sauvegardes et sons.");
}

void touig_life() {
    constexpr const char* labels[] = {"1 visite/jour à 18 h", "3 visites/jour", "1 visite tous les 3 jours",
                                      "Coucher chaque soir", "Retour après 30 jours",
                                      "1 visite/semaine sur 91 jours", "1 visite tous les 4 jours sur 91 jours"};
    for (unsigned i = 0; i < std::size(labels); ++i) {
        const auto run = life(static_cast<Profile>(i));
        std::printf("%s | besoins %u, invitations %u, surprises %u, calmes %u, histoires %u | %s\n",
                    labels[i], run.needs, run.invitations, run.surprises, run.calm, run.stories, run.sequence.c_str());
    }
}

void touig_scenes() {
    Cactus cactus;
    View base;
    base.growth = Growth::branch;
    const auto draw = [&](const char* name, const View& v, unsigned frame = 17) { write_scene(cactus, name, v, frame); };
    for (unsigned i = 0; i < std::size(names); ++i) {
        auto v = base;
        v.moment = static_cast<Moment>(i);
        v.scene_age = 4'200;
        if (v.moment == Moment::story) continue;
        if (is_invitation(v.moment)) v.growth = games[static_cast<unsigned>(offered(v.moment))].stage;
        if (v.moment == Moment::rainwatch) v.weather = Weather::rain;
        if (v.moment == Moment::hiccup) v.mood = Mood::hiccup;
        draw(names[i], v);
    }
    {
        auto v = base;
        v.game = Game::marble; v.piece = {60, 72};
        draw("bille lancée", v);
        v.step = 1; v.piece = {28, 72}; v.tilt_x = 27;
        draw("bille renvoyée", v);
        v = base; v.game = Game::statues;
        v.step = 1; v.scene_age = 1'700;
        draw("statues, yeux fermés", v);
        v.phase = 2; v.mood = Mood::laugh; v.step = 3;
        draw("statues, pris en mouvement", v);
        v = base; v.game = Game::bubbles;
        draw("bulles, flacon", v);
        v.bubble_mask = 15;
        for (unsigned i = 0; i < v.bubbles.size(); ++i) v.bubbles[i] = bubble_position(i, 900 - i * 110);
        draw("bulles, étoile", v);
    }
    for (unsigned i = 0; i < std::size(items); ++i) {
        auto v = base;
        v.bag_item = static_cast<Item>(i);
        const auto slot = std::find(bag_order.begin(), bag_order.end(), v.bag_item) - bag_order.begin();
        v.bag_above = bag_order[(slot + bag_order.size() - 1) % bag_order.size()];
        v.bag_below = bag_order[(slot + 1) % bag_order.size()];
        v.knows_balloon = v.packed_balloon = true;
        draw((std::string("sac, ") + items[i]).c_str(), v);
        v.bag_item = Item::none;
        v.item = static_cast<Item>(i);
        switch (v.item) {
            case Item::water: v.phase = 5; v.wet = true; v.tilt_x = -43; v.mood = Mood::laugh; break;
            case Item::berry: v.piece = {21, 65}; break;
            case Item::cake: v.phase = 1; v.scene_age = 1000; v.cream = true; v.tilt_x = -25; break;
            case Item::bubbles: v.game = Game::bubbles; v.bubble_mask = 8; v.bubbles[3] = {23, 49}; break;
            case Item::marble: v.game = Game::marble; v.step = 1; v.piece = {18, 68}; break;
            case Item::blanket: v.blanket = true; v.asleep = true; v.light = Light::evening; break;
            case Item::hat: v.hat = true; break;
            case Item::glasses: v.glasses = true; break;
            case Item::beanie: v.beanie = true; break;
            case Item::scarf: v.scarf = true; break;
            case Item::balloon: v.balloon_left = balloon_lifetime; break;
            case Item::lantern: v.lantern = true; v.light = Light::night; break;
            case Item::patch: v.patch = true; break;
            case Item::statues: v.game = Game::statues; break;
            case Item::melody: v.game = Game::melody; v.growth = Growth::blossom; v.phase = 1; v.note = 0; v.scene_age = 300; break;
            case Item::ladybug: v.game = Game::ladybug; v.growth = Growth::bouquet; v.lane = 2; break;
            case Item::harvest: v.game = Game::harvest; v.growth = Growth::fruit; v.piece = {60, 33}; v.lane = 2; break;
            case Item::none: break;
        }
        draw((std::string("en usage, ") + items[i]).c_str(), v);
    }
    {
        auto v = base;
        v.weather = Weather::rain; v.boat = true; draw("bateau", v);
        v = base; v.growth = Growth::fruit; v.ripeness = 1; draw("fruit vert", v);
        v.ripeness = 2; draw("fruit doré", v);
        v.ripeness = 3; v.giving = v.waving = true; draw("fruit tendu", v);
        v.ripeness = 0; v.giving = v.waving = false; v.flower = v.hearts = true;
        v.mood = Mood::cheer; v.mood_age = v.harvest_ms = 480; draw("fruit offert", v);
        v = base; v.bag_item = Item::balloon; v.bag_above = Item::cake; v.bag_below = Item::bubbles;
        draw("mystère", v);
        v.knows_balloon = v.packed_balloon = true; draw("ballon en réserve", v);
        v.packed_balloon = false; draw("ballon vide", v);
        v.bag_item = Item::cake; v.bag_above = Item::berry; v.bag_below = Item::balloon;
        v.cakes = 2; draw("deux parts", v);
        v.bag_item = Item::beanie; v.beanie = true; v.bag_below = Item::glasses; v.bag_above = Item::patch;
        draw("porté", v);
        v = base; v.light = Light::morning; draw("matin", v);
        v.light = Light::evening; draw("soir", v);
        v.light = Light::night; draw("nuit", v);
        v.light = Light::noon; v.weather = Weather::rain; draw("temps de pluie", v);
        v.weather = Weather::snow; draw("temps de neige", v);
        v = base; v.bag_item = Item::cake; v.cakes = false; draw("gâteau en recharge", v);
        v = base; v.item = Item::cake; draw("bougie allumée", v);
        v = base; v.flower = true; draw("fleur de la graine", v);
        v = base; v.moment = Moment::visitor; v.visitor_kind = 1; draw("visite de l’escargot", v);
        v.visitor_kind = 2; v.visitor_loop = true; v.scene_age = 1'150; draw("tour de la coccinelle", v);
        v = base; v.mood = Mood::goodbye; draw("au revoir", v);
        v = base; v.mood = Mood::reunion; v.hearts = true; v.mood_age = 300; draw("retrouvailles", v);
        v = base; v.sun = true; v.sun_slot = 2; v.sun_progress = 1'350; draw("placer le soleil", v);
        v = base; v.mute_banner = v.muted = true; draw("bandeau muet", v);
    }
    constexpr const char* stages[] = {"pousse", "première branche", "première fleur", "bouquet", "fruit"};
    for (unsigned i = 0; i < std::size(stages); ++i) {
        stage_scenes(static_cast<Growth>(i), [&](const char* name, const View& v, unsigned frame) {
            write_scene(cactus, (std::string(stages[i]) + ", " + name).c_str(), v, frame);
        });
    }
    auto v = base;
    v.item = Item::water; v.phase = 4; v.mood = Mood::drink; draw("à la paille", v);
    v = base; v.mood = Mood::stroke; v.heart_burst = 7; draw("plein de cœurs", v);
    v = base; v.mood = Mood::dance; v.star_burst_ms = 430; draw("plein d’étoiles", v);
    v = base; v.mood = Mood::cheer; v.waving = true; draw("tape m’en cinq", v, 12);
    for (const auto growth : {Growth::blossom, Growth::bouquet}) {
        auto r = fixture();
        r.growth = growth;
        Driver d(r);
        d.tap(mousse::cactus::play_targets(d.view(), d.play->frame()).flower);
        d.hold(1'900);
        draw(growth == Growth::blossom ? "une luciole" : "trois lucioles", d.view(), d.play->frame());
    }
    v = base; v.growth = Growth::bouquet; v.asleep = v.blanket = true; v.light = Light::night;
    draw("bonne nuit", v);
    v = base; v.growth = Growth::sprout; v.moment = Moment::cuddle; draw("premier câlin", v);
    v = base; v.bag_item = Item::balloon; v.hint = true; draw("indice bulle", v);
    v.bag_item = Item::cake; v.cakes = 0; draw("indice matin", v);
    v = base; v.growth = Growth::sprout; v.light = Light::morning; v.beanie = true;
    v.balloon_left = balloon_lifetime; draw("matin bonnet", v);
    v = base; v.balloon_left = balloon_lifetime; v.balloon_lift_ms = 620; draw("envol", v);
    v.balloon_lift_ms = 1000; v.balloon_bop_ms = 170; v.mood = Mood::laugh; draw("rebond", v);
    v.balloon_left = hour; v.light = Light::evening; v.balloon_bop_ms = 1000; draw("dégonflé", v);
    v = base; v.growth = Growth::bouquet; v.hat = v.glasses = v.scarf = true; draw("habillé", v);
    v = base; v.trick = Trick::boat; v.weather = Weather::rain; v.trick_age = 1200;
    v.tilt_x = -45; draw("navigation", v);
    v = base; v.trick = Trick::tickled; v.mood = Mood::laugh; draw("chatouillé", v);
    v.trick = Trick::hiding; v.side = -1; draw("caché", v);
    v.trick = Trick::pop; v.side = 1; v.trick_age = 270; draw("retrouvé", v);

    // Drive the new games through real input and timing for the illustrated guide.
    Driver song(fixture(Moment::melody));
    launch(song, Game::melody);
    song.hold(1000);
    draw("première note", song.view(), song.play->frame());
    song.hold(870);
    draw("deuxième note", song.view(), song.play->frame());
    song.hold(680);
    draw("à toi de jouer", song.view(), song.play->frame());
    Driver pots(fixture(Moment::ladybug));
    launch(pots, Game::ladybug);
    pots.hold(600);
    draw("trouve la coccinelle", pots.view(), pots.play->frame());
    pots.hold(1800);
    draw("mélange des pots", pots.view(), pots.play->frame());
    pots.hold(1800);
    draw("choisis un pot", pots.view(), pots.play->frame());
    pots.tap({lane_x(pots.view().lane), 66});
    pots.hold(320);
    draw("coccinelle retrouvée", pots.view(), pots.play->frame());
    Driver basket(fixture(Moment::harvest));
    launch(basket, Game::harvest);
    basket.hold(720);
    draw("le bon compte", basket.view(), basket.play->frame());
    Senses lean;
    lean.tilt_x = basket.view().lane ? 24 : -24;
    basket.hold(1680,lean);
    draw("sous la baie", basket.view(), basket.play->frame());
    basket.hold(360, lean);
    basket.hold(990);
    expect(basket.view().step == 1, "Illustrated catch missed the berry");
    draw("première baie", basket.view(), basket.play->frame());

    Driver birth(date + 10 * hour);
    const auto capture = [&](unsigned elapsed, const char* name) {
        birth.hold(elapsed);
        draw(name, birth.view(), birth.play->frame());
    };
    capture(180, "un pot sous les étoiles");
    capture(1020, "une étoile filante");
    capture(620, "dans le pot");
    capture(420, "poussière dorée");
    capture(480, "deux petits yeux");
    capture(980, "touche");
    birth.tap({40,42});
    capture(60, "une pousse");
    capture(260, "premier bond");
    capture(460, "bonjour");
    capture(920, "Mousse");
    capture(1800, "un câlin");
    birth.stroke();
    capture(540, "les bulles");

}
