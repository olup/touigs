#include "cactus.hpp"

#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <string_view>

namespace mousse::cactus {
namespace {

using Renderer::Material;
using Renderer::Object;

constexpr int unit = Renderer::FIXED_POINT_SCALE;
constexpr int soil_y = -48;
constexpr int ground_y = 55;
constexpr unsigned reaction_frames = 18;
constexpr unsigned wake_frames = 8;
constexpr unsigned burst_frames = 12;
constexpr unsigned star_frames = 11;
constexpr unsigned weather_frames = 180;
constexpr unsigned breeze_start = 20;
constexpr unsigned breeze_frames = 28;

struct Landscape {
    uint16_t sky;
    uint16_t ground;
    uint16_t shadow;
};

struct RainPalette {
    Landscape landscape;
    uint16_t cloud;
    uint16_t puddle;
    uint16_t drizzle;
    uint16_t drop;
    uint16_t ripple;
};

struct SnowPalette {
    Landscape landscape;
    uint16_t drift;
    uint16_t flake;
    uint16_t close_flake;
};

constexpr Landscape day_clear{0xf79b, 0xef19, 0xde35};
constexpr Landscape night_clear{0x31c9, 0x426b, 0x31a9};
constexpr Landscape day_summer{0xff59, 0xeed6, 0xd5f2};
constexpr Landscape day_clouds{0xcf1c, 0xe6f8, 0xce14};
constexpr RainPalette day_rain{{0xd71b, 0xc678, 0x9d95}, 0xb639, 0x9596, 0x9db7, 0x6cd5, 0xdf9d};
constexpr RainPalette night_rain{{0x21c9, 0x326b, 0x2188}, 0x322b, 0x3aed, 0x432f, 0x5c94, 0x9e39};
constexpr SnowPalette day_snow{{0xae1a, 0xe79e, 0xbebc}, 0xd71e, 0xf7df, 0xffff};
constexpr SnowPalette night_snow{{0x320c, 0x9559, 0x6415}, 0x7cd8, 0xa5fb, 0xdf9f};

const Landscape& landscape(const View& view) {
    switch (view.weather) {
        case Weather::rain: return (view.night ? night_rain : day_rain).landscape;
        case Weather::snow: return (view.night ? night_snow : day_snow).landscape;
        case Weather::partly_cloudy: return view.night ? night_clear : day_clouds;
        default: return view.night ? night_clear : view.summer ? day_summer : day_clear;
    }
}

struct Framing {
    int height;
    int distance;
    int effect_top;
};

constexpr Framing stage_framing[growth_stages] = {{15, 355, 23}, {38, 402, 20},
                                                 {74, 456, 20}, {86, 505, 18}};

struct BagItem {
    Action action;
    std::u32string_view label;
    std::optional<Consumable> stock = {};
};

constexpr BagItem bag_items[] = {{Action::berry, U"BAIE"}, {Action::water, U"EAU"},
                                 {Action::cake, U"GÂTEAU", Consumable::cake},
                                 {Action::soda, U"SODA", Consumable::soda}, {Action::heal, U"PANSEMENT"},
                                 {Action::blanket, U"COUVERTURE"}, {Action::bubbles, U"BULLES", Consumable::bubbles},
                                 {Action::hat, U"CHAPEAU"}};

auto bag_item(Action action) {
    return std::find_if(std::begin(bag_items), std::end(bag_items),
                        [action](const BagItem& choice) { return choice.action == action; });
}
constexpr Point bag_center{40, 32};
constexpr int bag_half_width = 27;
constexpr int bag_half_height = 24;
constexpr int bag_label_y = 61;
constexpr uint16_t bag_background = 0xeed6;

struct Ring {
    int y;
    int x;
    int rx;
    int rz;
    Material& material;
    int z = 0;
};

void shell(Object& object, std::initializer_list<Ring> profile, int sides = 12) {
    auto base = static_cast<uint16_t>(object.vertices.size());
    for (const auto& ring : profile) {
        for (int side = 0; side < sides; ++side) {
            const int angle = side * 360 / sides;
            object.addVertex({{ring.x + ring.rx * Renderer::lookupCosI(angle) / unit,
                               ring.y, ring.z + ring.rz * Renderer::lookupSinI(angle) / unit}});
        }
    }

    auto ring = profile.begin();
    for (size_t row = 1; row < profile.size(); ++row, ++ring, base += sides) {
        for (int side = 0; side < sides; ++side) {
            const auto next = (side + 1) % sides;
            object.addFace(base + side, base + next, base + next + sides, base + side + sides,
                           &ring->material);
        }
    }
}

void oval(Object& object, int x, int y, int z, int rx, int ry, Material& material) {
    constexpr int sides = 8;
    const auto base = static_cast<uint16_t>(object.vertices.size());
    for (int side = 0; side < sides; ++side) {
        const int angle = side * 360 / sides;
        object.addVertex({{x + rx * Renderer::lookupCosI(angle) / unit,
                           y + ry * Renderer::lookupSinI(angle) / unit, z}});
    }
    for (int side = 1; side < sides - 1; ++side) {
        object.addTriangle(base, base + side + 1, base + side, &material);
    }
}

void add_to(Renderer::Scene& scene, Object& object) {
    object.computeFlatNormals();
    object.calculateBoundingBox();
    scene.addObject(&object);
}

void box(Object& object, Vector3 center, Vector3 dimensions, Material& material) {
    const std::unique_ptr<Object> part(Primitives::createCube(dimensions.x, dimensions.y, dimensions.z, &material));
    const auto offset = static_cast<uint16_t>(object.vertices.size());
    for (auto vertex : part->vertices) {
        vertex.position = vertex.position + center;
        object.addVertex(vertex);
    }
    for (const auto& face : part->triangles) {
        object.addTriangle(offset + face.v1, offset + face.v2, offset + face.v3, face.material);
    }
}

void pixel(Frame& frame, int x, int y, uint16_t color) {
    if (x >= 0 && x < size && y >= 0 && y < size) frame[y * size + x] = color;
}

void sprite(Frame& frame, int left, int top, std::initializer_list<std::string_view> rows,
            std::array<uint16_t, 3> palette) {
    for (const auto row : rows) {
        for (size_t x = 0; x < row.size(); ++x) {
            if (row[x] == '.') continue;
            pixel(frame, left + static_cast<int>(x), top, palette[row[x] - '1']);
        }
        ++top;
    }
}

void item(Frame& frame, Action action, int x, int y) {
    const int left = x - 3;
    const int top = y - 3;
    switch (action) {
        case Action::berry:
            sprite(frame, left, top, {"...3...", "..33...", ".1121..", "112111.", "111111.", ".1111..", "..11..."},
                   {0xc30c, 0xf6b8, 0x660d});
            break;
        case Action::cake:
            sprite(frame, left, top, {"...3...", "..121..", ".11111.", "1121211", ".22222.", ".23232.", "..222.."},
                   {0xed14, 0xb388, 0xff8d});
            break;
        case Action::soda:
            sprite(frame, left, top, {"....33.", "...3...", ".11111.", ".21211.", "..222..", "..212..", "..222.."},
                   {0xff5d, 0x44da, 0xa616});
            break;
        case Action::water:
            sprite(frame, left, top, {"...1...", "...1...", "..121..", ".12231.", ".12331.", ".13331.", "..111.."},
                   {0x3c58, 0xb71e, 0x759c});
            break;
        case Action::sleep:
            sprite(frame, left, top, {"..11...", ".11....", "11.....", "11.....", "111...1", ".11111.", "..111.."},
                   {0xeed0});
            break;
        case Action::heal:
            sprite(frame, left, top, {"..111..", "..121..", "1112111", "1222221", "1112111", "..121..", "..111.."},
                   {0xef1b, 0xe50e});
            break;
        default: break;
    }
}

void rain_pixel(Frame& frame, Point point, const RainPalette& palette, uint16_t color) {
    if (point.x < 0 || point.x >= size || point.y < 0 || point.y >= size) return;
    auto& pixel = frame[point.y * size + point.x];
    if (pixel == palette.landscape.sky || pixel == palette.cloud ||
        pixel == palette.landscape.ground || pixel == palette.puddle) {
        pixel = color;
    }
}

void rain_streak(Frame& frame, Point tip, int length, const RainPalette& palette, uint16_t color) {
    for (int tail = 0; tail < length; ++tail) {
        rain_pixel(frame, {tip.x - tail / 3, tip.y - tail}, palette, color);
    }
}

void draw_rain(Frame& frame, const RainPalette& palette, unsigned tick) {
    constexpr int cloud_edge[] = {1, 2, 4, 6, 7, 7, 6, 4, 4, 6, 7, 8, 9, 9,
                                  8, 6, 4, 4, 6, 8, 9, 10, 10, 9, 7, 5, 3};
    for (int x = 0; x < size; ++x) {
        for (int y = 0; y < cloud_edge[x / 3]; ++y) {
            if (frame[y * size + x] == palette.landscape.sky) frame[y * size + x] = palette.cloud;
        }
    }

    for (unsigned drop = 0; drop < 18; ++drop) {
        const unsigned travel = tick + drop * 3;
        const int speed = 3 + static_cast<int>(drop % 2);
        const unsigned cycle = (ground_y + 12) / speed;
        const int y = static_cast<int>(travel % cycle) * speed - 7;
        const int column = static_cast<int>((drop * 37 + travel / cycle * 17) % (size + 12)) - 12;
        rain_streak(frame, {column + y / 3, y}, 4 + speed % 2, palette, palette.drizzle);
    }

    struct Puddle {
        Point center;
        int width;
        unsigned offset;
        unsigned period;
    };
    constexpr Puddle puddles[] = {{{12, 68}, 6, 0, 17}, {{68, 64}, 6, 7, 19}, {{59, 75}, 8, 12, 21}};
    for (const auto& puddle : puddles) {
        const auto [x, y] = puddle.center;
        for (int dy = -1; dy <= 1; ++dy) {
            const int width = puddle.width - std::abs(dy) * 2;
            for (int dx = -width; dx <= width; ++dx) {
                rain_pixel(frame, {x + dx, y + dy}, palette, palette.puddle);
            }
        }

        const int age = (tick + puddle.offset) % puddle.period;
        if (age < 7) {
            const int spread = age / 2 + 1;
            rain_pixel(frame, {x - spread, y}, palette, palette.ripple);
            rain_pixel(frame, {x + spread, y}, palette, palette.ripple);
            if (age < 3) rain_pixel(frame, {x, y - 2 + age}, palette, palette.ripple);
            else rain_pixel(frame, {x, y + 1}, palette, palette.ripple);
        } else {
            const int remaining = static_cast<int>(puddle.period) - age;
            rain_streak(frame, {x - remaining * 2, y - remaining * 6}, 8, palette, palette.drop);
        }
    }
}

void draw_snow(Frame& frame, const SnowPalette& palette, unsigned tick) {
    const auto sky = palette.landscape.sky;
    const auto ground = palette.landscape.ground;
    for (int x = 0; x < size; ++x) {
        const int brow = ground_y - 4 + Renderer::lookupSinI(6 * x) * 3 / unit;
        for (int y = brow; y < ground_y; ++y) {
            auto& out = frame[y * size + x];
            if (out == sky) out = y < ground_y - 1 ? palette.drift : ground;
        }
    }

    for (const Point bank : {Point{12, 67}, Point{66, 64}, Point{58, 75}}) {
        for (int dx = -5; dx <= 5; ++dx) {
            auto& out = frame[(bank.y + std::abs(dx) / 3) * size + bank.x + dx];
            if (out == ground) out = palette.drift;
        }
    }

    const auto flake_pixel = [&](int x, int y, uint16_t color) {
        if (x < 0 || x >= size || y < 0 || y >= size) return;
        auto& out = frame[y * size + x];
        if (out == sky || out == ground || out == palette.drift) out = color;
    };
    for (unsigned flake = 0; flake < 24; ++flake) {
        const bool near = flake % 3 == 0;
        const unsigned travel = tick * (near ? 2 : 1) + flake * 17;
        const unsigned age = travel % 144;
        const int column = static_cast<int>((flake * 37 + travel / 144 * 19) % (size + 8)) - 4;
        const int drift = Renderer::lookupSinI((age * 5 + flake * 47) % 360) * (near ? 6 : 3) / unit;
        const int x = column + drift;
        const int y = static_cast<int>(age / 2) - 5;
        flake_pixel(x, y, near ? palette.close_flake : palette.flake);
        if (near) flake_pixel(x + 1, y + 1, palette.flake);
        if (near && flake % 2 == 0) flake_pixel(x - 1, y + 1, palette.flake);
    }
}

void draw_clouds(Frame& frame, uint16_t sky, bool night, unsigned tick) {
    constexpr std::string_view cloud[] = {"......1111........", ".....111111.......",
                                          "..1111111111.111..", ".1111111111111111.",
                                          "111111111111111111", ".2222222222222222."};
    const uint16_t top = night ? 0x7c93 : 0xffdc;
    const uint16_t base = night ? 0x42ee : 0xbe7a;
    for (unsigned index = 0; index < 2; ++index) {
        const int left = static_cast<int>((tick / (5 + index * 2) + index * 26) % 70) - 18;
        const int y = 6 + static_cast<int>(index * 9);
        for (size_t row = 0; row < std::size(cloud); ++row) {
            for (size_t column = 0; column < cloud[row].size(); ++column) {
                const int x = left + static_cast<int>(column);
                if (x < 0 || x >= size || cloud[row][column] == '.') continue;
                auto& out = frame[(y + row) * size + x];
                if (out == sky) out = cloud[row][column] == '1' ? top : base;
            }
        }
    }
}

void draw_breeze(Frame& frame, const Landscape& colors, int age, bool night) {
    const uint16_t leaf = night ? 0x94ef : 0xad4b;
    const uint16_t edge = night ? 0x6bab : 0x954e;
    const auto set_leaf = [&](int x, int y, uint16_t color) {
        if (x < 0 || x >= size) return;
        auto& out = frame[y * size + x];
        if (out == colors.sky || out == colors.ground) out = color;
    };
    for (int seed = 0; seed < 3; ++seed) {
        const int travel = age - 3 * seed;
        if (travel < 0) continue;
        const int x = -6 + 4 * travel;
        const int y = 29 + seed * 12 + Renderer::lookupSinI(travel * 22 + seed * 51) * 4 / unit;
        set_leaf(x, y, leaf);
        set_leaf(x + 1, y + (travel / 3 % 2 == 0 ? 1 : -1), edge);
        set_leaf(x + 2, y, leaf);
    }
}

void decorations(Frame& frame, const View& view, unsigned tick) {
    const auto& colors = landscape(view);
    const auto [sky, ground, shadow] = colors;
    for (int y = ground_y; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            auto& out = frame[y * size + x];
            if (out != sky) continue;
            const int dx = x - 41;
            const int dy = y - (view.growth >= Growth::blossom ? 69 : 65);
            out = dx * dx + dy * dy * 16 < 18 * 18 ? shadow : ground;
        }
    }
    if (view.weather == Weather::rain) {
        draw_rain(frame, view.night ? night_rain : day_rain, tick);
    } else if (view.weather == Weather::snow) {
        draw_snow(frame, view.night ? night_snow : day_snow, tick);
    } else if (view.night) {
        item(frame, Action::sleep, 67, 12);
        pixel(frame, 12, 14, 0xe6b3);
        pixel(frame, 23, 8, 0xe6b3);
        pixel(frame, 56, 18, 0xe6b3);
    } else {
        sprite(frame, 65, 9, {"..111..", ".12221.", "1222221", "1222221", "1222221", ".12221.", "..111.."},
               {view.summer ? uint16_t{0xf62c} : uint16_t{0xf6d0}, 0xff16});
    }
    if (view.weather == Weather::partly_cloudy) draw_clouds(frame, sky, view.night, tick);
    if (view.breeze) draw_breeze(frame, colors, *view.breeze, view.night);
}

void draw_label(Frame& frame, std::u32string_view name) {
    struct Glyph { char32_t letter; std::array<uint8_t, 5> rows; int width = 3; };
    constexpr Glyph glyphs[] = {
        {U'A', {2, 5, 7, 5, 5}}, {U'Â', {2, 5, 7, 5, 5}}, {U'B', {6, 5, 6, 5, 6}},
        {U'C', {3, 4, 4, 4, 3}}, {U'D', {6, 5, 5, 5, 6}}, {U'H', {5, 5, 7, 5, 5}},
        {U'E', {7, 4, 6, 4, 7}}, {U'G', {3, 4, 5, 5, 3}}, {U'M', {17, 27, 21, 17, 17}, 5},
        {U'I', {7, 2, 2, 2, 7}}, {U'L', {4, 4, 4, 4, 7}}, {U'R', {6, 5, 6, 5, 5}},
        {U'N', {9, 13, 11, 9, 9}, 4}, {U'O', {2, 5, 5, 5, 2}}, {U'P', {6, 5, 6, 4, 4}},
        {U'S', {3, 4, 2, 1, 6}}, {U'T', {7, 2, 2, 2, 2}}, {U'U', {5, 5, 5, 5, 7}}, {U'V', {5, 5, 5, 5, 2}},
    };
    constexpr uint16_t ink = 0x29a8;
    constexpr int scale = 2;
    const auto get_glyph = [&](char32_t letter) {
        return std::find_if(std::begin(glyphs), std::end(glyphs),
                            [letter](const Glyph& g) { return g.letter == letter; });
    };
    int width = 0;
    for (const auto letter : name) {
        const auto glyph = get_glyph(letter);
        if (glyph != std::end(glyphs)) width += glyph->width * scale + 1;
    }
    int left = (size - width + 1) / 2;
    for (const auto letter : name) {
        const auto glyph = get_glyph(letter);
        if (glyph == std::end(glyphs)) continue;
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < glyph->width; ++col) {
                if (!(glyph->rows[row] & (1 << (glyph->width - 1 - col)))) continue;
                const int x = left + col * scale;
                const int y = bag_label_y + row * scale;
                pixel(frame, x, y, ink);
                pixel(frame, x + 1, y, ink);
                pixel(frame, x, y + 1, ink);
                pixel(frame, x + 1, y + 1, ink);
            }
        }
        if (letter == U'Â') sprite(frame, left + 1, bag_label_y - 4, {".11.", "1..1"}, {ink});
        left += glyph->width * scale + 1;
    }
}

