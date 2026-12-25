#pragma once

#include "cactus_mechanics.hpp"
#include "touig.hpp"

#include <array>

namespace touig::detail {

using mousse::cactus::CactusProgress;
using mousse::cactus::Condition;
using mousse::cactus::Growth;
using mousse::cactus::Seconds;
using mousse::cactus::Season;
using mousse::cactus::Weather;
using mousse::cactus::day;
using mousse::cactus::hour;

using Tick = uint64_t;

enum class Light : uint8_t { morning, noon, evening, night };
enum class Game : uint8_t { marble, statues, melody, bubbles, ladybug, harvest, none };
enum class Item : uint8_t { water, berry, cake, bubbles, marble, blanket, hat, lantern, glasses, beanie, scarf, balloon, patch, statues, melody, ladybug, harvest, none };
enum class Moment : uint8_t {
    free, thirst, hunger, marble, statues, melody, bubbles, hiccup, feather, visitor, story,
    sunbathe, rainwatch, leaf, humming, cuddle, bedtime, sip, snack, ladybug, harvest
};
enum class Memory : uint8_t { scarf, thimble, garland, shell, boat, lantern };
enum class Mood : uint8_t {
    neutral, glance, smile, reunion, stroke, laugh, dance, dizzy, blow, peek, yawn, wake,
    grumble, scratch, drink, eat, grimace, cheer, hiccup, sneeze, growth, goodbye, hum
};
enum class Gesture : uint8_t { none, tilt, stroke, tickle, shake, dizzy, rock, blow, peek, long_hide };

constexpr uint16_t beanie_days = 3;
constexpr Seconds balloon_lifetime = 36 * hour;
constexpr std::array<Item, 6> gifts{Item::beanie, Item::scarf, Item::glasses, Item::balloon, Item::hat, Item::lantern};
struct Play {
    Moment invitation;
    Item toy;
    Growth stage;
};
// Indexed by Game. The bag, invitations and replay all use this schedule.
constexpr Play games[] = {
    {Moment::marble, Item::marble, Growth::branch},
    {Moment::statues, Item::statues, Growth::branch},
    {Moment::melody, Item::melody, Growth::blossom},
    {Moment::bubbles, Item::bubbles, Growth::sprout},
    {Moment::ladybug, Item::ladybug, Growth::bouquet},
    {Moment::harvest, Item::harvest, Growth::fruit}
};
static_assert(std::size(games) == static_cast<size_t>(Game::none));
constexpr bool unlocked(Game game, Growth stage) {
    return game < Game::none && stage >= games[static_cast<unsigned>(game)].stage;
}
constexpr Game offered(Moment m) {
    for (unsigned i = 0; i < std::size(games); ++i)
        if (games[i].invitation == m) return static_cast<Game>(i);
    return Game::none;
}
constexpr Game toy_game(Item item) {
    for (unsigned i = 0; i < std::size(games); ++i)
        if (games[i].toy == item) return static_cast<Game>(i);
    return Game::none;
}

constexpr std::array<Item, 17> bag_order{Item::water, Item::berry, Item::cake, Item::balloon,
    Item::bubbles, Item::marble, Item::statues, Item::melody, Item::ladybug, Item::harvest,
    Item::blanket, Item::patch, Item::beanie, Item::glasses, Item::hat,
    Item::scarf, Item::lantern};
static_assert(bag_order.size() == static_cast<size_t>(Item::none));
struct Milestone { Seconds age; unsigned days; Item gift; Sound sound; };
constexpr Milestone milestones[] = {{14 * day, 4, Item::hat, Sound::branch}, {42 * day, 10, Item::scarf, Sound::bloom},
    {90 * day, 16, Item::lantern, Sound::bouquet}, {150 * day, 24, Item::none, Sound::fruit}};
static_assert(std::size(milestones) + 1 == mousse::cactus::growth_stages);
constexpr Point fruit_hand{21, 33};
constexpr Point boat_dock{10, 64};
constexpr uint8_t gift_bit(Item item) {
    for (unsigned i = 0; i < gifts.size(); ++i)
        if (gifts[i] == item) return 1u << i;
    return 0;
}

constexpr int bag_pitch = 40;
constexpr int bag_center = 30;
constexpr unsigned bag_turn_frames = 160; // Eight seconds at 20 Hz.
constexpr std::array<Item, 5> tasted{Item::berry, Item::cake, Item::water, Item::bubbles, Item::marble};
constexpr std::array<Point, 4> bubble_origins{{{14, 50}, {65, 63}, {52, 60}, {19, 62}}};
constexpr Point thought_center{66, 12};
constexpr Tick thought_duration = 7'000;

constexpr unsigned thought_opacity(Tick elapsed) {
    if (elapsed >= thought_duration) return 0;
    if (elapsed < 300) return elapsed * 32 / 300;
    if (elapsed > thought_duration - 800) return (thought_duration - elapsed) * 32 / 800;
    return 32;
}

// Keep the entire corner tappable while the cloud floats by a pixel.
constexpr bool on_thought(Point p) {
    return p.x >= thought_center.x - 14 && p.y <= thought_center.y + 15;
}
constexpr Point replay_center{12, 64};
constexpr int marble_scale = 256;
constexpr Point marble_goal{40, 72};
constexpr int marble_goal_half_width = 5;
constexpr int marble_goal_half_height = 4;
constexpr int marble_side(unsigned exchange) { return exchange % 2 ? -1 : 1; }

// Short, interruptible scenes never keep the device awake or survive sleep.
enum class Trick { none, tickled, hiding, pop, puddle, boat, slipped_hat, catch_marble, pompom };

constexpr Point puddle_center{40, 72};
constexpr unsigned statue_steps(bool rematch) { return rematch ? 5 : 3; }
constexpr unsigned bubble_lifetime = 3'200;

struct Bubble {
    Tick born = 0;
    uint8_t popped = 0;
};

constexpr int lane_x(int lane) { return 14 + 26 * lane; }
constexpr int lane_at(int x) { return x < 27 ? 0 : x < 53 ? 1 : 2; }
constexpr unsigned last_phrase(Growth stage) { return stage >= Growth::fruit ? 5 : stage >= Growth::bouquet ? 4 : 3; }
constexpr unsigned swaps(bool rematch) { return rematch ? 4 : 2; }
constexpr unsigned swap_ms(bool rematch) { return rematch ? 850 : 1200; }
constexpr unsigned fall_ms(bool rematch) { return rematch ? 2100 : 2700; }

struct Activity {
    Game game = Game::none;
    Item item = Item::none;
    Tick started = 0;
    Tick phase_at = 0;
    Tick duration = 0;
    int32_t x = 0;
    int32_t y = 0;
    int32_t vx = 0;
    int32_t vy = 0;
    uint16_t charge = 0;
    uint8_t step = 0;
    uint8_t phase = 0;
    std::array<Bubble, 4> bubbles{};
    bool rematch = false;
    std::array<uint8_t, 5> notes{};
    uint8_t length = 2;
    uint8_t lane = 0;
    uint8_t pair = 0;
    uint8_t golden = 0;
    bool falling_gold = false;
};

// Count local 06:00 boundaries relative to the pet's clock, without
// overflowing even near the maximum accepted game time.
constexpr Seconds morning_at(Seconds t, uint32_t phase) {
    return t / day + (t % day + phase + 18 * hour) / day - 1;
}

struct Record {
    CactusProgress clock{};
    Tick tick = 0;
    Seconds last_visit = 0;
    Seconds last_moment = 0;
    Seconds energy_at = 0;
    Seconds wet_until = 0;
    Seconds seed_at = 0;
    Seconds wake_at = 0;
    Seconds last_visit_day = -1;
    Seconds local_day = 0;
    uint32_t day_phase = 0;
    uint32_t rng = 0x7be849d3;
    uint16_t visit_days = 0;
    Growth growth = Growth::sprout;
    Moment moment = Moment::free;
    Moment previous = Moment::free;
    Tick visit_started = 0;
    Tick moment_started = 0;
    Tick last_input = 0;
    Tick greeting = 0;
    Tick bag_at = 0;
    Tick mood_at = 0;
    Tick mute_at = 0;
    Tick goodbye_at = 0;
    Tick visitor_at = 0;
    Mood mood = Mood::neutral;
    Gesture trace = Gesture::none;
    Gesture keepsake = Gesture::none;
    Game replay = Game::none;
    Item bag_item = Item::none;
    std::array<Game, std::size(games)> invitations{Game::marble, Game::statues, Game::melody,
                                                     Game::bubbles, Game::ladybug, Game::harvest};
    std::array<Memory, 6> memories{Memory::scarf, Memory::thimble, Memory::garland, Memory::shell,
                                  Memory::boat, Memory::lantern};
    Activity activity{};
    Season season = Season::spring;
    Weather weather = Weather::clear;
    uint8_t energy = 3;
    uint8_t invitation_cursor = std::size(games);
    uint8_t memory_count = 0;
    uint8_t berry_count = 0;
    uint8_t favorite = 0;
    uint8_t disliked = 1;
    uint8_t surprise_in = 0;
    uint8_t calm_in = 0;
    uint8_t variant = 0;
    uint8_t visitor_kind = 0;
    uint8_t mute = 0;
    uint8_t cream = 0;
    uint8_t marble = 0;
    uint8_t blanket = 0;
    uint8_t lantern = 0;
    uint8_t visit = 0;
    uint8_t has_moment = 0;
    uint8_t has_date = 0;
    uint8_t approximate = 0;
    uint8_t flower = 0;
    uint8_t ended = 0;
    uint8_t hearts = 0;
    uint8_t hide_visits = 0;
    bool found_this_visit = false;
    bool wearing_glasses = false;
    bool wearing_beanie = false;
    bool wearing_scarf = false;
    uint8_t pending_gifts = 0;
    bool packed_balloon = false;
    Seconds balloon_until = 0;
    // v8. The old shelf stays in the archive solely to honour earned clothes.
    bool patch = false;
    bool knows_balloon = false;
    bool legacy_glasses = false;
    bool growth_pending = false;
    bool grew_this_visit = false;
    bool first_cuddle = false;
    uint8_t cakes = 1;
    Seconds last_morning = -1;
    Item last_item = Item::water;
    std::array<uint8_t, 2> ignored{};
    uint8_t fruit_days = 0; // 1..3 first crop, 0..7 subsequently.
    bool harvested = false;
    bool offer_on_return = false;
    Seconds flower_until = 0;
    std::array<Gesture, 5> greetings{};
    uint8_t greeting_wait = 0;
    Seconds gesture_day = -1;
    Tick replay_at = 0;
};

// A chain of quick gestures, independent of the persistent growth counters.
struct Chain {
    Tick last = 0;
    std::optional<Tick> burst;
    unsigned charge = 0;
    void add(Tick now);
};

constexpr unsigned heart_step_ms = 100; // Original ten-frame-per-second animation.
constexpr unsigned heart_flight_steps = 14;
constexpr unsigned heart_burst_steps = 12;
constexpr size_t heart_slots = 6;

enum class Arrival : uint8_t { none, star, hello };
constexpr unsigned landing_ms = 1800;
constexpr unsigned peek_ms = 2550;
constexpr unsigned hello_ms = 3000;

struct View {
    Arrival arrival = Arrival::none;
    unsigned arrival_ms = 0;
    Growth growth = Growth::sprout;
    Light light = Light::noon;
    Weather weather = Weather::clear;
    Moment moment = Moment::free;
    Mood mood = Mood::neutral;
    Gesture trace = Gesture::none;
    Game game = Game::none;
    Game replay = Game::none;
    Item item = Item::none;
    Item bag_item = Item::none;
    Item bag_above = Item::none;
    Item bag_below = Item::none;
    int bag_offset = 0;

