#include "touig.hpp"

namespace touig {

struct World::Impl {
    Frame frame;
    std::optional<Point> finger;
    unsigned phase = 0;
};

World::World(Clock, const Save&) : impl_(new Impl{}) {}
World::~World() = default;

bool World::readable(const Save& save) {
    return save.empty();
}

Response World::update(Clock, const Senses& senses) {
    impl_->phase = (impl_->phase + 1) % (mousse::size * 5);
    impl_->finger = senses.finger;
    Response response;
    response.redraw = true;
    response.sleep = senses.rest;
    if (senses.bag) response.sound = Sound::peekaboo;
    return response;
}

const Frame& World::draw(bool) {
    constexpr uint16_t colors[]{0xf800, 0x07e0, 0x001f, 0xffff};
    auto& frame = impl_->frame;
    const auto finger = impl_->finger.value_or(Point{-10, -10});
    for (int y = 0; y < mousse::size; ++y) {
        for (int x = 0; x < mousse::size; ++x) {
            uint16_t color = colors[x / (mousse::size / 4)];
            if (y == static_cast<int>(impl_->phase / 5)) color ^= 0xffff;
            if (x >= finger.x - 2 && x <= finger.x + 2 && y >= finger.y - 2 && y <= finger.y + 2) {
                color = 0;
            }
            frame[y * mousse::size + x] = color;
        }
    }
    return frame;
}

Save World::save() const {
    return {};
}

} // namespace touig