void draw_bag_backdrop(Frame& frame) {
    for (int y = -bag_half_height; y <= bag_half_height; ++y) {
        for (int x = -bag_half_width; x <= bag_half_width; ++x) {
            const int shape = x * x * bag_half_height * bag_half_height +
                              y * y * bag_half_width * bag_half_width;
            if (shape <= bag_half_width * bag_half_width * bag_half_height * bag_half_height) {
                auto& color = frame[(bag_center.y + y) * size + bag_center.x + x];
                if (color == bag_background) color = 0xf79c;
            }
        }
    }
}

void heart(Frame& frame, int x, int y, bool large) {
    if (large) {
        sprite(frame, x - 3, y - 2, {".11.11.", "1211111", "1111111", ".11111.", "..111..", "...1..."},
               {0xec12, 0xff59});
    } else {
        sprite(frame, x - 2, y - 1, {".1.1.", "11111", ".111.", "..1.."}, {0xec12});
    }
}

void sparkle(Frame& frame, int x, int y, uint16_t color) {
    sprite(frame, x - 1, y - 1, {".1.", "111", ".1."}, {color});
}

constexpr uint16_t amber = 0xe50c;
constexpr uint16_t gold = 0xff70;

void rising_stars(Frame& frame, int age, int top) {
    for (const int side : {-1, 1}) {
        const int x = 40 + side * (17 + age / 2);
        const int y = top + 15 + side * 2 - age * 2;
        if (age < 5) {
            sprite(frame, x - 2, y - 2, {"..1..", "..1..", "11211", "..1..", "..1.."}, {amber, gold});
        } else if (age < 9) sparkle(frame, x, y, amber);
        else pixel(frame, x, y, 0xef16);
    }
}

