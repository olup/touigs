#include "touig_model.hpp"

#include <algorithm>
#include <limits>
#include <string_view>
#include <type_traits>

namespace touig::detail {
namespace {

constexpr std::string_view header = "cactus-v9\n";
constexpr std::string_view v8 = "cactus-v8\n";
constexpr std::string_view v7 = "cactus-v7\n";
constexpr std::string_view v6 = "cactus-v6\n";
constexpr std::string_view v5 = "cactus-v5\n";
constexpr std::string_view v4 = "cactus-v4\n";
static_assert(header.size() == v6.size() && header.size() == v5.size() && header.size() == v4.size());

uint32_t checksum(const uint8_t* bytes, size_t count) {
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < count; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
        }
    }
    return ~crc;
}

template <typename Codec, typename T>
void number(Codec& codec, T& value) {
    if constexpr (std::is_enum_v<T>) {
        std::underlying_type_t<T> bits = static_cast<std::underlying_type_t<T>>(value);
        codec.number(bits);
        if constexpr (Codec::reading) value = static_cast<T>(bits);
    } else if constexpr (std::is_same_v<std::remove_cv_t<T>, bool>) {
        uint8_t bits = value;
        codec.number(bits);
        if constexpr (Codec::reading) {
            codec.valid &= bits <= 1;
            value = bits != 0;
        }
    } else {
        codec.number(value);
    }
}

template <typename Codec, typename R>
void fields(Codec& codec, R& record, int version = 9) {
    const auto put = [&](auto&... values) { (number(codec, values), ...); };
    auto& p = record.clock;
    put(p.born_at, p.observed_at, p.last_system_at, p.quiet_until, p.request, p.asleep, p.wearing_hat);
    for (auto& n : p.needs_at) put(n);
    for (auto& n : p.refill_at) put(n);
    put(record.tick, record.last_visit, record.last_moment, record.energy_at, record.wet_until,
        record.seed_at, record.wake_at, record.last_visit_day, record.local_day, record.day_phase, record.rng,
        record.visit_days,
        record.growth, record.moment, record.previous, record.visit_started, record.moment_started,
        record.last_input, record.greeting, record.bag_at, record.mood_at, record.mute_at, record.goodbye_at, record.visitor_at,
        record.mood, record.trace, record.keepsake, record.replay, record.bag_item);
    for (size_t i = 0; i < (version < 9 ? 4 : record.invitations.size()); ++i) put(record.invitations[i]);
    for (auto& memory : record.memories) put(memory);
    auto& a = record.activity;
    put(a.game, a.item, a.started, a.phase_at, a.duration, a.x, a.y, a.vx, a.vy, a.charge, a.step, a.phase);
    for (auto& bubble : a.bubbles) put(bubble.born, bubble.popped);
    put(record.season, record.weather, record.energy, record.invitation_cursor, record.memory_count,
        record.berry_count, record.favorite, record.disliked, record.surprise_in, record.calm_in,
        record.variant, record.visitor_kind, record.mute, record.cream,
        record.marble, record.blanket, record.lantern, record.visit, record.has_moment, record.has_date, record.approximate,
        record.flower, record.ended, record.hearts);
    if (version >= 5) put(record.hide_visits, record.found_this_visit, a.rematch);
    if (version >= 6) put(record.wearing_glasses, record.wearing_beanie, record.wearing_scarf, record.pending_gifts);
    if (version >= 7) put(record.packed_balloon, record.balloon_until);
    if (version >= 8) {
        put(record.patch, record.knows_balloon, record.legacy_glasses, record.growth_pending,
            record.grew_this_visit, record.first_cuddle, record.cakes, record.last_morning,
            record.last_item, record.ignored[0], record.ignored[1], record.fruit_days,
            record.harvested, record.flower_until, record.offer_on_return);
        for (auto& gesture : record.greetings) put(gesture);
        put(record.greeting_wait, record.gesture_day, record.replay_at);
    }
    if (version >= 9) {
        for (auto& note : a.notes) put(note);
        put(a.length, a.lane, a.pair, a.golden, a.falling_gold);
    }
}

struct Writer {
    static constexpr bool reading = false;
    Save bytes{header.begin(), header.end()};

    template <typename T>
    void number(T value) {
        auto bits = static_cast<std::make_unsigned_t<T>>(value);
        for (size_t i = 0; i < sizeof(T); ++i) {
            bytes.push_back(static_cast<uint8_t>(bits));
            bits = static_cast<std::make_unsigned_t<T>>(static_cast<uint64_t>(bits) >> 8);
        }
    }
};