    std::array<Point, 4> bubbles{};
    uint8_t bubble_mask = 0;
    uint8_t step = 0;
    uint8_t phase = 0;
    uint8_t visitor_kind = 0;
    uint8_t sun_slot = 0;
    unsigned mood_age = 0;
    unsigned scene_age = 0;
    unsigned thought_opacity = 32;
    unsigned bag_age = 0;
    unsigned sun_progress = 0;
    int tilt_x = 0;
    int tilt_y = 0;
    Point piece{};
    int note = -1;
    unsigned length = 2;
    int lane = 0;
    int pair = 0;
    unsigned golden = 0;
    bool falling_gold = false;
    bool asleep = false;
    bool tired = false;
    bool hat = false;
    bool glasses = false;
    bool beanie = false;
    bool scarf = false;
    bool wet = false;
    bool cream = false;
    bool marble = false;
    bool blanket = false;
    bool lantern = false;
    bool flower = false;
    bool seed = false;
    uint8_t cakes = 1;
    bool knows_balloon = false;
    bool packed_balloon = false;
    bool patch = false;
    bool hint = false;
    bool boat = false;
    bool bud = false;
    bool giving = false;
    uint8_t ripeness = 0;
    unsigned care_ms = 0;
    unsigned harvest_ms = 0;
    unsigned sparkle_ms = 0;
    unsigned mute_progress = 0;
    Seconds balloon_left = 0;
    unsigned balloon_lift_ms = 1000;
    unsigned balloon_bop_ms = 1000;
    bool sun = false;
    bool muted = false;
    bool mute_banner = false;
    bool hearts = false;
    bool hidden = false;
    bool off = false;
    bool visitor_loop = false;
    bool waving = false;
    std::array<std::optional<uint8_t>, heart_slots> rising_hearts{};
    std::optional<uint8_t> heart_burst;
    unsigned star_burst_ms = 0;
    Trick trick = Trick::none;
    unsigned trick_age = 0;
    int side = 0;
    int glance = 0;
    bool rematch = false;
    uint8_t firefly_mask = 0;
    std::array<Point, 3> fireflies{};
};

struct Signals {
    int x = 0;
    int y = 0;
    bool activity = false;
    bool moving = false;
    bool stroke = false;
    bool tickle = false;
    bool press = false;
    bool release = false;
    bool tap = false;
    Point from{};
    Point to{};
    bool shake = false;
    bool dizzy = false;
    bool blow = false;
    bool long_hide = false;
    bool rock = false;
    bool tilt_ready = false;
    unsigned rocks = 0;
};

class Gestures {
public:
    enum class Context { idle, activity, blanket };