void star_burst(Frame& frame, int age, int top) {
    for (const int side : {-1, 1}) {
        for (int ray = 0; ray < 5; ++ray) {
            const int radius = 3 + age + ray % 2 * age / 2;
            const int angle = ray * 72 + side * 18;
            const int x = 40 + side * 17 + Renderer::lookupCosI(angle) * radius / unit;
            const int y = top + 7 + side * 2 + Renderer::lookupSinI(angle) * radius / unit;
            if (age < 5) sparkle(frame, x, y, ray % 2 ? amber : gold);
            else pixel(frame, x, y, age < 8 ? gold : uint16_t{0xef16});
        }
    }
}

void wind_effect(Frame& frame, int age, int top, bool night) {
    const uint16_t color = night ? 0xbebc : 0x7db7;
    for (int curl = 0; curl < 3; ++curl) {
        const int travel = age - 2 * curl;
        if (travel < 0 || travel >= 13) continue;
        const int x = 5 + travel * 5 - 2 * curl;
        const int y = top + 11 + curl * 6 - travel / 3;
        sprite(frame, x, y, {"......1111..", "..........1.", "1111111111..", "........11.."}, {color});
    }
}

void bubble_effect(Frame& frame, int age, int top) {
    for (int bubble = 0; bubble < 5; ++bubble) {
        const int lift = age - 2 * bubble;
        if (lift < 0 || lift > 12) continue;
        const int x = 25 + bubble * 8 + Renderer::lookupSinI(26 * lift) * 4 / unit;
        const int y = top + 23 - lift * 2 - bubble;
        if (lift < 10) {
            sprite(frame, x - 2, y - 2, {".111.", "12..1", "1...1", "1..31", ".111."},
                   {0x749b, 0xffff, 0xecf5});
        } else sparkle(frame, x, y, 0x8edf);
    }
}

