#pragma once

#include "cactus_mechanics.hpp"
#include "game.hpp"

#include <Jet.hpp>

#include <array>
#include <optional>

namespace mousse::cactus {

enum class Rest { awake, asleep, waking };
enum class Action {
    stroke, berry, cake, soda, water, blanket, bubbles, hat, sleep, shake, blow, bruise, heal,
    grow, night, rain, snow, summer, next_condition
};
constexpr unsigned bag_item_count = 8;

struct Reaction {
    Action action;
    unsigned age;
};

struct View {
    Growth growth = Growth::sprout;
    Rest rest = Rest::awake;
    Condition condition = Condition::well;
    unsigned wake_step = 0;
    bool night = false;
    bool summer = false;
    Weather weather = Weather::clear;
    std::optional<unsigned> breeze;
    std::optional<Action> bag_item;
    std::optional<bool> bag_stock;
    unsigned bag_age = 0;
    bool wearing_hat = false;
    std::optional<Reaction> reaction;
    std::array<std::optional<unsigned>, 6> hearts;
    std::array<std::optional<unsigned>, 3> stars;
    std::optional<unsigned> heart_burst;
    std::optional<unsigned> star_burst;
};

class Cactus {
public:
    Cactus();
    const Frame& draw(const View& view, unsigned frame);

private:
    struct Plant {
        Renderer::Object stem;
        Renderer::Object eyes;
        Renderer::Object closed_eyes;
        Renderer::Object happy_face;
        Renderer::Object tired_face;
        Renderer::Object sick_face;
    };

    struct BagModel {
        Renderer::Object mesh;
        Renderer::Material body;
        Renderer::Material trim;
        Renderer::Material detail;
    };

    void build_bag_models();
    void draw_bag(Action contents, unsigned age, std::optional<bool> stock);

    Frame frame_{};
    uint16_t depth_[ZBUFFER_STRIDE(size) * size]{};
    Renderer::Camera camera_;
    Renderer::DirectionalLight sun_{{-120, 53, 0}, {255, 246, 227}, 156};
    Renderer::AmbientLight ambient_{{176, 179, 176}};
    Renderer::Material clay_{0xdbec};
    Renderer::Material rim_{0xf550};
    Renderer::Material soil_{0x8b29};
    Renderer::Material stem_{0x6df0};
    Renderer::Material bud_{0x8672};
    Renderer::Material petal_{0xebd3, nullptr, nullptr, true};
    Renderer::Material center_{0xfe6e, nullptr, nullptr, true};
    Renderer::Material eye_{0x21c6, nullptr, nullptr, true};
    Renderer::Material shine_{0xfffd, nullptr, nullptr, true};
    Renderer::Material blush_{0xecf1, nullptr, nullptr, true};
    Renderer::Material speck_{0xbed2, nullptr, nullptr, true};
    Renderer::Object pot_;
    std::array<Plant, growth_stages> plants_;
    Renderer::Scene scene_{frame_.data(), depth_, size, size};
    Renderer::Camera bag_camera_;
    Renderer::DirectionalLight bag_light_{{-120, 55, 0}, {255, 246, 232}, 166};
    Renderer::AmbientLight bag_ambient_{{163, 165, 169}};
    std::array<BagModel, bag_item_count> bag_models_;
    Renderer::Scene bag_scene_{frame_.data(), depth_, size, size};
};

class Playback {
public:
    explicit Playback(Seconds now = 0, std::optional<CactusProgress> saved = {});
    void advance(Seconds now) { mechanics_.advance(now); }
    void set_season(std::optional<Season> season) { season_ = season; }
    CactusProgress snapshot() const { return mechanics_.snapshot(); }
    unsigned revision() const { return mechanics_.revision(); }
    void clear_preview();
    void act(Action action, unsigned frame);
    bool bag_open() const { return bag_open_; }
    void toggle_bag(unsigned frame);
    void bag_gesture(Point from, Point to, unsigned frame);
    View view(unsigned frame) const;
    const Frame& draw(Cactus& cactus, unsigned frame) const { return cactus.draw(view(frame), frame); }

private:
    struct Event {
        Action action;
        unsigned at;
    };

    struct GestureCharge {
        bool add(unsigned frame);
        unsigned value = 0;
        unsigned updated_at = 0;
    };

    void stroke(unsigned frame);
    void shake(unsigned frame);
    void care(Condition need);
    size_t visible_items() const;
    std::optional<Season> scene_season() const;
    unsigned weather_frame(unsigned frame) const;
    Weather weather_at(unsigned frame) const;

    Mechanics mechanics_;
    std::optional<Growth> preview_growth_;
    std::optional<bool> preview_hat_;
    std::optional<Condition> preview_condition_;
    Rest rest_ = Rest::awake;
    size_t bag_index_ = 0;
    unsigned bag_changed_at_ = 0;
    bool bag_open_ = false;
    std::optional<bool> night_;
    std::optional<Season> season_;
    std::optional<Weather> weather_override_;
    std::optional<unsigned> summer_preview_at_;
    std::optional<Event> reaction_;
    std::array<std::optional<unsigned>, 6> strokes_;
    std::array<std::optional<unsigned>, 3> shakes_;
    size_t heart_index_ = 0;
    size_t star_index_ = 0;
    GestureCharge heart_charge_;
    GestureCharge star_charge_;
    std::optional<unsigned> last_stroke_;
    std::optional<unsigned> heart_burst_;
    std::optional<unsigned> star_burst_;
    unsigned waking_at_ = 0;
};

} // namespace mousse::cactus