    void begin_activity();
    Signals sample(Tick t, unsigned dt, const Senses& senses, Context context, bool touching_body);

private:
    void center();
    void reset_rocking();
    void rock_blanket(Tick t, int x, Signals& out);

    struct {
        int peak = 0;
        int direction = 0;
        Tick at = 0;
        unsigned changes = 0;
    } blanket_;

    std::optional<Tick> shake_at_, blow_at_, hide_at_, rock_at_;
    std::optional<Point> finger_;
    Point start_{}, previous_{};
    Tick finger_at_ = 0;
    Tick first_tap_ = 0;
    unsigned taps_ = 0;
    unsigned rocks_ = 0;
    unsigned quiet_ms_ = 0;
    Point neutral_{}, quiet_start_{}, quiet_mean_{};
    bool calibrating_ = true;
    bool locked_ = false;
    int rock_side_ = 0;
    int old_x_ = 0;
    int old_y_ = 0;
    int furthest_ = 0;
    std::optional<Point> stroke_origin_;
    int stroke_direction_ = 0;
    Tick stroke_at_ = 0;
    bool body_ = false;
    bool moved_ = false;
    bool caressed_ = false;
    bool shaking_ = false;
    bool dizzy_ = false;
    bool blowing_ = false;
    bool tucked_ = false;
};

class Session {
public:
    Session(Clock now, const Save& saved);
    Response update(Clock now, const Senses& senses);
    View view() const;
    Save save() const;
    const Record& state() const { return data_; }
    unsigned frame() const { return static_cast<unsigned>((data_.tick / 50) % 8'640'000); }

private:
    uint32_t random();
    void anchor_clock(Seconds local, bool approximate);
    void shift_clock(int32_t seconds);
    void begin_visit(Seconds absence);
    void choose_moment(bool can_hide);
    void refill();
    void remember(Gesture gesture);
    Seconds today() const;
    void ignore_need();
    void visit_day();
    void progress();
    void satisfy(Condition need);
    void react(Mood mood, Sound sound = Sound::none, bool hearts = false);
    void center_activity();
    void change_activity(Game game, bool rematch = false);
    void melody(const Signals& input);
    void ladybug(const Signals& input);
    void harvest(const Signals& input);
    void next_fruit();
    void start_trick(Trick trick, int side = 0);
    void advance_trick();
    bool touch_trick(const Signals& input, const View& visible);
    bool growth_due() const;
    void use(Item item);
    void taste(Item item, Mood mood, Sound sound);
    void finish_game();
    void decline();
    void game(const Signals& input, const Senses& senses, unsigned dt);
    void object(const Signals& input, unsigned dt);
    void touch(const Signals& input);
    void gesture(const Signals& input);
    void idle_trick();
    void release_fireflies();
    bool free_play() const;
    void tuck();
    void wake();
    void farewell(bool now);
    void weather(Seconds local);
    void first_meeting(const Signals& input, const Senses& senses, uint32_t elapsed);
    void place_sun(const Signals& input, const Senses& senses);
    bool item_visible(Item item) const;
    Item adjacent(Item item, int direction) const;
    void move_bag(const Signals& input, std::optional<Point> finger);
    int bag_offset() const;
    bool awake() const { return !data_.clock.asleep; }
    Light light() const;
    Seconds time() const { return data_.clock.observed_at; }
    Tick tick() const { return data_.tick; }