void gift_effect(Frame& frame, Action action, int age, int top) {
    const int mouth_y = top + 12;
    if (age < 7) {
        item(frame, action, 62 - age * 3, mouth_y - (action == Action::water ? 13 : age % 3));
        return;
    }

    const int step = age - 7;
    switch (action) {
        case Action::berry:
        case Action::cake:
            for (const int offset : {-1, 0, 1}) {
                const int x = 43 + offset * (step + 3);
                const int y = mouth_y - 4 - step / 2 + offset * offset * 3;
                pixel(frame, x, y, action == Action::berry ? 0xc30c : 0xb388);
                if (step < 5) pixel(frame, x + 1, y, action == Action::berry ? 0xf6b8 : 0xff8d);
            }
            if (step >= 4) heart(frame, 49, top + 12 - step, false);
            break;
        case Action::soda:
        case Action::water:
            for (unsigned drop = 0; drop < 3; ++drop) {
                const int x = 42 + (static_cast<int>(drop) - 1) * (step + 4);
                const int y = mouth_y - step - static_cast<int>(drop) * 4;
                if (action == Action::soda) {
                    sprite(frame, x, y, {".1.", "121", ".1."}, {0x44da, 0xff5d});
                } else {
                    pixel(frame, x, y + step * 2, 0x647b);
                    pixel(frame, x + 1, y + step * 2, 0x8e7d);
                }
            }
            break;
        case Action::heal:
            sparkle(frame, 48 + step, top + 12 - step, 0xe50e);
            sparkle(frame, 35 - step, top + 18 - step / 2, 0xf6d0);
            if (step >= 4) heart(frame, 46, top + 8 - step, false);
            break;
        default: break;
    }
}

void condition_hint(Frame& frame, Condition condition, int top, unsigned tick) {
    if (tick % 36 >= 17) return;
    constexpr int x = 70;
    const int y = top + 4 - static_cast<int>((tick % 36) / 5);
    switch (condition) {
        case Condition::hungry: item(frame, Action::berry, x, y); break;
        case Condition::thirsty: item(frame, Action::water, x, y); break;
        case Condition::tired: item(frame, Action::sleep, x, y); break;
        case Condition::sick: item(frame, Action::heal, x, y); break;
        default: break;
    }
}

void effects(Frame& frame, const View& view, unsigned tick) {
    const int top = stage_framing[static_cast<size_t>(view.growth)].effect_top;
    for (size_t i = 0; i < view.hearts.size(); ++i) {
        if (!view.hearts[i]) continue;
        const auto age = static_cast<int>(*view.hearts[i]);
        const int angle = 33 * age + 68 * static_cast<int>(i);
        heart(frame, 36 + static_cast<int>(i) * 3 + Renderer::lookupSinI(angle) * 4 / unit,
              top + 16 - age * 2, age < 5);
    }
    if (view.heart_burst) {
        const auto age = static_cast<int>(*view.heart_burst);
        for (int dot = 0; dot < 11; ++dot) {
            const int angle = dot * 360 / 11;
            const int spread = (dot % 3) + 6 + age * 2;
            heart(frame, 40 + Renderer::lookupCosI(angle) * spread / unit,
                  top + 15 - age / 2 + Renderer::lookupSinI(angle) * spread / unit, dot % 3 == 0);
        }
    }
    for (const auto age : view.stars) {
        if (age) rising_stars(frame, *age, top);
    }
    if (view.star_burst) star_burst(frame, *view.star_burst, top);
    if (view.rest != Rest::awake) {
        const unsigned waves = 3 - view.wake_step / 3;
        for (unsigned wave = 0; wave < waves; ++wave) {
            const int phase = (tick + wave * 6) % 18;
            sprite(frame, 48 + phase / 2, top + 4 - phase, {"111", ".1.", "111"},
                   {view.night ? uint16_t{0xbf3e} : uint16_t{0x66b2}});
        }
    }
    if (view.reaction) {
        const auto [action, age] = *view.reaction;
        switch (action) {
            case Action::shake: break;
            case Action::blow: wind_effect(frame, age, top, view.night); break;
            case Action::bubbles: bubble_effect(frame, age, top); break;
            case Action::hat: sparkle(frame, 51, top - static_cast<int>(age) / 2, gold); break;
            default: gift_effect(frame, action, age, top); break;
        }
    } else if (view.rest == Rest::awake) {
        condition_hint(frame, view.condition, top, tick);
    }
}

} // namespace