struct Reader {
    static constexpr bool reading = true;
    const Save& bytes;
    size_t cursor = header.size();
    size_t end = 0;
    bool valid = true;

    template <typename T>
    void number(T& value) {
        if (end - cursor < sizeof(T)) {
            valid = false;
            return;
        }
        uint64_t bits = 0;
        for (size_t i = 0; i < sizeof(T); ++i) bits |= uint64_t{bytes[cursor++]} << (i * 8);
        using U = std::make_unsigned_t<T>;
        if constexpr (std::is_signed_v<T>) {
            if (bits > static_cast<uint64_t>(std::numeric_limits<T>::max())) {
                value = static_cast<T>(-1 - static_cast<T>(static_cast<U>(~bits)));
                return;
            }
        }
        value = static_cast<T>(bits);
    }
};

template <typename T, size_t N>
bool permutation(const std::array<T, N>& items) {
    unsigned used = 0;
    for (const auto item : items) {
        const auto n = static_cast<unsigned>(item);
        if (n >= N || (used & (1u << n))) return false;
        used |= 1u << n;
    }
    return true;
}

bool valid(const Record& r) {
    const auto& c = r.clock;
    if (c.born_at < 0 || c.observed_at < c.born_at || c.observed_at > mousse::cactus::max_game_clock ||
        c.last_system_at < 0 || c.quiet_until < 0 || c.quiet_until > c.observed_at + 6 * hour ||
        c.request > Condition::tired) return false;
    constexpr Seconds intervals[] = {3 * day, 4 * day, 30 * hour};
    for (size_t i = 0; i < c.needs_at.size(); ++i) {
        if (c.needs_at[i] < c.born_at || c.needs_at[i] - c.observed_at > intervals[i]) return false;
    }
    for (const auto refill : c.refill_at) {
        if (refill < 0 || refill > c.observed_at + day) return false;
    }
    for (const Seconds time : {r.last_visit, r.last_moment, r.energy_at}) {
        if (time < 0 || time > c.observed_at) return false;
    }
    for (const Seconds deadline : {r.wet_until, r.seed_at, r.wake_at}) {
        if (deadline < 0 || deadline > c.observed_at + day) return false;
    }
    if (r.balloon_until < 0 || r.balloon_until > c.observed_at + balloon_lifetime ||
        (r.packed_balloon && r.balloon_until > c.observed_at) ||
        (!r.packed_balloon && (r.pending_gifts & gift_bit(Item::balloon))) ||
        r.activity.item == Item::balloon) return false;
    if (r.cakes > 2 || r.last_morning < -1 || r.last_item >= Item::none || r.ignored[0] > 2 ||
        r.ignored[1] > 2 || r.fruit_days > (r.harvested ? 7 : 3) || r.greeting_wait > 2 ||
        r.gesture_day < -1 || r.replay_at > r.tick || r.flower_until < 0 ||
        r.flower_until > c.observed_at + day || r.activity.item == Item::patch ||
        (r.growth_pending && r.growth == Growth::fruit)) return false;
    for (auto g : r.greetings) if (g > Gesture::long_hide) return false;
    if ((r.wearing_beanie && c.wearing_hat) || r.pending_gifts >= (1u << gifts.size())) return false;
    if (!r.rng || r.last_visit_day < -1 || r.local_day < 0 || r.local_day > INT64_MAX / day || r.day_phase >= day ||
        r.growth > Growth::fruit ||
        r.moment > Moment::harvest || r.previous > Moment::harvest || r.mood > Mood::hum ||
        r.trace > Gesture::long_hide || r.keepsake > Gesture::long_hide || r.replay > Game::none ||
        r.bag_item > Item::none || r.season > Season::autumn || r.weather > Weather::snow ||
        r.hide_visits > 2 || r.energy > 3 || r.invitation_cursor > r.invitations.size() || r.memory_count > r.memories.size() ||
        r.favorite >= tasted.size() || r.disliked >= tasted.size() || r.favorite == r.disliked ||
        r.berry_count > 2 || r.surprise_in > 5 || r.calm_in > 3 || r.variant > 7 || r.visitor_kind > 2 ||
        !permutation(r.invitations) || !permutation(r.memories)) return false;
    for (const auto flag : {r.mute, r.cream, r.marble, r.blanket, r.lantern, r.visit, r.has_moment,
                            r.has_date, r.approximate, r.flower, r.ended, r.hearts}) {
        if (flag > 1) return false;
    }
    const auto& a = r.activity;
    if ((a.game != Game::none && !unlocked(a.game, r.growth)) ||
        (r.replay != Game::none && !unlocked(r.replay, r.growth)) ||
        (is_invitation(r.moment) && !unlocked(offered(r.moment), r.growth))) return false;
    for (size_t i = r.invitation_cursor; i < r.invitations.size(); ++i)
        if (!unlocked(r.invitations[i], r.growth)) return false;
    for (auto note : a.notes) if (note > 2) return false;
    if (a.lane > 2 || a.pair > 2 || a.length < 2 || a.length > 5) return false;
    if (a.game == Game::melody && (a.phase > 4 || a.length > last_phrase(r.growth) ||
        a.step > a.length || ((a.phase == 1 || a.phase == 2) && a.step >= a.length))) return false;
    if (a.game == Game::ladybug && (a.phase > 4 || (a.phase < 2 && a.pair > 1) ||
        a.step > swaps(a.rematch))) return false;
    if (a.game == Game::harvest && (a.step >= 3 || a.golden > a.step || a.golden > unsigned(a.rematch) ||
        a.phase > 1 || a.x < 14 || a.x > 66)) return false;
    if (a.game == Game::statues && a.step >= statue_steps(a.rematch)) return false;
    if (a.game > Game::none || a.item > Item::none || a.duration > 180'000 || a.phase > 7 || a.step > 5 ||
        a.x < -32'000 || a.x > 32'000 || a.y < -32'000 || a.y > 32'000 ||
        a.vx < -1'000 || a.vx > 1'000 || a.vy < -1'000 || a.vy > 1'000) return false;
    for (const auto at : {r.moment_started, r.visit_started, r.last_input, r.greeting, r.bag_at, r.mood_at,
                          r.mute_at, r.goodbye_at, r.visitor_at, a.started, a.phase_at}) {
        if (at > r.tick) return false;
    }
    for (const auto& bubble : a.bubbles) {
        if ((bubble.born > r.tick && bubble.born - r.tick > 360) || bubble.popped > 1) return false;
    }
    return true;
}

