#pragma once

#include "touig_model.hpp"

#include <Scene.hpp>

#include <cstdint>
#include <new>

namespace mousse::cactus {

bool cactus_contains(const touig::detail::View& view, unsigned frame, Point point);
Point balloon_center(const touig::detail::View& view, unsigned frame);
struct PlayTargets { Point paw, flower, hat; };
PlayTargets play_targets(const touig::detail::View& view, unsigned frame);

class Cactus {
public:
    Cactus();
    Cactus(const Cactus&) = delete;
    Cactus& operator=(const Cactus&) = delete;
    const Frame& draw(const touig::detail::View& view, unsigned frame, bool low_battery = false);

private:
    void render_mesh(Renderer::Object& object, Vector3 position, Vector3 rotation);
    void model(touig::detail::Item item, bool serving = false);
    void fit_glasses(int width);
    void fit_hat(bool beanie, int width);
    void fit_scarf(int width);
    void draw_scarf(Vector3 centre, Vector3 rotation, int width, int swing);
    void draw_props(const touig::detail::View& view, unsigned frame, Point mouth, Point rim);
    void draw_scene(const touig::detail::View& view, unsigned frame);
    void draw_bag(const touig::detail::View& view);

    // On the ESP32-S3, Jet clears both buffers with SIMD stores that round addresses down to
    // 16 bytes. The heap only aligns to 4 there, so an unaligned buffer corrupts its neighbours.
    struct Buffers {
        Frame frame;
        uint16_t depth[ZBUFFER_STRIDE(size) * size];
    };
    static_assert(sizeof(Frame) % 16 == 0);
    unsigned char storage_[sizeof(Buffers) + 15]{};
    Buffers& buffers_ = *new (storage_ + (-reinterpret_cast<uintptr_t>(storage_) & 15)) Buffers{};
    Frame& frame_ = buffers_.frame;
    Renderer::Camera camera_;
    Renderer::DirectionalLight sun_{{-120, 53, 0}, {255, 246, 227}, 156};
    Renderer::AmbientLight ambient_{{176, 179, 176}};
    Renderer::Material clay_{0xdbec};
    Renderer::Material rim_{0xf550};
    Renderer::Material soil_{0x8b29};
    Renderer::Material stem_{0x6df0};
    Renderer::Material bud_{0x8672};
    Renderer::Material body_{}, trim_{}, detail_{};
    Renderer::Material felt_{0xeaaf}, ribbon_{0xfe55}, pompom_{0xffbb};
    Renderer::Material petals_{0xf374}, pollen_{0xfed2};
    Renderer::Material bronze_{0x9b66}, brass_{0xe4ce}, glow_{0xff70};
    Renderer::Material black_{0x1082}, tint_{0x6e3e}, glint_{0xafff};
    Renderer::Material wool_{0xe987}, cuff_{0xfb2b}, yarn_{0xfe6d}, knit_{0x2496}, stripe_{0xa77b};
    Renderer::Object scarf_, tail_;
    Renderer::Object pot_, trunk_, left_, right_, item_, hat_, blossom_, lamp_, glasses_;
    Renderer::Scene scene_{frame_.data(), buffers_.depth, size, size};
    touig::detail::Item modeled_ = touig::detail::Item::none;
    bool serving_ = false;
    int hat_width_ = -1;
    int scarf_width_ = 0;
    int glasses_width_ = 0;
    int plant_width_ = 0;
    int plant_height_ = 0;
};

} // namespace mousse::cactus
