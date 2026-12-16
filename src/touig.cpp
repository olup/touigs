#include "touig_model.hpp"
#include "../sim/jet/cactus.hpp"

#include <algorithm>
#include <cstdlib>

namespace touig::detail {
namespace {

constexpr Seconds new_moment_after = 3 * hour;
constexpr Tick idle_time = 60'000;

Tick thought_age(const Record& data) {
    // At a visit the greeting runs first. After a cuddle, play is offered immediately.
    const auto visit = data.tick - data.greeting;
    return visit > hello_ms ? std::min(data.tick - data.moment_started, visit - hello_ms) : 0;
}

bool hit(Point p, Point center, int half_width, int half_height) {
    return std::abs(p.x - center.x) <= half_width && std::abs(p.y - center.y) <= half_height;
}

std::optional<Seconds> known(Clock now) {
    return now.local && *now.local >= 0 ? now.local : std::nullopt;
}

Seconds deadline(Seconds time, Seconds delay) {
    return time + std::min(delay, INT64_MAX - time);
}

template <typename Array, typename Random>
void shuffle(Array& array, Random random) {
    for (size_t n = array.size(); n > 1; --n) {
        std::swap(array[n - 1], array[random() % n]);
    }
}

unsigned month_of(Seconds date) {
    // Repeating Gregorian 400-year cycle, shifted so March starts the year.
    const auto cycle = static_cast<unsigned>((date % 146'097 + 719'468) % 146'097);
    const auto year = (cycle - cycle / 1'460 + cycle / 36'524 - cycle / 146'096) / 365;
    const auto doy = cycle - (365 * year + year / 4 - year / 100);
    const auto month = (5 * doy + 2) / 153;
    return month < 10 ? month + 3 : month - 9;
}

bool collected(const Record& data, Memory memory) {
    return std::find(data.memories.begin(), data.memories.begin() + data.memory_count, memory) !=
           data.memories.begin() + data.memory_count;
}

bool due(uint8_t& countdown, uint8_t period) {
    if (countdown) {
        --countdown;
        return false;
    }
    countdown = period - 1;
    return true;
}

} // namespace

void Chain::add(Tick now) {
    constexpr unsigned gain = 1'000;
    constexpr unsigned threshold = 2'250;
    const unsigned decay = static_cast<unsigned>(std::min<Tick>(charge, now - last));
    charge = charge - decay + gain;
    last = now;
    if (charge >= threshold) {
        burst = now;
        charge = 0;
    }
}

Session::Session(Clock now, const Save& saved) : ms_(now.ms), local_(known(now)) {
    const auto restored = decode(saved);
    if (!saved.empty() && restored) {
        data_ = *restored;
        if (local_ && now.offset_change) {
            shift_clock(now.offset_change);
            startup_save_ = true;
        }
    } else {
        data_.clock.needs_at = {3 * day, 4 * day, 30 * hour};
        data_.clock.last_system_at = local_.value_or(0);
        data_.day_phase = local_.value_or(0) % day;
        data_.last_morning = data_.day_phase >= 6 * hour ? 0 : -1;
        const auto date = static_cast<uint64_t>(local_.value_or(0));
        data_.rng ^= static_cast<uint32_t>(date) ^ static_cast<uint32_t>(date >> 32) ^ now.ms;
        if (!data_.rng) data_.rng = 0x7be849d3;
        data_.favorite = random() % tasted.size();
        data_.disliked = (data_.favorite + 1 + random() % (tasted.size() - 1)) % tasted.size();
        data_.first_cuddle = true;
        data_.surprise_in = random() % 5;
        data_.calm_in = random() % 3;
    }
    placing_sun_ = !local_;
    if (placing_sun_) {
        data_.last_input = tick();
        if (data_.local_day < now.build_day) {
            data_.local_day = now.build_day;
            data_.has_date = 0;
        }
    }
    Seconds absence = 0;
    if (local_) {
        if (data_.first_cuddle) data_.clock.last_system_at = *local_;
        startup_save_ |= mousse::cactus::advance_clock(*local_, data_.clock.last_system_at, data_.clock.observed_at);
        weather(*local_);
        refill();
        absence = time() - data_.last_visit;
    }
    if (data_.first_cuddle) {
        data_.visit_started = data_.last_input = tick();
    } else if (!placing_sun_) {
        if (!awake() && time() >= data_.wake_at) {
            data_.clock.asleep = false;
            data_.blanket = 0;
            data_.ended = 1;
        }
        if (!data_.visit || data_.ended || absence >= new_moment_after) {
            begin_visit(absence);
        } else {
            data_.last_input = tick();
            data_.goodbye_at = 0;
        }
    }
}

uint32_t Session::random() {
    auto n = data_.rng;
    n ^= n << 13;
    n ^= n >> 17;
    n ^= n << 5;
    return data_.rng = n;
}

void Session::weather(Seconds local) {
    const auto date = local / day;
    if (data_.has_date && date == data_.local_day) return;
    data_.local_day = date;
    data_.has_date = 1;
    data_.season = *mousse::cactus::season_of_month(month_of(date));
    data_.weather = mousse::cactus::seasonal_weather(static_cast<unsigned>(date), data_.season);
}

Light Session::light() const {
    if (!local_) return Light::noon;
    const auto h = (*local_ % day) / hour;
    if (h < 6 || h >= 21) return Light::night;
    if (h < 12) return Light::morning;
    if (h < 19) return Light::noon;
    return Light::evening;
}

void Session::begin_visit(Seconds absence) {
    introducing_ = false;
    caresses_ = shakes_ = {};
    strokes_ = {};
    next_heart_ = 0;
    wave_at_.reset();
    fireflies_ = 0;
    performed_ = false;
    start_trick(Trick::none);
    scroll_ = {};
    data_.found_this_visit = false;
    data_.grew_this_visit = false;
    boat_played_ = false;
    care_at_.reset();
    ignore_need();
    hint_at_.reset();
    data_.visit = 1;
    data_.ended = 0;
    data_.visit_started = data_.last_input = data_.greeting = tick();
    data_.goodbye_at = 0;
    data_.bag_item = Item::none;
    data_.activity = {};
    data_.keepsake = data_.trace;
    data_.moment = Moment::free;
    if (time() - data_.energy_at >= new_moment_after) data_.energy = 3;
    react(absence > day ? Mood::reunion : absence >= new_moment_after ? Mood::smile : Mood::glance,
          absence > day && awake() ? Sound::peekaboo : Sound::none, absence > day && awake());
    const bool can_hide = awake() && data_.hide_visits == 2 && absence >= new_moment_after && !growth_due();
    // Reserve only the first reunion for a gift. Later visits can still offer
    // care and games, with the unclaimed fruit available in free play.
    const bool present = awake() && data_.offer_on_return;
    if (present) data_.offer_on_return = false;
    if (awake() && !data_.growth_pending && !present) choose_moment(can_hide);
    if (data_.greeting_wait) --data_.greeting_wait;
    else if (awake() && absence >= new_moment_after && !can_hide && !data_.growth_pending &&
             (is_calm(data_.moment) || data_.moment == Moment::free)) {
        for (auto g : data_.greetings) {
            if (g == Gesture::none || std::count(data_.greetings.begin(), data_.greetings.end(), g) < 3) continue;
            react(g == Gesture::stroke ? Mood::stroke : Mood::dance,
                  Sound::none, g == Gesture::stroke);
            data_.greeting_wait = 2;
            break;
        }
    }
    if (can_hide && !present && data_.moment == Moment::free) {
        response_.sound = Sound::none;
        start_trick(Trick::hiding, -1);
        data_.hide_visits = 0;
        performed_ = true;
        react(Mood::neutral);
    }
    data_.replay_at = 0;
    data_.last_visit = time();
    startup_save_ = true;
}

void Session::choose_moment(bool can_hide) {
    if (data_.has_moment && time() - data_.last_moment < new_moment_after) return;
    if (!data_.energy) return;
    auto& p = data_.clock;
    const bool hungry = p.request == Condition::hungry || p.needs_at[0] <= time();
    const bool thirsty = p.request == Condition::thirsty || p.needs_at[1] <= time();
    if (data_.first_cuddle) {
        data_.first_cuddle = false;
        data_.moment = Moment::cuddle;
    } else if ((hungry || thirsty) && !is_need(data_.previous) && p.quiet_until <= time()) {
        const bool water = thirsty && (!hungry || p.request == Condition::thirsty ||
                                       (p.request != Condition::hungry && p.needs_at[1] < p.needs_at[0]));
        if (data_.ignored[water] >= 2) {
            data_.moment = water ? Moment::sip : Moment::snack;
        } else {
            data_.moment = water ? Moment::thirst : Moment::hunger;
        }
    } else if (due(data_.surprise_in, 6)) {
        data_.moment = static_cast<Moment>(static_cast<unsigned>(Moment::hiccup) + random() % 3);
        if (data_.moment == Moment::visitor) {
            data_.visitor_kind = random() % 3;
            data_.visitor_at = 0;
        }
    } else if (can_hide) {
        // Keep the next invitation in the deck for another visit.
        data_.moment = Moment::free;
    } else if (!is_calm(data_.previous) && due(data_.calm_in, 4)) {
        if (light() == Light::evening || light() == Light::night) data_.moment = Moment::bedtime;
        else if (light() == Light::morning && today() > data_.last_visit_day) data_.moment = Moment::cuddle;
        else data_.moment = data_.weather == Weather::rain ? Moment::rainwatch
                      : static_cast<Moment>(static_cast<unsigned>(Moment::sunbathe) + random() % 3);
        if (data_.moment == Moment::rainwatch && data_.weather != Weather::rain) data_.moment = Moment::humming;
    } else {
        auto& deck = data_.invitations;
        auto& cursor = data_.invitation_cursor;
        if (cursor == deck.size()) {
            const auto last = deck.back();
            shuffle(deck, [&] { return random(); });
            // Keep locked games before the cursor. Bubbles are always available.
            cursor = 0;
            for (size_t i = 0; i < deck.size(); ++i)
                if (!unlocked(deck[i], data_.growth)) std::swap(deck[cursor++], deck[i]);
            if (cursor + 1u < deck.size() && deck[cursor] == last)
                std::swap(deck[cursor], deck[cursor + 1]);
        }
        data_.moment = games[static_cast<unsigned>(deck[cursor++])].invitation;
    }
    data_.previous = data_.moment;
    data_.has_moment = 1;
    data_.last_moment = time();
    data_.moment_started = tick();
    response_.save = true;
}

Seconds Session::today() const {
    // Relative local calendar. Untrusted system clock jumps never grant care.
    return time() / day + (time() % day + data_.day_phase) / day;
}

void Session::refill() {
    auto& old_refill = data_.clock.refill_at[0];
    if (old_refill) {
        if (old_refill > time()) return;
        data_.cakes = 1;
        data_.last_morning = morning_at(old_refill, data_.day_phase);
        old_refill = 0;
        response_.save = true;
    }
    const auto current = morning_at(time(), data_.day_phase);
    if (current <= data_.last_morning) return;
    data_.cakes = std::min<Seconds>(2, data_.cakes + current - data_.last_morning);
    data_.last_morning = current;
    response_.save = true;
}

void Session::ignore_need() {
    if (!is_need(data_.moment)) return;
    if (tick() - data_.greeting < 3000) return;
    auto& count = data_.ignored[data_.moment == Moment::thirst];
    if (count < 2) ++count;
    data_.moment = Moment::free;
    response_.save = true;
}

void Session::remember(Gesture g) {
    if (data_.gesture_day >= today()) return;
    data_.gesture_day = today();
    auto& recent = data_.greetings;
    std::rotate(recent.begin(), recent.begin() + 1, recent.end());
    recent.back() = g;
    response_.save = true;
}

void Session::visit_day() {
    const Seconds date = today();
    if (date > data_.last_visit_day) {
        data_.last_visit_day = date;
        care_at_ = tick();
        if (data_.visit_days < UINT16_MAX) ++data_.visit_days;
        if (data_.visit_days == beanie_days) data_.pending_gifts |= gift_bit(Item::beanie);
        if (data_.visit_days == 5 && !data_.legacy_glasses) data_.pending_gifts |= gift_bit(Item::glasses);
        const int crop = data_.harvested ? 7 : 3;
        if (data_.growth == Growth::fruit && data_.fruit_days < crop) {
            ++data_.fruit_days;
            if (data_.fruit_days == crop) {
                data_.offer_on_return = true;
                data_.moment = Moment::free;
            }
        }
        response_.save = true;
    }
    if (!data_.grew_this_visit && growth_due() && !data_.growth_pending) {
        data_.growth_pending = true;
        response_.save = true;
    }
}

bool Session::growth_due() const {
    const auto stage = static_cast<unsigned>(data_.growth);
    return stage < std::size(milestones) && time() - data_.clock.born_at >= milestones[stage].age &&
           data_.visit_days >= milestones[stage].days;
}

void Session::progress() {
    if (data_.flower_until && time() >= data_.flower_until) {
        data_.flower_until = 0;
        response_.save = true;
    }
    if (data_.seed_at && time() >= data_.seed_at) {
        data_.seed_at = 0;
        data_.flower = 1;
        response_.save = true;
    }
    if (awake() && !hidden_ && data_.growth_pending && tick() - data_.greeting >= 3'000 &&
        data_.activity.game == Game::none && data_.activity.item == Item::none && data_.bag_item == Item::none) {
        start_trick(Trick::none);
        data_.moment = Moment::free;
        const auto& goal = milestones[static_cast<unsigned>(data_.growth)];
        data_.growth = static_cast<Growth>(static_cast<unsigned>(data_.growth) + 1);
        data_.grew_this_visit = true;
        // Let Mousse introduce his new game at the next play invitation.
        auto& deck = data_.invitations;
        data_.invitation_cursor = deck.size();
        for (size_t i = deck.size(); i-- > 0;)
            if (games[static_cast<unsigned>(deck[i])].stage == data_.growth)
                std::swap(deck[i], deck[--data_.invitation_cursor]);
        data_.growth_pending = false;
        if (data_.growth == Growth::fruit) data_.fruit_days = 1;
        if (!(goal.gift == Item::scarf && collected(data_, Memory::scarf)) &&
            !(goal.gift == Item::lantern && collected(data_, Memory::lantern)))
            data_.pending_gifts |= gift_bit(goal.gift);
        react(Mood::growth, goal.sound, true);
        response_.save = true;
    }
}

void Session::satisfy(Condition need) {
    const bool hungry = need == Condition::hungry;
    data_.ignored[hungry ? 0 : 1] = 0;
    data_.clock.needs_at[hungry ? 0 : 1] = deadline(time(), hungry ? 3 * day : 4 * day);
    if (data_.moment == (hungry ? Moment::snack : Moment::sip)) data_.moment = Moment::free;
    if (data_.clock.request == need) data_.clock.request = Condition::well;
    if (data_.moment == (hungry ? Moment::hunger : Moment::thirst)) {
        data_.moment = Moment::free;
    }
    visit_day();
    response_.save = true;
}

void Session::react(Mood mood, Sound sound, bool hearts) {
    data_.mood = mood;
    data_.mood_at = tick();
    data_.hearts = hearts;
    if (!data_.mute && sound != Sound::none) response_.sound = sound;
    response_.redraw = true;
}

void Session::taste(Item item, Mood mood, Sound sound) {
    if (item == tasted[data_.disliked]) react(Mood::grimace, sound);
    else react(mood, sound, item == tasted[data_.favorite]);
}

bool Session::item_visible(Item item) const {
    if (!awake()) return item == Item::blanket;
    if (auto game = toy_game(item); game != Game::none) return unlocked(game, data_.growth);
    if (item == Item::hat) return data_.growth >= Growth::branch;
    if (item == Item::glasses) return data_.visit_days >= 5 || data_.legacy_glasses;
    if (item == Item::lantern) return data_.growth >= Growth::bouquet || collected(data_, Memory::lantern);
    if (item == Item::beanie) return data_.visit_days >= beanie_days;
    if (item == Item::scarf) return data_.growth >= Growth::blossom || collected(data_, Memory::scarf);
    return item != Item::none;
}

Item Session::adjacent(Item item, int direction) const {
    constexpr int count = bag_order.size();
    int slot = std::find(bag_order.begin(), bag_order.end(), item) - bag_order.begin();
    do {
        slot = (slot + direction + count) % count;
    } while (!item_visible(bag_order[slot]));
    return bag_order[slot];
}

int Session::bag_offset() const {
    if (scroll_.start || !scroll_.offset) return scroll_.offset;
    // Glide into place, then settle back from a two-pixel overshoot.
    const Tick age = tick() - scroll_.released;
    if (age >= 240) return 0;
    const int t = static_cast<int>(age);
    const int bounce = std::clamp(scroll_.offset / 6, -2, 2);
    if (t >= 150) return -bounce * (240 - t) / 90;
    return (scroll_.offset + bounce) * (150 - t) * (150 - t) / (150 * 150) - bounce;
}

void Session::move_bag(const Signals& input, std::optional<Point> finger) {
    if (input.press) {
        scroll_.can_select = std::abs(bag_offset()) <= 3 && hit(input.to, {40, bag_center}, 30, 20);
        scroll_.start = input.to;
        scroll_.offset = 0;
    }
    if (!scroll_.start) return;
    if (finger) {
        const int dx = std::abs(finger->x - scroll_.start->x);
        const int dy = finger->y - scroll_.start->y;
        // A short drag can spring back, but must never become a gift.
        if (std::max(dx, std::abs(dy)) >= 3) scroll_.can_select = false;
        scroll_.offset = awake() && std::abs(dy) >= std::max(3, dx)
            ? std::clamp(dy, -bag_pitch, bag_pitch) : 0;
        return;
    }
    scroll_.start.reset();
    scroll_.released = tick();
    if (!input.release) return;
    if (std::abs(scroll_.offset) >= 8) {
        const int direction = scroll_.offset < 0 ? 1 : -1;
        hint_at_.reset();
        data_.bag_item = adjacent(data_.bag_item, direction);
        scroll_.offset += direction * bag_pitch;
    } else if (input.tap && scroll_.can_select) {
        use(data_.bag_item);
    }
}

void Session::decline() {
    if (data_.activity.item == Item::blanket && awake()) data_.blanket = 0;
    data_.activity = {};
    response_.save = true;
}

void Session::center_activity() {
    start_trick(Trick::none);
    fireflies_ = 0;
    wave_at_.reset();
    gestures_.begin_activity();
    tilt_x_ = tilt_y_ = 0;
}

void Session::change_activity(Game game, bool rematch) {
    if (!unlocked(game, data_.growth)) return;
    drifting_active_ = false;
    data_.replay_at = 0;
    center_activity();
    data_.activity = {};
    auto& a = data_.activity;
    a.game = game;
    a.rematch = rematch;
    a.started = a.phase_at = tick();
    a.duration = game == Game::statues ? 1'500 + random() % 2'501 : 0;
    if (game == Game::marble) {
        a.x = marble_goal.x * marble_scale;
        a.y = marble_goal.y * marble_scale;
    } else if (game == Game::melody) {
        a.notes[0] = random() % 3;
        for (size_t i = 1; i < a.notes.size(); ++i)
            a.notes[i] = (a.notes[i - 1] + 1 + random() % 2) % 3;
    } else if (game == Game::ladybug) {
        a.lane = random() % 3;
        a.pair = a.lane == 1 ? random() % 2 : a.lane / 2;
    } else if (game == Game::harvest) {
        a.x = 40;
        a.lane = random() % 2 ? 0 : 2;
    }
    data_.bag_item = Item::none;
    if (!is_need(data_.moment)) data_.moment = Moment::free;
    if (data_.energy) --data_.energy;
    data_.energy_at = time();
    if (game == Game::marble) {
        data_.marble = 1;
        taste(Item::marble, Mood::smile, Sound::drop);
    } else if (game == Game::bubbles) {
        taste(Item::bubbles, Mood::smile, Sound::pop);
    } else {
        react(Mood::smile);
    }
    response_.save = true;
}

void Session::finish_game() {
    data_.knows_balloon = true;
    data_.replay_at = tick();
    if (data_.balloon_until > time()) balloon_bop_ = tick();
    else if (!data_.packed_balloon) {
        data_.packed_balloon = true;
        data_.pending_gifts |= gift_bit(Item::balloon);
    }
    data_.replay = data_.activity.game;
    if (data_.replay == Game::bubbles) {
        std::copy_n(data_.activity.bubbles.begin(), drifting_.size(), drifting_.begin());
        drifting_active_ = true;
    } else if (data_.replay == Game::marble) {
        start_trick(Trick::catch_marble);
    }
    visit_day();
    decline();
    react(Mood::cheer, Sound::cheer, true);
}

void Session::use(Item item) {
    if (!item_visible(item)) return;
    data_.pending_gifts &= ~gift_bit(item);
    if (awake()) data_.last_item = item;
    if ((item == Item::cake && !data_.cakes) || (item == Item::balloon && !data_.packed_balloon)) {
        if (item == Item::balloon && data_.balloon_until <= time() && hint_at_ && tick() - *hint_at_ < 3500) {
            hint_at_.reset();
            change_activity(Game::bubbles);
            return;
        }
        hint_at_ = tick();
        react(Mood::glance, Sound::drop);
        return;
    }
    hint_at_.reset();
    if (auto game = toy_game(item); game != Game::none) {
        change_activity(game);
        return;
    }
    center_activity();
    data_.bag_item = Item::none;
    if (item == Item::balloon) {
        data_.packed_balloon = false;
        data_.balloon_until = time() + balloon_lifetime;
        balloon_lift_ = tick();
        balloon_bop_.reset();
        react(Mood::cheer, Sound::cheer, true);
    } else if (item == Item::patch) {
        data_.patch = !data_.patch;
        if (data_.patch) patch_at_ = tick();
        else patch_at_.reset();
        react(data_.patch ? Mood::grimace : Mood::smile, Sound::pop);
    } else if (item == Item::lantern) {
        data_.lantern = !data_.lantern;
        react(Mood::smile, Sound::drop);
    } else if (item == Item::hat || item == Item::beanie || item == Item::glasses || item == Item::scarf) {
        if (item == Item::hat) {
            data_.clock.wearing_hat = !data_.clock.wearing_hat;
            data_.wearing_beanie = false;
        } else if (item == Item::beanie) {
            data_.wearing_beanie = !data_.wearing_beanie;
            data_.clock.wearing_hat = false;
        } else if (item == Item::glasses) {
            data_.wearing_glasses = !data_.wearing_glasses;
        } else {
            data_.wearing_scarf = !data_.wearing_scarf;
        }
        react(Mood::smile, Sound::cheer);
    } else if (item == Item::blanket && !awake()) {
        data_.blanket = 1;
        react(Mood::stroke);
    } else {
        data_.activity = {};
        auto& a = data_.activity;
        a.item = item;
        a.started = a.phase_at = tick();
        a.x = 14 * 256;
        a.y = 65 * 256;
        if (item == Item::blanket) data_.blanket = 1;
        react(Mood::glance);
    }
    response_.save = true;
}

void Session::game(const Signals& input, const Senses& s, unsigned dt) {
    auto& a = data_.activity;
    switch (a.game) {
        case Game::marble: {
            constexpr int launch_speed = 39;
            constexpr int max_speed = 46;
            constexpr unsigned help_after_ms = 6'000; // A miss counts as 3 s of struggle.
            const int elapsed = static_cast<int>(dt);
            const int side = marble_side(a.step);
            const int x = a.x - marble_goal.x * marble_scale;
            const int y = a.y - marble_goal.y * marble_scale;
            if (a.phase == 0) {
                a.vx = side * launch_speed;
                if (side * x >= 16 * marble_scale) a.phase = 1;
            } else {
                // After a while without success, only tilts that bring the marble back count.
                a.charge = static_cast<uint16_t>(std::min<unsigned>(a.charge + dt, help_after_ms));
                const bool help = a.charge >= help_after_ms;
                const int steer = help && input.x * side > 0 ? 0 : input.x;
                a.vx = std::clamp(a.vx + steer * elapsed / 300, -max_speed, max_speed);
                if (side * x <= marble_goal_half_width * marble_scale &&
                    std::abs(y) <= marble_goal_half_height * marble_scale) {
                    if (++a.step == 3) {
                        finish_game();
                        return;
                    }
                    visit_day();
                    a.phase = 0;
                    a.vx = -side * launch_speed;
                    a.vy = a.step == 1 ? 7 : -9;
                    react(Mood::smile, Sound::drop);
                    response_.save = true;
                }
            }
            a.vy = std::clamp(a.vy + input.y * elapsed / 180, -36, 36);
            a.y = std::clamp(a.y + a.vy * elapsed / 20, 61 * marble_scale, 75 * marble_scale);
            if ((a.y == 61 * marble_scale && a.vy < 0) || (a.y == 75 * marble_scale && a.vy > 0)) a.vy = 0;
            a.x += a.vx * elapsed / 20;
            const bool lost = a.x < 5 * marble_scale || a.x > 74 * marble_scale;
            if (lost && a.phase && a.charge >= help_after_ms && tick() - data_.last_input < 3'000) {
                // Help a child who keeps missing: the edge sends the marble back towards the goal.
                a.x = std::clamp(a.x, 5 * marble_scale, 74 * marble_scale);
                a.vx = -side * launch_speed;
                a.vy = (marble_goal.y * marble_scale - a.y) * launch_speed /
                       std::abs(a.x - marble_goal.x * marble_scale);
            } else if (lost || (a.phase && side * x < -10 * marble_scale)) {
                a.charge = static_cast<uint16_t>(std::min<unsigned>(a.charge + 3'000, help_after_ms));
                a.x = marble_goal.x * marble_scale;
                a.y = marble_goal.y * marble_scale;
                a.vy = 0;
                a.phase = 0;
            }
            break;
        }
        case Game::statues: {
            const auto age = tick() - a.phase_at;
            const bool moving = input.tilt_ready && (s.motion >= 12 || input.moving);
            if (age >= a.duration) {
                a.phase = a.phase == 0 ? 1 : 0;
                a.phase_at = tick();
                a.duration = a.phase == 0 ? 1'500 + random() % 2'501 : 1'500 + random() % 1'001;
                a.charge = 0;
                response_.save = true;
            } else if (a.phase == 0 && moving && s.motion < 50 && a.charge < 430) {
                a.charge = std::min<unsigned>(a.charge + dt, 430);
                if (a.charge == 430) {
                    visit_day();
                    if (++a.step >= statue_steps(a.rematch)) finish_game();
                    else response_.save = true;
                }
            } else if (a.phase == 1 && age >= 400 && moving) {
                a.phase = 2;
                react(Mood::laugh, Sound::laugh);
                response_.save = true;
            }
            break;
        }
        case Game::melody: melody(input); break;
        case Game::ladybug: ladybug(input); break;
        case Game::harvest: harvest(input); break;
        case Game::bubbles: {
            if (input.blow || (input.press && a.step == 0)) {
                if (a.step == 0) react(Mood::blow);
                if (a.step == 0 || (tick() >= a.bubbles.back().born && tick() - a.bubbles.back().born >= 3'700)) {
                    a.step = 1;
                    for (size_t i = 0; i < a.bubbles.size(); ++i) {
                        a.bubbles[i] = {tick() + i * 120, 0};
                    }
                    response_.save = true;
                }
            } else if (input.press && a.step) {
                for (int i = 3; i >= 0; --i) {
                    auto& bubble = a.bubbles[static_cast<size_t>(i)];
                    if (bubble.popped || bubble.born > tick() || tick() - bubble.born >= bubble_lifetime) continue;
                    const auto p = bubble_position(static_cast<unsigned>(i), tick() - bubble.born);
                    if (hit(input.to, p, i == 3 ? 10 : 7, i == 3 ? 10 : 7)) {
                        if (i == 3) finish_game();
                        else {
                            if (i == 1 && data_.growth >= Growth::blossom) sparkle_at_ = tick();
                            bubble.popped = 1;
                            visit_day();
                            react(Mood::smile, Sound::pop);
                            response_.save = true;
                        }
                        return;
                    }
                }
            }
            if (a.step && tick() >= a.bubbles.back().born + bubble_lifetime) a.step = 0;
            break;
        }
        case Game::none: break;
    }
}

void Session::object(const Signals& input, unsigned dt) {
    auto& a = data_.activity;
    const auto age = tick() - a.started;
    switch (a.item) {
        case Item::water: {
            if (!input.tilt_ready) break;
            const bool pours = std::abs(input.x) >= 24 || std::abs(input.y) >= 24;
            if (pours) {
                a.charge = std::min<unsigned>(a.charge + dt, 4'200);
                if (a.charge >= 600 && a.phase == 0) {
                    a.phase = 1;
                    satisfy(Condition::thirsty);
                    taste(Item::water, Mood::drink, Sound::drop);
                    data_.wet_until = deadline(time(), 6 * hour);
                    if (data_.moment == Moment::hiccup) {
                        visit_day();
                        data_.moment = Moment::free;
                    }
                } else if (a.charge >= 2'600 && a.phase == 1) {
                    a.phase = 2;
                    react(Mood::laugh, Sound::laugh);
                }
            } else if (a.phase) {
                if (a.phase == 2) start_trick(Trick::puddle);
                decline();
            }
            break;
        }
        case Item::berry:
            a.vx = std::clamp(a.vx + input.x * static_cast<int>(dt) / 20, -190, 190);
            if (std::abs(input.x) < 12) a.vx = a.vx * 9 / 10;
            a.x = std::clamp(a.x + a.vx * static_cast<int>(dt) / 20, 10 * 256, 69 * 256);
            if (std::abs(a.x / 256 - 40) <= 5) {
                satisfy(Condition::hungry);
                taste(Item::berry, Mood::eat, Sound::munch);
                if (++data_.berry_count == 3) {
                    data_.berry_count = 0;
                    data_.seed_at = deadline(time(), local_ ? day - *local_ % day : day);
                    data_.flower = 0;
                }
                decline();
            }
            break;
        case Item::cake:
            if (!a.phase && (input.blow || input.press)) {
                a.phase = 1;
                a.phase_at = tick();
                data_.cream = 1;
                if (data_.cakes) --data_.cakes;
                satisfy(Condition::hungry);
                taste(Item::cake, Mood::eat, Sound::munch);
            }
            if (a.phase && tick() - a.phase_at >= 20'000) decline();
            break;
        case Item::blanket:
            if (input.rocks >= 4) {
                visit_day();
                tuck();
            }
            break;
        default: break;
    }
    if (data_.activity.item != Item::none && age >= 45'000 && !(a.item == Item::cake && a.phase)) decline();
}

void Session::tuck() {
    if (!awake()) return;
    fireflies_ = 0;
    wave_at_.reset();
    caresses_ = shakes_ = {};
    strokes_ = {};
    sleep_stroke_.reset();
    const auto bedtime = light() == Light::night || light() == Light::evening;
    start_trick(Trick::none);
    data_.clock.asleep = true;
    data_.blanket = 1;
    data_.wake_at = deadline(time(), (bedtime ? 7 : 2) * hour);
    ignore_need();
    data_.moment = Moment::free;
    decline();
    react(Mood::yawn, Sound::lullaby);
    response_.save = true;
}

void Session::wake() {
    data_.clock.asleep = false;
    data_.blanket = 0;
    data_.bag_item = Item::none;
    sleep_stroke_.reset();
    const auto absence = time() - data_.last_visit;
    begin_visit(absence);
    react(Mood::wake, Sound::peekaboo);
}

void Session::farewell(bool immediate) {
    if (!immediate && data_.goodbye_at == 0) {
        data_.goodbye_at = tick();
        react(Mood::yawn, Sound::yawn);
        return;
    }
    if (!immediate && tick() - data_.goodbye_at < 1'800) return;
    if (!data_.first_cuddle && (light() == Light::evening || light() == Light::night || hidden_)) tuck();
    if (immediate && awake()) react(Mood::goodbye);
    ignore_need();
    data_.ended = 1;
    data_.last_visit = time();
    decline();
    off_ = true;
    response_.sleep = response_.save = response_.redraw = true;
}

bool Session::free_play() const {
    return awake() && !hidden_ && data_.bag_item == Item::none && data_.activity.game == Game::none &&
           data_.activity.item == Item::none && tick() - data_.greeting >= 3'000 &&
           (data_.moment == Moment::free || is_calm(data_.moment));
}

void Session::idle_trick() {
    // Echo the last visit once, quietly. This never delays sleep or earns a day.
    if (performed_ || trick_ != Trick::none || !free_play() || !data_.energy || fireflies_ ||
        tick() - data_.last_input < 9'000 + 900u * data_.favorite || tick() - data_.mood_at < 2'500) return;
    performed_ = true;
    if (data_.keepsake == Gesture::shake || data_.keepsake == Gesture::tickle) {
        react(Mood::dance);
    } else if (data_.keepsake == Gesture::stroke) {
        react(Mood::stroke, Sound::none, true);
    } else if (data_.keepsake == Gesture::blow) {
        react(Mood::blow);
    } else if (data_.growth >= Growth::branch) {
        wave_at_ = tick();
        react(Mood::smile);
    } else {
        react(tasted[data_.favorite] == Item::marble ? Mood::dance : Mood::glance);
    }
}

void Session::release_fireflies() {
    if (fireflies_ || !free_play() || data_.growth < Growth::blossom) return;
    start_trick(Trick::none);
    fireflies_at_ = tick();
    fireflies_ = data_.growth >= Growth::bouquet ? 7 : 1;
    react(Mood::blow);
}

void Session::start_trick(Trick trick, int side) {
    trick_ = trick;
    trick_at_ = tick();
    side_ = side;
    glance_until_ = 0;
    drifting_active_ = false;
}

void Session::advance_trick() {
    if (drifting_active_ && tick() >= drifting_.back().born + bubble_lifetime) drifting_active_ = false;
    const auto age = tick() - trick_at_;
    switch (trick_) {
        case Trick::tickled:
            if (age >= 700) start_trick(Trick::hiding, side_);
            break;
        case Trick::hiding:
            if (age >= 2'800) {
                start_trick(Trick::pop, -side_);
                react(Mood::laugh);
            }
            break;
        case Trick::pompom:
        case Trick::pop:
        case Trick::catch_marble:
            if (age >= 900) start_trick(Trick::none);
            break;
        case Trick::slipped_hat:
            if (age >= 3'600) start_trick(Trick::none);
            break;
        case Trick::puddle:
            if (side_ && age >= 650 && age < 1'200 && data_.mood_at == trick_at_)
                react(Mood::laugh, Sound::drop);
            if (age >= 6'000) start_trick(Trick::none);
            break;
        case Trick::boat:
            if (age >= 12'000 || data_.weather != Weather::rain) start_trick(Trick::none);
            break;
        case Trick::none: break;
    }
}

bool Session::touch_trick(const Signals& input, const View& visible) {
    const Point p = input.to;
    if (trick_ == Trick::hiding && hit(p, {40, 51}, 22, 20)) {
        if (!data_.found_this_visit) {
            data_.found_this_visit = true;
            if (data_.hide_visits < 2) ++data_.hide_visits;
            response_.save = true;
        }
        start_trick(Trick::pop, p.x < 40 ? -1 : 1);
        visit_day();
        react(Mood::laugh, Sound::peekaboo, true);
        return true;
    }
    if (trick_ == Trick::slipped_hat && hit(p, mousse::cactus::play_targets(visible, frame()).hat, 9, 9)) {
        start_trick(Trick::none);
        react(Mood::smile, Sound::pop);
        return true;
    }
    if (trick_ == Trick::puddle && hit(p, puddle_center, 33, 8)) {
        start_trick(Trick::puddle, p.x < 40 ? -1 : 1);
        react(Mood::glance, Sound::drop);
        return true;
    }
    if (visible.giving && hit(p, fruit_hand, 14, 15)) {
        data_.harvested = true;
        data_.offer_on_return = false;
        data_.fruit_days = 0;
        data_.flower_until = deadline(time(), day - (time() % day + data_.day_phase) % day);
        harvest_at_ = tick();
        react(Mood::cheer, Sound::fruit, true);
        response_.save = true;
        return true;
    }
    if (visible.boat && hit(p, boat_dock, 10, 10)) {
        boat_played_ = true;
        start_trick(Trick::boat);
        react(Mood::smile, Sound::drop);
        return true;
    }
    if (drifting_active_) {
        for (size_t i = 0; i < drifting_.size(); ++i) {
            if ((visible.bubble_mask & (1u << i)) && hit(p, visible.bubbles[i], 7, 7)) {
                if (i == 1 && data_.growth >= Growth::blossom) sparkle_at_ = tick();
                drifting_[i].popped = 1;
                react(Mood::smile, Sound::pop);
                return true;
            }
        }
    }
    return false;
}

void Session::touch(const Signals& input) {
    if (!awake() || !input.tap || data_.activity.game != Game::none || data_.activity.item != Item::none) return;
    const auto visible = view();
    if (touch_trick(input, visible) || trick_ == Trick::hiding) return;
    if (visible.firefly_mask) {
        for (size_t i = 0; i < visible.fireflies.size(); ++i) {
            if ((fireflies_ & (1u << i)) && hit(input.to, visible.fireflies[i], 10, 10)) {
                fireflies_ &= ~(1u << i);
                visit_day();
                if (fireflies_) react(Mood::smile, Sound::pop);
                else react(Mood::cheer, Sound::cheer, true);
                return;
            }
        }
        return;
    }
    if (visible.balloon_left &&
        hit(input.to, mousse::cactus::balloon_center(visible, frame()), 9, 10)) {
        balloon_bop_ = tick();
        react(Mood::laugh, Sound::laugh);
        visit_day();
        return;
    }
    if (has_thought(visible) && on_thought(input.to)) {
        if (is_invitation(visible.moment)) {
            change_activity(offered(visible.moment));
        } else if (visible.moment == Moment::cuddle) {
            react(Mood::stroke, Sound::none, true);
        } else {
            data_.bag_item = visible.moment == Moment::bedtime ? Item::blanket :
                             visible.moment == Moment::thirst ? Item::water : Item::berry;
            data_.bag_at = tick();
        }
    } else if (visible.moment == Moment::visitor && hit(input.to, {13, 61}, 12, 12)) {
        data_.visitor_at = tick();
        visit_day();
        react(Mood::smile, Sound::peekaboo);
        response_.save = true;
    } else if (visible.replay != Game::none && hit(input.to, replay_center, 9, 8)) {
        change_activity(data_.replay, true);
    } else if (free_play()) {
        const auto targets = mousse::cactus::play_targets(visible, frame());
        if (visible.beanie && hit(input.to, targets.hat, 7, 6)) {
            start_trick(Trick::pompom);
            visit_day();
            react(Mood::laugh, Sound::pop);
        } else if (data_.growth >= Growth::blossom && hit(input.to, targets.flower, 9, 8)) {
            release_fireflies();
        } else if (data_.growth >= Growth::branch && hit(input.to, targets.paw, 8, 9)) {
            start_trick(Trick::none);
            wave_at_ = tick();
            visit_day();
            react(Mood::cheer, Sound::pop, true);
        }
    }
}

void Session::gesture(const Signals& in) {
    const auto previous = data_.trace;
    const bool loose = data_.activity.game == Game::none && data_.activity.item == Item::none;
    if (loose && (in.stroke || in.tickle || in.shake || in.blow || in.rock)) {
        start_trick(Trick::none);
        if (is_invitation(data_.moment)) {
            data_.moment = Moment::free;
            response_.save = true;
        }
    }
    if (awake() && loose) {
        if (in.stroke) remember(Gesture::stroke);
        else if (in.shake) remember(Gesture::shake);
        else if (in.tickle) remember(Gesture::tickle);
    }
    if (in.stroke && (loose || (data_.activity.item == Item::cake && data_.activity.phase))) {
        data_.trace = Gesture::stroke;
        if (!awake() && sleep_stroke_ && tick() - *sleep_stroke_ <= 3'500) {
            wake();
        } else {
            // The first pass gets a visible response even with eyes closed.
            strokes_[next_heart_] = tick();
            next_heart_ = (next_heart_ + 1) % strokes_.size();
            const bool cuddle = awake() && is_calm(data_.moment);
            if (awake()) {
                data_.cream = 0;
                if (data_.moment == Moment::cuddle) {
                    if (!data_.visit_days) {
                        data_.moment = Moment::bubbles;
                        data_.moment_started = tick();
                    } else data_.moment = Moment::free;
                }
                caresses_.add(tick());
                visit_day();
            } else {
                sleep_stroke_ = tick();
            }
            react(Mood::stroke, Sound::none, cuddle);
            response_.save = true;
        }
    }
    if (in.tickle && loose) {
        data_.trace = Gesture::tickle;
        if (awake() && loose) {
            visit_day();
            if (!fireflies_ && (data_.moment == Moment::free || is_calm(data_.moment)))
                start_trick(Trick::tickled, in.to.x < 40 ? -1 : 1);
        }
        react(awake() ? Mood::laugh : Mood::scratch, awake() ? Sound::laugh : Sound::none);
    }
    if (loose && (in.shake || in.dizzy)) {
        if (awake() && in.shake) {
            shakes_.add(tick());
            if (loose) visit_day();
        }
        data_.trace = in.dizzy ? Gesture::dizzy : Gesture::shake;
        if (awake()) react(in.dizzy ? Mood::dizzy : Mood::dance, Sound::laugh);
        else react(Mood::grumble, in.shake ? Sound::hiccup : Sound::none);
    }
    if (in.blow && loose) {
        data_.trace = Gesture::blow;
        react(Mood::blow);
        if (data_.moment == Moment::feather) {
            visit_day();
            data_.moment = Moment::free;
        } else if (free_play() && data_.clock.wearing_hat && !fireflies_) {
            start_trick(Trick::slipped_hat);
        } else {
            release_fireflies();
        }
    }
    if (in.long_hide) {
        data_.trace = Gesture::long_hide;
        if (awake()) visit_day();
        tuck();
    }
    if (in.rock) {
        data_.trace = Gesture::rock;
        if (in.rocks == 4) {
            react(awake() ? Mood::yawn : Mood::stroke, awake() ? Sound::yawn : Sound::none);
            if (data_.moment == Moment::hiccup) {
                visit_day();
                data_.moment = Moment::free;
            }
        }
        if (in.rocks >= 10 && loose && awake()) {
            visit_day();
            tuck();
        }
    } else if (in.activity && !in.press && !in.release && !in.shake && !in.dizzy &&
               !in.blow && (std::abs(in.x) >= 15 || std::abs(in.y) >= 15)) {
        data_.trace = Gesture::tilt;
    }
    if (data_.trace != previous) response_.save = true;
}

void Session::place_sun(const Signals& in, const Senses& senses) {
    if (in.tap && in.to.y >= 12 && in.to.y <= 45) {
        sun_slot_ = std::clamp((in.to.x - 2) / 19, 0, 3);
    } else {
        if (!in.tilt_ready || std::abs(in.x) < 15 || senses.face_down || senses.finger) {
            sun_still_.reset();
            return;
        }
        const unsigned target = in.x <= -38 ? 0 : in.x < 0 ? 1 : in.x < 38 ? 2 : 3;
        if (target != sun_slot_ || !sun_still_ || senses.motion >= 12 || in.moving) sun_still_ = tick();
        sun_slot_ = target;
        if (tick() - *sun_still_ < 2'000) return;
    }
    constexpr Seconds hours[] = {8, 13, 19, 22};
    anchor_clock(data_.local_day * day + std::min(hours[sun_slot_] * hour, INT64_MAX - data_.local_day * day), true);
    response_.set_clock = local_;
}

void Session::shift_clock(int32_t seconds) {
    // Move the wall-clock baseline, never age the pet by the DST jump.
    // If the phase wraps, renumber its relative days without minting a refill.
    data_.clock.last_system_at += seconds;
    const Seconds phase = Seconds(data_.day_phase) + seconds;
    const Seconds wrap = (phase + day) / day - 1;
    data_.day_phase = uint32_t(phase - wrap * day);
    if (data_.last_visit_day >= 0) data_.last_visit_day = std::max<Seconds>(-1, data_.last_visit_day - wrap);
    if (data_.gesture_day >= 0) data_.gesture_day = std::max<Seconds>(-1, data_.gesture_day - wrap);
    data_.last_morning = std::max<Seconds>(-1, data_.last_morning - wrap);
}

void Session::anchor_clock(Seconds local, bool approximate) {
    const bool starting = placing_sun_;
    local_ = local;
    carry_ms_ = 0;
    // A cold boot does not prove that time elapsed. Re-anchor the local
    // phase without granting extra days or refills for repeated restarts.
    data_.clock.last_system_at = *local_;
    data_.approximate = approximate;
    data_.day_phase = (*local_ % day - time() % day + day) % day;
    data_.last_morning = std::max(data_.last_morning, morning_at(time(), data_.day_phase));
    if (data_.last_visit_day >= 0) data_.last_visit_day = std::max(data_.last_visit_day, today());
    weather(*local_);
    placing_sun_ = false;
    if (!awake() && time() >= data_.wake_at) {
        data_.clock.asleep = false;
        data_.blanket = 0;
    }
    if (data_.first_cuddle) data_.visit_started = data_.last_input = tick();
    else if (starting) begin_visit(0);
    response_.redraw = true;
    response_.save = true;
}

// Keep the first meeting available when a parent sets the clock, then
// puts the box away. The existing first_cuddle flag survives power loss.
void Session::first_meeting(const Signals& input, const Senses& s, uint32_t elapsed) {
    const auto age = tick() - data_.visit_started;
    if (input.activity || s.mute) data_.last_input = tick();
    if (input.press && !hidden_) touched_star_ = true;
    if (tick() - data_.last_input >= idle_time || input.long_hide) {
        farewell(true);
        return;
    }
    if (!hidden_ && !data_.mute && !s.mute) {
        if (age >= landing_ms && age - landing_ms < elapsed) response_.sound = Sound::drop;
        else if (age >= 520 && age - 520 < elapsed) response_.sound = Sound::high;
    }
    if (hidden_ || (!s.bag && (!touched_star_ || age < peek_ms))) return;

    data_.day_phase = *local_ % day;
    data_.last_morning = morning_at(time(), data_.day_phase);
    begin_visit(0);
    // One finger may still be down from the reveal. Require a fresh gesture
    // before counting any care or accepting the invitation.
    activity_press_ = s.finger.has_value();
    if (s.bag) {
        data_.bag_item = Item::water;
        data_.bag_at = tick();
    } else {
        introducing_ = true;
        react(Mood::reunion, Sound::peekaboo);
    }
    response_.save = true;
}

Response Session::update(Clock now, const Senses& s) {
    const auto greeting_sound = fresh_ ? response_.sound : Sound::none;
    response_ = {};
    response_.sound = greeting_sound;
    if (off_) return response_;
    const auto elapsed = now.ms - ms_;
    ms_ = now.ms;
    data_.tick += elapsed;
    const auto dt = std::min(elapsed, uint32_t{40});
    response_.save = fresh_ || startup_save_;
    fresh_ = startup_save_ = false;
    if (s.companion) data_.last_input = tick();
    if (s.synchronize && known(now)) anchor_clock(*now.local, false);
    else if (now.offset_change && known(now) && !placing_sun_) {
        shift_clock(now.offset_change);
        response_.save = response_.redraw = true;
    }
    if (const auto local = known(now); local && !placing_sun_) {
        local_ = local;
        if (data_.first_cuddle) data_.clock.last_system_at = *local;
        response_.save |= mousse::cactus::advance_clock(*local, data_.clock.last_system_at, data_.clock.observed_at);
        weather(*local);
        carry_ms_ = 0;
    } else if (!placing_sun_ && local_) {
        // The adapter may need a sample to adopt set_clock.
        const uint64_t accumulated = uint64_t{carry_ms_} + elapsed;
        carry_ms_ = accumulated % 1'000;
        *local_ = deadline(*local_, accumulated / 1'000);
        if (data_.first_cuddle) data_.clock.last_system_at = *local_;
        mousse::cactus::advance_clock(*local_, data_.clock.last_system_at, data_.clock.observed_at);
        weather(*local_);
    }
    if (!placing_sun_) refill();
    mute_progress_ = std::min(s.mute_progress, 2000u);
    if (s.rest && !rest_at_) {
        start_trick(Trick::none);
        rest_at_ = tick();
        if (!data_.first_cuddle && (light() == Light::evening || light() == Light::night)) tuck();
        else react(Mood::goodbye);
    }
    if (rest_at_) {
        if (tick() - *rest_at_ >= 650) farewell(true);
        else response_.redraw = true;
        return response_;
    }
    if (s.mute) {
        data_.mute = !data_.mute;
        data_.mute_at = tick();
        response_.save = response_.redraw = true;
        response_.sound = data_.mute ? Sound::none : Sound::drop;
    }
    const bool body = !data_.first_cuddle && s.finger && !fireflies_ && mousse::cactus::cactus_contains(view(), frame(), *s.finger);
    const auto context = data_.activity.item == Item::blanket ? Gestures::Context::blanket :
        placing_sun_ || data_.first_cuddle || trick_ == Trick::boat || data_.activity.game != Game::none || data_.activity.item != Item::none ||
        data_.bag_item != Item::none ? Gestures::Context::activity : Gestures::Context::idle;
    const auto in = gestures_.sample(tick(), dt, s, context, body);
    tilt_x_ = in.x;
    tilt_y_ = in.y;
    hidden_ = s.face_down;
    if (placing_sun_) {
        place_sun(in, s);
        if (in.activity || s.motion >= 12) {
            data_.last_input = tick();
            data_.goodbye_at = 0;
        }
        if (placing_sun_ && tick() - data_.last_input >= idle_time) farewell(false);
    } else if (data_.first_cuddle) {
        first_meeting(in, s, elapsed);
    } else if (introducing_ && tick() - data_.greeting < hello_ms && !s.bag) {
        if (in.release) activity_press_ = false;
    } else {
        introducing_ = false;
        if (!awake() && time() >= data_.wake_at) wake();
        if (time() - data_.energy_at >= new_moment_after && data_.energy < 3) {
            data_.energy = 3;
            response_.save = true;
        }
        const bool game_motion = data_.activity.game == Game::statues && in.tilt_ready && !hidden_ && s.motion >= 12;
        if (in.activity || game_motion) {
            data_.last_input = tick();
            data_.last_visit = time();
            data_.goodbye_at = 0;
            response_.redraw = true;
        }
        if (s.bag || hidden_ || tick() - fireflies_at_ >= 10'000) fireflies_ = 0;
        if (s.bag || hidden_) {
            start_trick(Trick::none);
            scroll_ = {};
        }
        advance_trick();
        if (in.press && body && awake() && free_play()) {
            glance_ = in.to.x < 40 ? -1 : 1;
            glance_until_ = tick() + 260;
        }
        if (s.bag) {
            hint_at_.reset();
            if (data_.bag_item != Item::none) data_.bag_item = Item::none;
            else if (data_.activity.game == Game::bubbles || data_.activity.item == Item::blanket) {
                decline();
                gestures_.begin_activity();
            } else if (data_.activity.game != Game::none || data_.activity.item != Item::none) {
                decline();
                data_.bag_item = awake() ? data_.last_item : Item::blanket;
            } else {
                data_.bag_item = !awake() || data_.moment == Moment::bedtime ? Item::blanket :
                    data_.moment == Moment::hunger ? Item::berry : data_.moment == Moment::thirst ? Item::water :
                    item_visible(data_.last_item) ? data_.last_item : Item::water;
                // Let a new gift be discovered once, without interrupting care or sleep.
                if (awake() && !is_need(data_.moment) && data_.moment != Moment::bedtime) {
                    for (auto gift : gifts) {
                        if ((data_.pending_gifts & gift_bit(gift)) && item_visible(gift)) {
                            data_.bag_item = gift;
                            data_.pending_gifts &= ~gift_bit(gift);
                            break;
                        }
                    }
                }
            }
            data_.bag_at = tick();
            response_.save = true;
        }
        if (in.press) {
            activity_press_ = data_.activity.game != Game::none || data_.activity.item != Item::none;
        }
        if (!hidden_ && !s.bag && !(in.release && activity_press_)) {
            if (data_.bag_item != Item::none) move_bag(in, s.finger);
            else touch(in);
        }
        if (in.release) activity_press_ = false;
        const bool active = data_.activity.game != Game::none || data_.activity.item != Item::none;
        if (!s.bag && data_.bag_item == Item::none && (!active || data_.activity.started != tick())) {
            gesture(in);
            if (awake() && data_.activity.game != Game::none && !hidden_) game(in, s, dt);
            if (data_.activity.item != Item::none && !hidden_) object(in, dt);
        }
        const auto age = tick() - data_.moment_started;
        if (patch_at_ && tick() - *patch_at_ >= 450) {
            if (data_.mood == Mood::grimace && data_.mood_at == *patch_at_) {
                wave_at_ = tick();
                react(Mood::smile);
            }
            patch_at_.reset();
        }
        if (thought_age(data_) >= thought_duration && data_.bag_item == Item::none && !active) {
            ignore_need();
            if (is_invitation(data_.moment) || data_.moment == Moment::cuddle || data_.moment == Moment::bedtime) {
                data_.moment = Moment::free;
                response_.save = true;
            }
        }
        if ((data_.moment == Moment::sip || data_.moment == Moment::snack) && age >= 4'400) {
            const bool drink = data_.moment == Moment::sip;
            data_.ignored[drink] = 0;
            data_.clock.needs_at[drink] = deadline(time(), (drink ? 4 : 3) * day);
            data_.clock.request = Condition::well;
            data_.moment = Moment::free;
            react(drink ? Mood::drink : Mood::eat, drink ? Sound::drop : Sound::munch);
            response_.save = true;
        }
        if (data_.moment == Moment::hiccup && age >= 3'000) {
            if (age >= 63'000) {
                data_.moment = Moment::free;
                response_.save = true;
            }
            else if ((age - 3'000) % 2'000 < elapsed && awake() && data_.activity.item == Item::none &&
                     data_.activity.game == Game::none && tick() - data_.mood_at >= 700) {
                react(Mood::hiccup, Sound::hiccup);
            }
        }
        if (data_.moment == Moment::feather && age >= 13'000) {
            data_.moment = Moment::free;
            response_.save = true;
            react(Mood::sneeze, Sound::laugh);
        }
        if (data_.moment == Moment::visitor && ((data_.visitor_at && tick() - data_.visitor_at >= 2'600) ||
                                               age >= 18'000)) {
            data_.moment = Moment::free;
            response_.save = true;
        }
        if (data_.moment == Moment::humming && age >= 3'000 && age < 3'000 + elapsed) {
            react(Mood::hum, Sound::lullaby);
        }
        progress();
        idle_trick();
        if (awake() && data_.activity.game == Game::none && data_.activity.item == Item::none &&
                       ((tick() - data_.visit_started >= 105'000 && tick() - data_.visit_started < 105'000 + elapsed) ||
                        (!data_.energy && data_.mood == Mood::cheer && tick() - data_.mood_at >= 1'000))) {
            react(Mood::yawn, Sound::yawn);
        }
        if (tick() - data_.last_input >= idle_time) farewell(false);
    }
    if (tick() - last_draw_ >= 50) response_.redraw = true;
    if (response_.redraw) last_draw_ = tick();
    return response_;
}

View Session::view() const {
    View v;
    const auto& a = data_.activity;
    const Tick mood_age = tick() - data_.mood_at;
    if (!placing_sun_ && data_.first_cuddle) {
        v.arrival = Arrival::star;
        v.arrival_ms = static_cast<unsigned>(tick() - data_.visit_started);
    } else if (introducing_) {
        v.arrival = Arrival::hello;
        v.arrival_ms = static_cast<unsigned>(tick() - data_.greeting);
    }
    v.growth = data_.growth;
    v.light = light();
    v.weather = data_.weather;
    if (v.arrival == Arrival::star) {
        v.light = Light::night;
        v.weather = Weather::clear;
    }
    v.moment = tick() - data_.greeting >= hello_ms && awake() ? data_.moment : Moment::free;
    if (has_thought(v)) v.thought_opacity = thought_opacity(thought_age(data_));
    v.replay = awake() && data_.replay_at && tick() - data_.replay_at < 5'000 && tick() - data_.greeting >= 3'000 && data_.moment != Moment::visitor &&
        !is_invitation(data_.moment) ? data_.replay : Game::none;
    v.mood = mood_age < (data_.mood_at == data_.greeting ? 3'000 : 1'650)
        ? data_.mood : Mood::neutral;
    if (v.arrival == Arrival::hello && v.arrival_ms >= 1050) v.mood = Mood::neutral;
    v.mood_age = static_cast<unsigned>(std::min<Tick>(mood_age, 3'000));
    v.scene_age = static_cast<unsigned>(std::min<Tick>(tick() - (a.game != Game::none || a.item != Item::none
                         ? a.phase_at : data_.moment_started), 180'000));
    if (v.moment == Moment::visitor && data_.visitor_at) {
        v.visitor_loop = true;
        v.scene_age = static_cast<unsigned>(std::min<Tick>(tick() - data_.visitor_at, 2'600));
    }
    v.bag_age = static_cast<unsigned>((tick() - data_.bag_at) / 50 % bag_turn_frames);
    v.trace = tick() - data_.greeting < 3'000 ? data_.keepsake : Gesture::none;
    v.game = a.game;
    v.item = a.item;
    v.bag_item = data_.bag_item;
    if (v.bag_item != Item::none && awake()) {
        // Center the visible strip on the nearest object, even before release.
        v.bag_offset = bag_offset();
        if (std::abs(v.bag_offset) > bag_pitch / 2) {
            const int direction = v.bag_offset < 0 ? 1 : -1;
            v.bag_item = adjacent(v.bag_item, direction);
            v.bag_offset += direction * bag_pitch;
        }
        v.bag_above = adjacent(v.bag_item, -1);
        v.bag_below = adjacent(v.bag_item, 1);
    }
    v.hint = hint_at_ && tick() - *hint_at_ < 3500;
    v.mute_progress = mute_progress_;
    v.cakes = data_.cakes;
    v.packed_balloon = data_.packed_balloon;
    v.knows_balloon = data_.knows_balloon || data_.packed_balloon;
    v.patch = data_.patch;
    if (care_at_ && tick() - *care_at_ < 1100) v.care_ms = unsigned(tick() - *care_at_) + 1;
    if (sparkle_at_ && tick() - *sparkle_at_ < 980) v.sparkle_ms = unsigned(tick() - *sparkle_at_) + 1;
    if (harvest_at_ && tick() - *harvest_at_ < 1400) v.harvest_ms = unsigned(tick() - *harvest_at_) + 1;
    if (v.growth == Growth::fruit) {
        const auto days = data_.fruit_days;
        v.ripeness = data_.harvested ? (days >= 7 ? 3 : days >= 5 ? 2 : days >= 3 ? 1 : 0) : days;
        v.giving = v.replay == Game::none && v.ripeness == 3 && free_play() && !has_thought(v) && trick_ == Trick::none && !fireflies_;
    } else {
        const auto& goal = milestones[static_cast<unsigned>(v.growth)];
        v.bud = data_.visit_days + 1u >= goal.days && time() - data_.clock.born_at + 7 * day >= goal.age;
    }
    v.boat = (data_.visit_days || v.moment != Moment::cuddle) && v.replay == Game::none && !boat_played_ && v.weather == Weather::rain && free_play() && trick_ == Trick::none &&
             !fireflies_ && !v.giving && tick() - data_.greeting < 15'000;
    v.step = a.step;
    v.phase = a.phase;
    if (a.item == Item::water && (std::abs(tilt_x_) >= 24 || std::abs(tilt_y_) >= 24)) v.phase += 3;
    v.visitor_kind = data_.visitor_kind;
    v.sun_slot = static_cast<uint8_t>(sun_slot_);
    v.sun_progress = sun_still_ ? static_cast<unsigned>(std::min<Tick>(tick() - *sun_still_, 2'000)) : 0;
    v.tilt_x = tilt_x_;
    v.tilt_y = tilt_y_;
    v.piece = {a.x / 256, a.y / 256};
    v.rematch = a.rematch;
    v.length = a.length;
    v.lane = a.lane;
    v.pair = a.pair;
    if (a.game == Game::melody) {
        if (a.phase == 1 && v.scene_age < 580) v.note = a.notes[a.step];
        if ((a.phase == 2 || a.phase == 4) && a.step && v.scene_age < 300) v.note = a.notes[a.step - 1];
    }
    if (a.game == Game::harvest) {
        v.golden = a.golden;
        v.falling_gold = a.falling_gold;
        v.piece = {a.x, 6 + int(std::min(v.scene_age, fall_ms(a.rematch)) * 56 / fall_ms(a.rematch))};
    }
    v.trick = trick_;
    v.trick_age = static_cast<unsigned>(std::min<Tick>(tick() - trick_at_, 12'000));
    v.side = side_;
    if (tick() < glance_until_) v.glance = glance_;
    if (trick_ != Trick::none && trick_ != Trick::catch_marble) v.replay = Game::none;
    const auto show_bubbles = [&](const auto& bubbles) {
        for (size_t i = 0; i < bubbles.size(); ++i) {
            const auto& b = bubbles[i];
            if (!b.popped && b.born <= tick() && tick() - b.born < bubble_lifetime) {
                v.bubble_mask |= 1u << i;
                v.bubbles[i] = bubble_position(static_cast<unsigned>(i), tick() - b.born);
            }
        }
    };
    if (a.game == Game::bubbles && a.step) show_bubbles(a.bubbles);
    else if (drifting_active_) show_bubbles(drifting_);
    v.asleep = !awake();
    v.tired = !data_.energy || v.moment == Moment::bedtime;
    v.hat = data_.clock.wearing_hat;
    v.glasses = awake() && data_.wearing_glasses;
    v.beanie = data_.wearing_beanie;
    v.scarf = data_.wearing_scarf;
    v.wet = data_.wet_until > time();
    v.cream = data_.cream;
    v.marble = data_.marble;
    v.blanket = data_.blanket;
    v.lantern = data_.lantern;
    v.flower = data_.flower || data_.flower_until > time();
    v.seed = data_.seed_at != 0;

    if (data_.balloon_until > time() && a.game == Game::none && a.item == Item::none) {
        v.balloon_left = data_.balloon_until - time();
        if (balloon_lift_ && tick() - *balloon_lift_ < 1000)
            v.balloon_lift_ms = static_cast<unsigned>(tick() - *balloon_lift_);
        if (balloon_bop_ && tick() - *balloon_bop_ < 1000)
            v.balloon_bop_ms = static_cast<unsigned>(tick() - *balloon_bop_);
    }
    v.sun = placing_sun_;
    v.muted = data_.mute;
    v.mute_banner = tick() - data_.mute_at < 1'200 && data_.mute_at != 0;
    v.hearts = data_.hearts && mood_age < 1'500;
    v.waving = v.giving || (v.game == Game::marble && v.growth >= Growth::branch && !a.step &&
        tick() - a.started < 650) || (v.growth == Growth::branch && v.mood == Mood::growth) || (wave_at_ && tick() - *wave_at_ < 1'500 && free_play());
    const auto heart_step = [&](std::optional<Tick> start, unsigned length) -> std::optional<uint8_t> {
        if (!start) return {};
        const auto step = (tick() - *start) / heart_step_ms;
        if (step >= length) return {};
        return static_cast<uint8_t>(step);
    };
    for (size_t i = 0; i < strokes_.size(); ++i) {
        v.rising_hearts[i] = heart_step(strokes_[i], heart_flight_steps);
    }
    v.heart_burst = heart_step(caresses_.burst, heart_burst_steps);
    if (shakes_.burst && tick() - *shakes_.burst < 800) v.star_burst_ms = unsigned(tick() - *shakes_.burst) + 1;
    if (v.game == Game::statues && data_.growth >= Growth::bouquet) {
        const int steps = statue_steps(a.rematch);
        v.firefly_mask = 3;
        for (int i = 0; i < 2; ++i)
            v.fireflies[i] = {13 + a.step * 55 / steps + 9 * i, 57 + (a.phase ? 0 : int(tick()/120 % 4)) - 4*i};
    }
    if (fireflies_ && free_play()) {
        v.replay = Game::none;
        v.firefly_mask = fireflies_;
        for (int i = 0; i < 3; ++i) {
            const int phase = int((tick() - fireflies_at_) / 60 + i * 19);
            const int x = i == 0 ? 62 : i == 1 ? 14 : 43;
            const int y = i == 0 ? 36 : i == 1 ? 26 : 65;
            v.fireflies[i] = {x + std::abs(phase % 32 - 16) - 8, y + std::abs(phase % 24 - 12) - 6};
        }
    }
    if (trick_ == Trick::hiding) {
        v.moment = Moment::free;
        v.trace = Gesture::none;
        v.hearts = false;
    }
    v.hidden = hidden_;
    v.off = off_;
    return v;
}

Save Session::save() const { return encode(data_); }

} // namespace touig::detail

namespace touig {

struct World::Impl {
    Impl(Clock now, const Save& saved) : session(now, saved) {}
    detail::Session session;
    mousse::cactus::Cactus cactus;
};

World::World(Clock now, const Save& saved) : impl_(std::make_unique<Impl>(now, saved)) {}
World::~World() = default;
bool World::readable(const Save& saved) { return detail::decode(saved).has_value(); }

std::optional<int64_t> World::saved_local(const Save& saved) {
    const auto data = detail::decode(saved);
    if (!data || data->approximate || !data->has_date) return {};
    return data->clock.last_system_at;
}
Response World::update(Clock now, const Senses& s) { return impl_->session.update(now, s); }
const Frame& World::draw(bool low_battery) {
    return impl_->cactus.draw(impl_->session.view(), impl_->session.frame(), low_battery);
}
Save World::save() const { return impl_->session.save(); }

Dashboard World::dashboard() const {
    using namespace detail;
    const auto& d = impl_->session.state();
    const auto stage = static_cast<uint8_t>(d.growth);
    const auto age = (d.clock.observed_at - d.clock.born_at) / day;
    const auto goal = stage < std::size(milestones) ? milestones[stage] : Milestone{};
    return {uint16_t(std::clamp<Seconds>(age, 0, UINT16_MAX)), d.visit_days,
            uint16_t(goal.age / day), uint16_t(goal.days), stage, bool(d.mute), d.clock.asleep,
            bool(d.first_cuddle), d.moment == Moment::hunger, d.moment == Moment::thirst,
            !d.energy || d.moment == Moment::bedtime};
}

} // namespace touig