bool whitespace(char c) {
    return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f' || c == '\v';
}

struct Legacy {
    std::string_view input;

    std::string_view token() {
        while (!input.empty() && whitespace(input.front())) input.remove_prefix(1);
        size_t length = 0;
        while (length < input.size() && !whitespace(input[length])) ++length;
        const auto text = input.substr(0, length);
        input.remove_prefix(length);
        return text;
    }

    bool number(Seconds& out) {
        auto text = token();
        if (!text.empty() && text.front() == '+') text.remove_prefix(1);
        if (text == "-0") text.remove_prefix(1);
        if (text.empty()) return false;
        out = 0;
        for (const char digit : text) {
            if (digit < '0' || digit > '9' || out > (INT64_MAX - (digit - '0')) / 10) return false;
            out = out * 10 + digit - '0';
        }
        return true;
    }
};

void upgrade(Record& r) {
    // Don't turn an already used balloon back into a mystery. Preserve any
    // pending 24-hour refill before switching to the local morning schedule.
    r.knows_balloon = true;
    r.legacy_glasses = r.growth >= Growth::branch || r.wearing_glasses || (r.pending_gifts & gift_bit(Item::glasses));
    if (r.moment == Moment::story) r.moment = Moment::free;
    if (r.previous == Moment::story) r.previous = Moment::free;
    r.cakes = r.clock.refill_at[0] > r.clock.observed_at ? 0 : 1;
    if (r.cakes) r.clock.refill_at[0] = 0;
    r.last_morning = morning_at(r.clock.observed_at, r.day_phase);
}

std::optional<Record> migrate(const Save& bytes) {
    Legacy in{{reinterpret_cast<const char*>(bytes.data()), bytes.size()}};
    const auto version = in.token();
    if (version != "cactus-v1" && version != "cactus-v2" && version != "cactus-v3") return {};
    Record r;
    auto& c = r.clock;
    Seconds need, asleep;
    if (!in.number(c.born_at) || !in.number(c.observed_at)) return {};
    for (auto& n : c.needs_at) if (!in.number(n)) return {};
    if (!in.number(c.quiet_until) || !in.number(need) || !in.number(asleep) ||
        need >= static_cast<Seconds>(Condition::count) || asleep > 1) return {};
    c.request = static_cast<Condition>(need);
    c.asleep = asleep != 0;
    if (version != "cactus-v1") {
        for (auto& n : c.refill_at) if (!in.number(n)) return {};
        Seconds hat;
        if (!in.number(hat) || hat > 1) return {};
        c.wearing_hat = hat != 0;
    }
    c.last_system_at = c.observed_at;
    if (version == "cactus-v3" && !in.number(c.last_system_at)) return {};
    using mousse::cactus::Mechanics;
    if (!in.token().empty() || !Mechanics::valid(c)) return {};
    r.growth = Mechanics(c.last_system_at, c).growth();
    r.surprise_in = 2;
    r.calm_in = 1;
    r.last_visit = c.observed_at;
    if (c.asleep) r.wake_at = c.observed_at + 7 * hour;
    r.blanket = c.asleep;
    upgrade(r);
    return r;
}

} // namespace