Cactus::Cactus() {
    camera_.setRotation(6, 0, 0);
    camera_.setFOV(50, size);
    camera_.nearPlane = 16;
    camera_.farPlane = 2'000;
    scene_.setCamera(&camera_);
    scene_.setBackcolor(day_clear.sky);
    scene_.setClearBuffer(true);
    scene_.setDirectionalLight(&sun_);
    scene_.setAmbientLight(&ambient_);
    build_bag_models();

    shell(pot_, {{soil_y + 2, 0, 1, 1, soil_},
                 {soil_y + 2, 0, 76, 58, rim_},
                 {soil_y + 7, 0, 82, 63, rim_},
                 {soil_y, 0, 89, 69, rim_},
                 {soil_y - 19, 0, 86, 66, rim_},
                 {soil_y - 24, 0, 78, 60, clay_},
                 {soil_y - 78, 0, 64, 47, clay_},
                 {soil_y - 84, 0, 55, 39, clay_}});
    add_to(scene_, pot_);

    constexpr int heights[] = {105, 161, 206, 228};
    constexpr int widths[] = {51, 60, 67, 86};
    for (size_t stage = 0; stage < plants_.size(); ++stage) {
        auto& plant = plants_[stage];
        const int h = heights[stage];
        const int w = widths[stage];
        const int d = 3 * w / 4;
        shell(plant.stem, {{h, 0, 1, 1, stem_},
                           {h - 8, 0, w * 3 / 5, d * 3 / 5, stem_},
                           {h - 28, 0, w * 9 / 10, d * 9 / 10, stem_},
                           {h / 2, 0, w, d, stem_},
                           {16, 0, w * 4 / 5, d * 4 / 5, stem_},
                           {0, 0, w * 2 / 3, d * 2 / 3, stem_}});
        if (stage >= 1) {
            shell(plant.stem, {{h - 24, -w - 20, 1, 1, bud_},
                               {h - 31, -w - 20, 17, 15, bud_},
                               {h - 51, -w - 18, 23, 18, bud_},
                               {h - 68, -w - 13, 23, 18, bud_},
                               {h - 80, -w + 7, 16, 13, bud_}}, 8);
        }
        if (stage >= 2) {
            shell(plant.stem, {{h - 57, w + 23, 1, 1, bud_},
                               {h - 64, w + 23, 16, 15, bud_},
                               {h - 83, w + 19, 23, 18, bud_},
                               {h - 101, w + 13, 23, 18, bud_},
                               {h - 112, w - 9, 18, 13, bud_}}, 8);
            const auto flower = [&](int x, int y, int z, int radius) {
                for (int petal = 0; petal < 5; ++petal) {
                    const int angle = 90 + petal * 72;
                    oval(plant.stem, x + Renderer::lookupCosI(angle) * radius / unit,
                         y + Renderer::lookupSinI(angle) * radius / unit, z,
                         radius * 3 / 4, radius * 3 / 4, petal_);
                }
                oval(plant.stem, x, y, z - 3, radius * 3 / 5, radius * 3 / 5, center_);
            };
            flower(w / 3, h - 4, -d - 4, 17);
            if (stage == 3) {
                flower(-w - 21, h - 25, -24, 13);
                flower(w + 24, h - 57, -24, 12);
            }
        }

        const int eye_y = h * 5 / 8;
        const int eye_z = -d;
        for (const int side : {-1, 1}) {
            const int eye_x = side * w * 37 / 100;
            oval(plant.eyes, eye_x, eye_y, eye_z, 8, 10, eye_);
            oval(plant.eyes, eye_x - 2, eye_y + 3, eye_z - 2, 2, 2, shine_);
            oval(plant.closed_eyes, eye_x, eye_y - 1, eye_z - 5, 9, 3, eye_);
            oval(plant.happy_face, eye_x, eye_y + 1, eye_z, 8, 4, eye_);
            oval(plant.tired_face, eye_x, eye_y - 2, eye_z - 9, 10, 4, eye_);
            oval(plant.sick_face, eye_x, eye_y + (side < 0 ? 1 : -2), eye_z - 4,
                 7, side < 0 ? 6 : 3, eye_);
            oval(plant.stem, side * w * 57 / 100, eye_y - 14, eye_z + 4, 9, 4, blush_);
            oval(plant.stem, side * w * 59 / 100, eye_y + 29, eye_z + 6, 3, 4, speck_);
        }
        oval(plant.eyes, 0, eye_y - 12, eye_z - 2, 4, 3, eye_);
        oval(plant.closed_eyes, 0, eye_y - 14, eye_z - 2, 3, 3, eye_);
        oval(plant.happy_face, 0, eye_y - 13, eye_z - 2, 7, 6, eye_);
        oval(plant.tired_face, 0, eye_y - 16, eye_z - 4, 4, 5, eye_);
        oval(plant.sick_face, 0, eye_y - 16, eye_z - 4, 6, 3, eye_);
        add_to(scene_, plant.stem);
        add_to(scene_, plant.eyes);
        add_to(scene_, plant.closed_eyes);
        add_to(scene_, plant.happy_face);
        add_to(scene_, plant.tired_face);
        add_to(scene_, plant.sick_face);
    }
}