    Record data_;
    Gestures gestures_;
    Response response_{};
    uint32_t ms_ = 0;
    unsigned carry_ms_ = 0;
    std::optional<Seconds> local_;
    std::optional<Tick> sun_still_;
    std::optional<Tick> sleep_stroke_;
    std::optional<Tick> rest_at_;
    Chain caresses_, shakes_;
    std::array<std::optional<Tick>, heart_slots> strokes_{};
    size_t next_heart_ = 0;
    std::optional<Tick> wave_at_, balloon_lift_, balloon_bop_;
    Tick fireflies_at_ = 0;
    uint8_t fireflies_ = 0;
    bool performed_ = false;
    std::optional<Tick> care_at_, harvest_at_, hint_at_, patch_at_, sparkle_at_;
    unsigned mute_progress_ = 0;
    bool boat_played_ = false;
    Trick trick_ = Trick::none;
    Tick trick_at_ = 0;
    int side_ = 0;
    Tick glance_until_ = 0;
    int glance_ = 0;
    std::array<Bubble, 3> drifting_{};
    bool drifting_active_ = false;
    Tick last_draw_ = 0;
    unsigned sun_slot_ = 1;
    int tilt_x_ = 0;
    int tilt_y_ = 0;
    bool hidden_ = false;
    struct {
        std::optional<Point> start;
        int offset = 0;
        Tick released = 0;
        bool can_select = false;
    } scroll_;
    bool activity_press_ = false;
    bool off_ = false;
    bool fresh_ = true;
    bool touched_star_ = false;
    bool introducing_ = false;
    bool placing_sun_ = false;
    bool startup_save_ = false;
};

Save encode(const Record& record);
std::optional<Record> decode(const Save& bytes);

constexpr bool is_need(Moment m) { return m == Moment::thirst || m == Moment::hunger; }
constexpr bool is_invitation(Moment m) { return offered(m) != Game::none; }
constexpr bool has_thought(const View& v) {
    return (is_need(v.moment) || is_invitation(v.moment) || v.moment == Moment::cuddle || v.moment == Moment::bedtime) && v.item == Item::none && v.game == Game::none;
}
constexpr bool is_calm(Moment m) { return m >= Moment::sunbathe && m <= Moment::bedtime; }

constexpr Point bubble_position(unsigned index, Tick age) {
    const auto p = bubble_origins[index];
    const int drift = static_cast<int>((age / 100 + index * 6) % 24);
    const int y = p.y - static_cast<int>(age / 60);
    return {p.x + (drift < 12 ? drift : 24 - drift) - 6, y < 11 ? 11 : y};
}

} // namespace touig::detail