Save encode(const Record& record) {
    Writer codec;
    codec.bytes.reserve(480);
    fields(codec, record);
    codec.number(checksum(codec.bytes.data(), codec.bytes.size()));
    return std::move(codec.bytes);
}

std::optional<Record> decode(const Save& bytes) {
    if (bytes.empty()) return Record{};
    if (bytes.size() < header.size()) return migrate(bytes);
    const std::string_view prefix(reinterpret_cast<const char*>(bytes.data()), header.size());
    const int version = prefix == header ? 9 : prefix == v8 ? 8 : prefix == v7 ? 7 : prefix == v6 ? 6 : prefix == v5 ? 5 : prefix == v4 ? 4 : 0;
    if (!version) return migrate(bytes);
    if (bytes.size() < header.size() + sizeof(uint32_t)) return {};
    const auto end = bytes.size() - sizeof(uint32_t);
    Reader tail{bytes, end, bytes.size()};
    uint32_t crc = 0;
    tail.number(crc);
    if (crc != checksum(bytes.data(), end)) return {};
    Record record;
    Reader codec{bytes, header.size(), end};
    fields(codec, record, version);
    // Older versions used the slot following the last available item for "none".
    if (version < 8) {
        const auto empty = static_cast<Item>(version < 6 ? 8 : version == 6 ? 11 : 12);
        if (record.growth > Growth::bouquet || record.moment > Moment::humming ||
            record.previous > Moment::humming || record.pending_gifts >= 16) return {};
        if (record.bag_item > empty || record.activity.item > empty) return {};
        if (record.bag_item == empty) record.bag_item = Item::none;
        if (record.activity.item == empty) record.activity.item = Item::none;
    }
    if (version < 9) {
        // Old game 2 was peekaboo, 4 was empty. Never turn either into a new game.
        if (record.invitation_cursor > 4 || !permutation(record.invitations) ||
            record.activity.game > Game::ladybug || record.replay > Game::ladybug ||
            record.moment > Moment::snack || record.previous > Moment::snack) return {};
        record.invitation_cursor = record.invitations.size();
        if (version == 8) {
            const auto empty = static_cast<Item>(13);
            if (record.bag_item > empty || record.activity.item > empty || record.last_item >= empty) return {};
            if (record.bag_item == empty) record.bag_item = Item::none;
            if (record.activity.item == empty) record.activity.item = Item::none;
        }
        const auto retired = [&](Game g) {
            return g == Game::melody || g == Game::ladybug || !unlocked(g, record.growth);
        };
        if (record.activity.game == Game::ladybug) record.activity.game = Game::none;
        else if (retired(record.activity.game)) record.activity = {};
        if (retired(record.replay)) record.replay = Game::none;
        if (is_invitation(record.moment) && retired(offered(record.moment))) record.moment = Moment::free;
        if (record.previous == Moment::melody) record.previous = Moment::free;
        if (record.growth == Growth::sprout) {
            if (record.bag_item == Item::marble) record.bag_item = Item::none;
            if (record.last_item == Item::marble) record.last_item = Item::water;
            record.marble = 0;
        }
        if (record.mood == Mood::peek) record.mood = Mood::neutral;
        if (record.trace == Gesture::peek) record.trace = Gesture::none;
        if (record.keepsake == Gesture::peek) record.keepsake = Gesture::none;
        for (auto& gesture : record.greetings) if (gesture == Gesture::peek) gesture = Gesture::none;
    }
    // In v4 every race lasted five steps, including saves already on step four.
    if (version == 4 && record.activity.game == Game::statues) record.activity.rematch = true;
    if (!codec.valid || codec.cursor != end || !valid(record)) return {};
    if (version < 8) upgrade(record);
    return record;
}

} // namespace touig::detail