void Cactus::build_bag_models() {
    static_assert(std::size(bag_items) == std::tuple_size_v<decltype(bag_models_)>);
    bag_camera_.setPosition(0, 0, -404);
    bag_camera_.setFOV(40, size);
    bag_camera_.nearPlane = 16;
    bag_camera_.farPlane = 2'000;
    bag_scene_.setCamera(&bag_camera_);
    bag_scene_.setBackcolor(bag_background);
    bag_scene_.setDirectionalLight(&bag_light_);
    bag_scene_.setAmbientLight(&bag_ambient_);

    auto& berry = bag_models_[0];
    berry.body.color = 0xd32f;
    berry.trim.color = 0xed14;
    berry.detail.color = 0x762c;
    shell(berry.mesh, {{33, 0, 5, 5, berry.trim}, {29, 0, 29, 26, berry.trim},
                       {12, 0, 44, 37, berry.body}, {-14, 0, 37, 31, berry.body},
                       {-43, 0, 8, 7, berry.trim}, {-45, 0, 1, 1, berry.trim}});
    box(berry.mesh, {0, 35, 0}, {8, 25, 8}, berry.detail);
    oval(berry.mesh, 16, 43, -4, 17, 7, berry.detail);

    auto& cake = bag_models_[2];
    cake.body.color = 0xc36a;
    cake.trim.color = 0xfc76;
    cake.detail.color = 0xe9cd;
    shell(cake.mesh, {{-5, 0, 1, 1, cake.body}, {-5, 0, 43, 42, cake.body},
                      {-14, 0, 41, 40, cake.body}, {-51, 0, 30, 30, cake.body},
                      {-56, 0, 1, 1, cake.body}}, 10);
    shell(cake.mesh, {{55, -7, 1, 1, cake.trim}, {37, -4, 23, 24, cake.trim},
                      {17, 0, 36, 36, cake.trim}, {1, 0, 48, 47, cake.trim},
                      {-10, 0, 42, 41, cake.trim}, {-12, 0, 1, 1, cake.trim}}, 10);
    shell(cake.mesh, {{61, 8, 1, 1, cake.detail, -11}, {55, 8, 10, 10, cake.detail, -11},
                      {45, 8, 12, 12, cake.detail, -11}, {37, 8, 1, 1, cake.detail, -11}}, 8);

    auto& soda = bag_models_[3];
    soda.body.color = 0x4599;
    soda.trim.color = 0xd75c;
    soda.detail.color = 0xf34f;
    shell(soda.mesh, {{40, 0, 1, 1, soda.trim}, {40, 0, 36, 35, soda.trim},
                      {32, 0, 38, 37, soda.body}, {18, 0, 37, 36, soda.body},
                      {-48, 0, 31, 31, soda.trim}, {-53, 0, 29, 29, soda.trim},
                      {-54, 0, 1, 1, soda.trim}});
    shell(soda.mesh, {{65, 17, 4, 4, soda.detail, -3}, {63, 17, 6, 6, soda.detail, -3},
                      {38, 9, 6, 6, soda.detail, -4}}, 8);
    oval(soda.mesh, -4, -4, -36, 15, 16, soda.trim);
    oval(soda.mesh, 1, -3, -38, 5, 10, soda.detail);

    auto& water = bag_models_[1];
    water.body.color = 0x349b;
    water.trim.color = 0x76bf;
    water.detail.color = 0xc75f;
    shell(water.mesh, {{65, 13, 1, 1, water.trim}, {43, 8, 12, 11, water.trim},
                       {17, 2, 24, 21, water.body}, {-9, 0, 41, 35, water.body},
                       {-32, 0, 40, 34, water.body}, {-50, 0, 26, 22, water.body},
                       {-57, 0, 1, 1, water.body}}, 10);
    oval(water.mesh, -12, -9, -34, 7, 11, water.detail);

    auto& bandage = bag_models_[4];
    bandage.body.color = 0xde10;
    bandage.trim.color = 0xff7b;
    bandage.detail.color = 0xb48b;
    shell(bandage.mesh, {{25, 0, 46, 1, bandage.body}, {20, 0, 54, 11, bandage.body},
                        {-20, 0, 54, 11, bandage.body}, {-25, 0, 46, 1, bandage.body}}, 20);
    for (const int side : {-1, 1}) {
        box(bandage.mesh, {0, 0, side * 11}, {36, 34, 8}, bandage.trim);
        for (const int x : {-37, 37}) {
            for (const int y : {-8, 8}) {
                box(bandage.mesh, {x, y, side * 8}, {6, 5, 4}, bandage.detail);
            }
        }
    }

    auto& blanket = bag_models_[5];
    blanket.body.color = 0x4cfa;
    blanket.trim.color = 0x9efe;
    blanket.detail.color = 0xffff;
    box(blanket.mesh, {0, 0, 0}, {85, 67, 25}, blanket.body);
    box(blanket.mesh, {0, 10, 12}, {84, 11, 5}, blanket.trim);
    box(blanket.mesh, {0, -17, 12}, {84, 11, 5}, blanket.trim);
    box(blanket.mesh, {0, 32, 0}, {85, 10, 27}, blanket.detail);

    auto& bubbles = bag_models_[6];
    bubbles.body.color = 0x7d7e;
    bubbles.trim.color = 0xf3b5;
    bubbles.detail.color = 0xea8f;
    shell(bubbles.mesh, {{48, 0, 30, 25, bubbles.trim}, {32, 0, 31, 26, bubbles.detail},
                         {28, 0, 35, 29, bubbles.body}, {-42, 0, 35, 29, bubbles.body},
                         {-48, 0, 28, 23, bubbles.body}, {-48, 0, 1, 1, bubbles.body}});
    oval(bubbles.mesh, -10, -5, -27, 8, 8, bubbles.trim);
    oval(bubbles.mesh, 9, 8, -27, 11, 11, bubbles.trim);

    auto& hat = bag_models_[7];
    hat.body.color = 0xeaaf;
    hat.trim.color = 0xfe55;
    hat.detail.color = 0xffbb;
    shell(hat.mesh, {{55, -12, 2, 2, hat.trim}, {31, -8, 13, 11, hat.body},
                     {-4, -3, 25, 21, hat.body}, {-25, 0, 42, 34, hat.trim},
                     {-34, 0, 43, 35, hat.trim}, {-35, 0, 1, 1, hat.trim}}, 12);
    oval(hat.mesh, -12, 52, -2, 10, 10, hat.detail);

    for (auto& model : bag_models_) {
        model.mesh.setPosition(0, 29, 0);
        add_to(bag_scene_, model.mesh);
    }
}

void Cactus::draw_bag(Action contents, unsigned age, std::optional<bool> stock) {
    const auto selected = bag_item(contents);
    const auto slot = static_cast<size_t>(selected - std::begin(bag_items));
    for (size_t i = 0; i < bag_models_.size(); ++i) {
        bag_models_[i].mesh.enabled = i == slot;
    }
    if (selected != std::end(bag_items)) {
        constexpr unsigned turn_frames = 80;
        const int phase = (age % turn_frames) * 360 / turn_frames;
        const int sway = Renderer::lookupSinI(phase);
        const bool bandage = contents == Action::heal;
        const int yaw = bandage ? 34 * sway / unit : 16 + phase;
        const int pitch = 13 + sway * 5 / unit;
        bag_models_[slot].mesh.setRotation(pitch, yaw, bandage ? -18 : 0);
    }
    bag_scene_.render();
    draw_bag_backdrop(frame_);
    if (selected != std::end(bag_items)) draw_label(frame_, selected->label);
    if (stock) {
        if (*stock) sprite(frame_, 68, 10, {".1.", "11.", ".1.", ".1.", "111"}, {0x29a8});
        else sprite(frame_, 68, 10, {".1.", "1.1", "1.1", "1.1", ".1."}, {0x8410});
    }
}

const Frame& Cactus::draw(const View& view, unsigned frame) {
    if (view.bag_item) {
        draw_bag(*view.bag_item, view.bag_age, view.bag_stock);
        return frame_;
    }
    const unsigned phase = frame % 36;
    const bool resting = view.rest != Rest::awake;
    const int droop = resting ? static_cast<int>(wake_frames - view.wake_step) : 0;
    const bool tired = view.condition == Condition::tired;
    const bool sick = view.condition == Condition::sick;
    const bool laughing = view.reaction && view.reaction->action == Action::shake;
    const bool blowing = view.reaction && view.reaction->action == Action::blow;
    const int reaction_age = view.reaction ? static_cast<int>(view.reaction->age) : -1;
    const bool happy = !resting && (laughing || (!blowing && reaction_age >= 6) || view.heart_burst);
    const bool blink = resting || (blowing && reaction_age < 7) || (!happy && (phase == 28 || phase == 29));
    int rock = Renderer::lookupSinI(phase * 10) * (resting || tired ? 1 : 3) / unit;
    if (laughing) rock = Renderer::lookupSinI(reaction_age * 112) * 7 / unit;
    if (blowing && reaction_age < 10) rock -= Renderer::lookupSinI(reaction_age * 18) * 12 / unit;
    if (view.breeze && !blowing && !laughing && !resting) {
        rock -= Renderer::lookupSinI(*view.breeze * 180 / (breeze_frames - 1)) * 6 / unit;
    }
    const int jump_age = view.heart_burst ? static_cast<int>(*view.heart_burst)
                                   : (laughing || blowing ? -1 : reaction_age - 7);
    const int hop = !resting && jump_age >= 0 && jump_age < 12
                        ? Renderer::lookupSinI(jump_age % 6 * 30) * (jump_age < 6 ? 23 : 15) / unit
                        : 0;
    int nod = 0;
    if (resting) {
        nod = -13 * droop / static_cast<int>(wake_frames);
    } else if (!happy) {
        switch (view.condition) {
            case Condition::tired: nod = -10 + Renderer::lookupSinI(phase * 10) * 5 / unit; break;
            case Condition::sick: nod = -6; break;
            case Condition::hungry: nod = Renderer::lookupSinI(phase * 20) * 4 / unit; break;
            default: break;
        }
    }
    const int turn = view.condition == Condition::thirsty && !resting && !happy ? 12 : 0;
    const auto current_stage = static_cast<size_t>(view.growth);
    const auto& framing = stage_framing[current_stage];
    camera_.setPosition(0, framing.height, -framing.distance);
    scene_.setBackcolor(landscape(view).sky);
    sun_.intensity = view.night ? 100 : view.weather == Weather::rain ? 126 : 156;
    ambient_.color = view.night ? Renderer::Color{134, 141, 163} : Renderer::Color{176, 179, 176};
    stem_.color = sick ? 0x858f : 0x6df0;
    pot_.setPosition(0, hop, 0);
    for (size_t i = 0; i < plants_.size(); ++i) {
        auto& plant = plants_[i];
        const bool current = i == current_stage;
        const auto* face = &plant.eyes;
        if (blink) face = &plant.closed_eyes;
        else if (happy) face = &plant.happy_face;
        else if (tired) face = &plant.tired_face;
        else if (sick) face = &plant.sick_face;
        for (auto* object : {&plant.stem, &plant.eyes, &plant.closed_eyes, &plant.happy_face,
                             &plant.tired_face, &plant.sick_face}) {
            object->enabled = current && (object == &plant.stem || object == face);
            if (!object->enabled) continue;
            object->setPosition(0, soil_y - 4 - 6 * droop / static_cast<int>(wake_frames) + hop, 0);
            object->setRotation(nod, 6 + rock + turn, rock);
        }
    }

    scene_.render();
    decorations(frame_, view, frame);
    if (view.wearing_hat) {
        sprite(frame_, 31 + rock / 3, framing.effect_top - 13 - hop / 5,
               {"..3.......", "..31......", "..111.....", "..1211....", "..11111...",
                ".1112211..", ".11111111.", "2222222222"}, {0xeaaf, 0xfe55, 0xffbb});
    }
    if (resting) {
        sprite(frame_, 30, 44 + static_cast<int>(view.wake_step) / 2,
               {".222222222222222222.", "21111111111111111112", "21113111113111131112",
                "21111111111111111112", ".211113111113111112.", "..2222222222222222.."},
               {0x4cfa, 0x9efe, 0xf7df});
    }
    effects(frame_, view, frame);
    return frame_;
}

void Playback::toggle_bag(unsigned frame) {
    bag_open_ = !bag_open_;
    bag_changed_at_ = frame;
}

size_t Playback::visible_items() const {
    return std::size(bag_items) - (preview_growth_.value_or(mechanics_.growth()) == Growth::sprout ? 1 : 0);
}

void Playback::bag_gesture(Point from, Point to, unsigned frame) {
    if (!bag_open_) return;
    const int dy = to.y - from.y;
    const int dx = to.x - from.x;
    if (std::abs(dy) >= 6 && std::abs(dy) > std::abs(dx)) {
        const auto count = visible_items();
        bag_index_ = (bag_index_ + (dy < 0 ? 1 : count - 1)) % count;
        bag_changed_at_ = frame;
    } else if (std::abs(dy) < 5 && std::abs(dx) < 5 &&
               std::abs(to.x - bag_center.x) <= bag_half_width &&
               to.y >= bag_center.y - bag_half_height && to.y < bag_label_y + 10) {
        const auto& item = bag_items[bag_index_];
        if (item.stock && !preview_condition_ && !mechanics_.available(*item.stock)) return;
        bag_open_ = false;
        act(item.action, frame);
    }
}

Playback::Playback(Seconds now, std::optional<CactusProgress> saved) : mechanics_(now, saved) {
    if (mechanics_.asleep()) rest_ = Rest::asleep;
}

void Playback::clear_preview() {
    preview_growth_.reset();
    preview_hat_.reset();
    bag_index_ = std::min(bag_index_, visible_items() - 1);
    preview_condition_.reset();
    weather_override_.reset();
    summer_preview_at_.reset();
}

std::optional<Season> Playback::scene_season() const {
    return summer_preview_at_ ? std::optional{Season::summer} : season_;
}

unsigned Playback::weather_frame(unsigned frame) const {
    return summer_preview_at_ ? frame - *summer_preview_at_ + weather_frames - 25 : frame;
}

Weather Playback::weather_at(unsigned frame) const {
    return weather_override_.value_or(seasonal_weather(weather_frame(frame) / weather_frames, scene_season()));
}

void Playback::care(Condition need) {
    if (!preview_condition_) {
        mechanics_.satisfy(need);
    } else if (*preview_condition_ == need) {
        preview_condition_.reset();
    }
}

bool Playback::GestureCharge::add(unsigned frame) {
    constexpr unsigned burst_threshold = 39;
    constexpr unsigned charge_per_gesture = 17;
    constexpr unsigned decay_per_frame = 2;
    const auto lost = std::min(frame - updated_at, burst_threshold) * decay_per_frame;
    value = value - std::min(value, lost) + charge_per_gesture;
    updated_at = frame;
    if (value < burst_threshold) return false;
    value = 0;
    return true;
}

void Playback::stroke(unsigned frame) {
    const bool recent_stroke = last_stroke_ && frame - *last_stroke_ < 15;
    last_stroke_ = frame;
    strokes_[heart_index_] = frame;
    heart_index_ = (heart_index_ + 1) % strokes_.size();
    if (rest_ == Rest::asleep && recent_stroke) {
        rest_ = Rest::waking;
        waking_at_ = frame;
        mechanics_.set_asleep(false);
    }
    if (heart_charge_.add(frame)) heart_burst_ = frame;
}

void Playback::shake(unsigned frame) {
    if (star_charge_.add(frame)) {
        star_burst_ = frame;
        shakes_.fill(std::nullopt);
        return;
    }
    shakes_[star_index_] = frame;
    star_index_ = (star_index_ + 1) % shakes_.size();
}

void Playback::act(Action action, unsigned frame) {
    if (rest_ == Rest::waking && frame - waking_at_ >= wake_frames) rest_ = Rest::awake;
    switch (action) {
        case Action::stroke:
            stroke(frame);
            return;
        case Action::sleep:
        case Action::blanket:
            rest_ = Rest::asleep;
            last_stroke_.reset();
            heart_charge_ = {};
            star_charge_ = {};
            star_burst_.reset();
            shakes_.fill(std::nullopt);
            mechanics_.set_asleep(true);
            if (preview_condition_ == Condition::tired) preview_condition_.reset();
            reaction_.reset();
            return;
        case Action::grow: {
            const auto stage = preview_growth_.value_or(mechanics_.growth());
            preview_growth_ = static_cast<Growth>((static_cast<unsigned>(stage) + 1) % growth_stages);
            bag_index_ = std::min(bag_index_, visible_items() - 1);
            return;
        }
        case Action::night:
            night_ = !night_.value_or(frame / 450 % 2 == 1);
            return;
        case Action::rain:
        case Action::snow: {
            const auto weather = action == Action::rain ? Weather::rain : Weather::snow;
            weather_override_ = weather_at(frame) == weather ? Weather::clear : weather;
            return;
        }
        case Action::summer:
            summer_preview_at_ = frame;
            weather_override_.reset();
            return;
        case Action::bruise:
            preview_condition_ = Condition::sick;
            reaction_.reset();
            return;
        case Action::next_condition: {
            const auto current = preview_condition_.value_or(Condition::well);
            const auto next = static_cast<Condition>((static_cast<unsigned>(current) + 1) %
                                                     static_cast<unsigned>(Condition::count));
            preview_condition_ = next == Condition::well ? std::nullopt : std::optional{next};
            reaction_.reset();
            return;
        }
        case Action::heal:
            if (preview_condition_ != Condition::sick) return;
            preview_condition_.reset();
            break;
        case Action::berry:
        case Action::cake:
        case Action::soda:
        case Action::water:
        case Action::bubbles: {
            if (rest_ != Rest::awake) return;
            const auto stock = bag_item(action)->stock;
            if (stock && !preview_condition_ && !mechanics_.consume(*stock)) return;
            if (action == Action::berry || action == Action::cake) care(Condition::hungry);
            if (action == Action::water || action == Action::soda) care(Condition::thirsty);
            break;
        }
        case Action::hat:
            if (visible_items() != std::size(bag_items)) return;
            if (preview_growth_) preview_hat_ = !preview_hat_.value_or(mechanics_.wearing_hat());
            else mechanics_.toggle_hat();
            break;
        case Action::shake:
            if (rest_ != Rest::awake) return;
            shake(frame);
            break;
        case Action::blow:
            if (rest_ != Rest::awake) return;
            break;
    }
    reaction_ = Event{action, frame};
}

View Playback::view(unsigned frame) const {
    View view;
    view.growth = preview_growth_.value_or(mechanics_.growth());
    view.wearing_hat = view.growth != Growth::sprout && preview_hat_.value_or(mechanics_.wearing_hat());
    view.rest = rest_ == Rest::waking && frame - waking_at_ >= wake_frames ? Rest::awake : rest_;
    if (view.rest == Rest::waking) view.wake_step = frame - waking_at_;
    view.night = night_.value_or(frame / 450 % 2 == 1);
    view.summer = scene_season() == Season::summer;
    view.weather = weather_at(frame);
    const auto local_frame = weather_frame(frame);
    const auto period = local_frame / weather_frames % 8;
    const auto phase = local_frame % weather_frames;
    if (view.summer && (view.weather == Weather::clear || view.weather == Weather::partly_cloudy) &&
        (period == 1 || period == 4) && phase >= breeze_start && phase < breeze_start + breeze_frames) {
        view.breeze = phase - breeze_start;
    }
    view.condition = preview_condition_.value_or(mechanics_.condition());
    if (bag_open_) {
        const auto& item = bag_items[bag_index_];
        view.bag_item = item.action;
        if (item.stock) view.bag_stock = preview_condition_ || mechanics_.available(*item.stock);
        view.bag_age = frame - bag_changed_at_;
    }
    if (reaction_ && frame - reaction_->at < reaction_frames) {
        view.reaction = Reaction{reaction_->action, frame - reaction_->at};
    }
    for (size_t i = 0; i < strokes_.size(); ++i) {
        if (strokes_[i] && frame - *strokes_[i] < 14) view.hearts[i] = frame - *strokes_[i];
    }
    for (size_t i = 0; i < shakes_.size(); ++i) {
        if (shakes_[i] && frame - *shakes_[i] < star_frames) view.stars[i] = frame - *shakes_[i];
    }
    if (heart_burst_ && frame - *heart_burst_ < burst_frames) view.heart_burst = frame - *heart_burst_;
    if (star_burst_ && frame - *star_burst_ < burst_frames) view.star_burst = frame - *star_burst_;
    return view;
}

} // namespace mousse::cactus
