#include "cactus.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <string_view>

namespace mousse::cactus {
namespace {

using namespace touig::detail;
using Renderer::Material;
using Renderer::Object;
using MiniGame = touig::detail::Game;

constexpr int unit = Renderer::FIXED_POINT_SCALE;
constexpr int soil_y = -48;
constexpr int ground_y = 55;
constexpr uint16_t ink = 0x31c8;
constexpr uint16_t paper = 0xffbd;
constexpr uint16_t blush = 0xfcb6;
constexpr uint16_t honey = 0xfed2;
constexpr int camera_pitch = 6;
constexpr int camera_fov = 50;
const float focal_length = (size / 2.0f) / std::tan(camera_fov * (float(M_PI) / 360.0f));

struct Landscape { uint16_t sky, ground, shadow; };
struct RainPalette {
    Landscape landscape;
    uint16_t cloud, puddle, drizzle, drop, ripple;
};
struct SnowPalette {
    Landscape landscape;
    uint16_t drift, flake, close_flake;
};

constexpr Landscape morning{0xf6d8, 0xef19, 0xde35};
constexpr Landscape noon{0xf79b, 0xef19, 0xde35};
constexpr Landscape cloudy{0xcf1c, 0xe6f8, 0xce14};
constexpr Landscape evening{0xe5d8, 0xde16, 0xbcf1};
constexpr Landscape night{0x31c9, 0x426b, 0x31a9};
constexpr RainPalette day_rain{{0xd71b, 0xc678, 0x9d95}, 0xb639, 0x9596, 0x9db7, 0x6cd5, 0xdf9d};
constexpr RainPalette night_rain{{0x21c9, 0x326b, 0x2188}, 0x322b, 0x3aed, 0x432f, 0x5c94, 0x9e39};
constexpr SnowPalette day_snow{{0xae1a, 0xe79e, 0xbebc}, 0xd71e, 0xf7df, 0xffff};
constexpr SnowPalette night_snow{{0x320c, 0x9559, 0x6415}, 0x7cd8, 0xa5fb, 0xdf9f};

const Landscape& daylight(const View& view) {
    const bool dark = view.light == Light::night;
    if (view.weather == Weather::rain) return (dark ? night_rain : day_rain).landscape;
    if (view.weather == Weather::snow) return (dark ? night_snow : day_snow).landscape;
    if (view.light == Light::noon && view.weather == Weather::partly_cloudy) return cloudy;
    switch (view.light) {
        case Light::morning: return morning;
        case Light::noon: return noon;
        case Light::evening: return evening;
        case Light::night: return night;
    }
    return noon;
}

// Blend directly in the RGB565 frame. Weight is in thirty-seconds.
constexpr uint16_t mix565(unsigned a, unsigned b, unsigned weight) {
    constexpr unsigned rb = 0xf81f, g = 0x07e0;
    return uint16_t(((((a&rb)*(32-weight) + (b&rb)*weight) >> 5) & rb) |
                    ((((a&g)*(32-weight) + (b&g)*weight) >> 5) & g));
}

Landscape landscape(const View& v) {
    const auto& day = daylight(v);
    if (v.arrival != Arrival::hello || v.arrival_ms >= 900) return day;
    const unsigned k = v.arrival_ms * 32 / 900;
    return {mix565(night.sky, day.sky, k), mix565(night.ground, day.ground, k), mix565(night.shadow, day.shadow, k)};
}

struct RingShape {
    int y, x, rx, rz;
};

struct Ring {
    int y, x, rx, rz;
    Material& material;
    int z = 0;
};

Vector3 ring_vertex(RingShape ring, int angle, int z = 0) {
    return {ring.x + ring.rx * Renderer::lookupCosI(angle) / unit,
            ring.y, z + ring.rz * Renderer::lookupSinI(angle) / unit};
}

void shell(Object& object, std::initializer_list<Ring> profile, int sides = 10) {
    object.vertices.reserve(object.vertices.size() + profile.size() * sides);
    object.triangles.reserve(object.triangles.size() + (profile.size() - 1) * sides * 2);
    auto base = static_cast<uint16_t>(object.vertices.size());
    for (const auto& ring : profile) {
        for (int side = 0; side < sides; ++side) {
            object.addVertex({ring_vertex({ring.y, ring.x, ring.rx, ring.rz}, side * 360 / sides, ring.z)});
        }
    }
    auto ring = profile.begin();
    for (size_t row = 1; row < profile.size(); ++row, ++ring, base += sides) {
        for (int side = 0; side < sides; ++side) {
            const auto next = (side + 1) % sides;
            object.addFace(base + side, base + next, base + next + sides, base + side + sides, &ring->material);
        }
    }
}

struct PlantMesh {
    const RingShape* rings;
    int count, sides;
};

// The original four silhouettes, shared between drawing and touch projection.
// Only build the current stage in Jet. Reuse its buffers when growing or inflating.
struct Silhouette {
    int w, h;
    int d = 3 * w / 4;
    RingShape trunk[6] = {{h, 0, 1, 1}, {h - 8, 0, w * 3 / 5, d * 3 / 5},
                          {h - 28, 0, w * 9 / 10, d * 9 / 10}, {h / 2, 0, w, d},
                          {16, 0, w * 4 / 5, d * 4 / 5}, {0, 0, w * 2 / 3, d * 2 / 3}};
    RingShape left[5] = {{h - 24, -w - 20, 1, 1}, {h - 31, -w - 20, 17, 15},
                         {h - 51, -w - 18, 23, 18}, {h - 68, -w - 13, 23, 18}, {h - 80, -w + 7, 16, 13}};
    RingShape right[5] = {{h - 57, w + 23, 1, 1}, {h - 64, w + 23, 16, 15},
                          {h - 83, w + 19, 23, 18}, {h - 101, w + 13, 23, 18}, {h - 112, w - 9, 18, 13}};

    PlantMesh body() const { return {trunk, 6, 12}; }
    PlantMesh paw() const { return {left, 5, 8}; }
    PlantMesh arm() const { return {right, 5, 8}; }
};

void shape_plant(Object& object, PlantMesh mesh, Material& material) {
    const bool build = object.vertices.empty();
    if (build) {
        object.vertices.resize(mesh.count * mesh.sides);
        object.triangles.reserve((mesh.count - 1) * mesh.sides * 2);
    }
    for (int row = 0; row < mesh.count; ++row) {
        const int base = row * mesh.sides;
        for (int side = 0; side < mesh.sides; ++side) {
            object.vertices[base + side].position =
                ring_vertex(mesh.rings[row], side * 360 / mesh.sides);
            if (build && row + 1 < mesh.count) {
                const int next = (side + 1) % mesh.sides;
                object.addFace(base + side, base + next, base + next + mesh.sides, base + side + mesh.sides, &material);
            }
        }
    }
    object.computeFlatNormals();
    object.calculateBoundingBox();
}

void box(Object& object, int x, int y, int z, int w, int h, int d, Material& material) {
    const auto offset = static_cast<uint16_t>(object.vertices.size());
    for (const int front : {-1, 1}) {
        for (const Point p : {Point{-1, -1}, Point{1, -1}, Point{1, 1}, Point{-1, 1}}) {
            object.addVertex({{x + p.x * w / 2, y + p.y * h / 2, z + front * d / 2}});
        }
    }
    constexpr uint16_t faces[][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
                                     {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    for (const auto& f : faces) object.addFace(offset + f[0], offset + f[1], offset + f[2], offset + f[3], &material);
}

void prepare(Object& object) {
    object.computeFlatNormals();
    object.calculateBoundingBox();
}

// The bag and the worn hat share a profile. Put the pivot at the brim
// when worn, so it can tip without lifting off the head.
void party_hat(Object& hat, Material& felt, Material& ribbon, Material& pompom, bool worn) {
    shell(hat, {{62, -14, 2, 2, pompom}, {53, -13, 14, 13, pompom}, {42, -12, 8, 8, felt},
                {14, -5, 25, 21, ribbon}, {-1, -3, 29, 24, felt}, {-23, 0, 41, 34, ribbon},
                {-38, 0, 43, 36, felt}, {-39, 0, 1, 1, felt}}, worn ? 8 : 10);
    if (worn) {
        for (auto& vertex : hat.vertices) {
            auto& p = vertex.position;
            p = {p.x * 3 / 4, (p.y + 38) * 53 / 100, p.z * 3 / 4};
        }
    }
}

void blossom_mesh(Object& flower, Material& petals, Material& pollen) {
    // Shallow, faceted petals. Each has a raised tip and shares its rim
    // with the underside, so the complete flower costs 72 triangles.
    flower.vertices.reserve(48);
    flower.triangles.reserve(72);
    const auto petal = [&](int x, int y, int z, int radius, Material& material) {
        const auto base = static_cast<uint16_t>(flower.vertices.size());
        flower.addVertex({{x, y, z - 6}});
        flower.addVertex({{x, y, z + 6}});
        for (int i = 0; i < 6; ++i) {
            flower.addVertex({{x + radius * Renderer::lookupCosI(60 * i) / unit,
                               y + radius * Renderer::lookupSinI(60 * i) / unit, z}});
        }
        for (int i = 0; i < 6; ++i) {
            const int a = base + 2 + i, b = base + 2 + (i + 1) % 6;
            flower.addTriangle(base, b, a, &material);
            flower.addTriangle(base + 1, a, b, &material);
        }
    };
    for (int i = 0; i < 5; ++i) {
        const int angle = i * 72 + 90;
        petal(Renderer::lookupCosI(angle) * 16 / unit, Renderer::lookupSinI(angle) * 16 / unit,
              -3, 12, petals);
    }
    petal(0, 0, -10, 12, pollen);
    prepare(flower);
}

// A curved textile panel over the front half of the pot, with a folded
// top edge and alternating short and long ends along the bottom.
void drape(Object& cloth, Material& fabric, Material& stripe, Material& hem) {
    constexpr int columns = 11;
    constexpr int heights[] = {11, 10, 4, -7, -13, -23, -29};
    Material* bands[] = {&hem, &stripe, &fabric, &stripe, &fabric, &hem};
    for (int row = 0; row < int(std::size(heights)); ++row) {
        for (int col = 0; col < columns; ++col) {
            const int angle = 220 + 10 * col;
            const int y = soil_y + heights[row] - (row == 6 && col % 2 ? 6 : 0);
            const int depth = row ? 77 : 56;
            cloth.addVertex({ring_vertex({y, 0, 92, depth}, angle)});
            if (!row || !col) continue;
            const int i = row * columns + col;
            cloth.addFace(i - columns - 1, i - columns, i, i - 1, bands[row - 1]);
        }
    }
}

void pixel(Frame& frame, int x, int y, uint16_t color) {
    if (x >= 0 && x < size && y >= 0 && y < size) frame[y * size + x] = color;
}

void rect(Frame& frame, int x, int y, int w, int h, uint16_t color) {
    for (int dy = std::max(0, y); dy < std::min(size, y + h); ++dy) {
        const int left = std::clamp(x, 0, size);
        const int right = std::clamp(x + w, 0, size);
        std::fill(frame.begin() + dy * size + left, frame.begin() + dy * size + right, color);
    }
}

void line(Frame& frame, Point a, Point b, uint16_t color) {
    const int dx = std::abs(b.x - a.x);
    const int dy = std::abs(b.y - a.y);
    const int steps = std::max(dx, dy);
    if (!steps) {
        pixel(frame, a.x, a.y, color);
        return;
    }
    for (int i = 0; i <= steps; ++i) {
        pixel(frame, a.x + (b.x - a.x) * i / steps, a.y + (b.y - a.y) * i / steps, color);
    }
}

void disk(Frame& frame, Point p, int rx, int ry, uint16_t color) {
    for (int y = -ry; y <= ry; ++y) {
        for (int x = -rx; x <= rx; ++x) {
            if (x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry) pixel(frame, p.x + x, p.y + y, color);
        }
    }
}

void sprite(Frame& frame, int x, int y, std::initializer_list<std::string_view> rows,
            std::array<uint16_t, 4> palette, int scale = 1) {
    for (const auto row : rows) {
        for (size_t col = 0; col < row.size(); ++col) {
            if (row[col] == '.') continue;
            rect(frame, x + static_cast<int>(col) * scale, y, scale, scale, palette[row[col] - '1']);
        }
        y += scale;
    }
}

void star(Frame& f, Point p, uint16_t color = honey) {
    sprite(f, p.x - 2, p.y - 2, {"..1..", "..1..", "11111", "..1..", "..1.."}, {color});
}

void heart(Frame& f, Point p, int scale = 1) {
    sprite(f, p.x - 2 * scale, p.y - 2 * scale, {".1.1.", "12111", "11111", ".111.", "..1.."},
           {0xdaf0, 0xfdb8}, scale);
}

void sparkle(Frame& frame, int x, int y, uint16_t color) {
    sprite(frame, x - 1, y - 1, {".1.", "111", ".1."}, {color});
}

constexpr uint16_t amber = 0xe50c;
constexpr uint16_t gold = 0xff70;

void rising_stars(Frame& frame, int age, Point head) {
    for (const int side : {-1, 1}) {
        const int x = head.x + side * (17 + age / 2);
        const int y = head.y + 4 + side * 2 - age * 2;
        if (age < 5) {
            sprite(frame, x - 2, y - 2, {"..1..", "..1..", "11211", "..1..", "..1.."}, {amber, gold});
        } else if (age < 9) sparkle(frame, x, y, amber);
        else pixel(frame, x, y, 0xef16);
    }
}

void star_burst(Frame& frame, int age, Point head) {
    for (const int side : {-1, 1}) {
        for (int ray = 0; ray < 5; ++ray) {
            const int radius = 3 + age + ray % 2 * age / 2;
            const int angle = ray * 72 + side * 18;
            const int x = head.x + side * 17 + Renderer::lookupCosI(angle) * radius / unit;
            const int y = head.y - 4 + side * 2 + Renderer::lookupSinI(angle) * radius / unit;
            if (age < 5) sparkle(frame, x, y, ray % 2 ? amber : gold);
            else pixel(frame, x, y, age < 8 ? gold : uint16_t{0xef16});
        }
    }
}

void petting_heart(Frame& f, int x, int y, bool large) {
    if (large) {
        sprite(f, x - 3, y - 2, {".11.11.", "1211111", "1111111", ".11111.", "..111..", "...1..."},
               {0xec12, 0xff59});
    } else {
        sprite(f, x - 2, y - 1, {".1.1.", "11111", ".111.", "..1.."}, {0xec12});
    }
}

void petting_hearts(Frame& f, const View& v, int x) {
    constexpr int tops[] = {23, 20, 20, 18, 17};
    static_assert(std::size(tops) == growth_stages);
    const int top = tops[static_cast<unsigned>(v.growth)];
    for (size_t i = 0; i < v.rising_hearts.size(); ++i) {
        if (!v.rising_hearts[i]) continue;
        const int age = *v.rising_hearts[i];
        const int angle = 33 * age + 68 * int(i);
        petting_heart(f, x - 4 + int(i) * 3 + Renderer::lookupSinI(angle) * 4 / unit,
                      top + 16 - age * 2, age < 5);
    }
    if (!v.heart_burst) return;
    const int age = *v.heart_burst;
    for (int dot = 0; dot < 11; ++dot) {
        const int angle = dot * 360 / 11;
        const int spread = dot % 3 + 6 + age * 2;
        petting_heart(f, x + Renderer::lookupCosI(angle) * spread / unit,
                      top + 15 - age / 2 + Renderer::lookupSinI(angle) * spread / unit, dot % 3 == 0);
    }
}

void moon(Frame& f, Point p, int scale = 1, uint16_t color = honey) {
    sprite(f, p.x - 3 * scale, p.y - 3 * scale,
           {"..11...", ".11....", "11.....", "11.....", "111...1", ".11111.", "..111.."}, {color}, scale);
}

void marble(Frame& f, Point p, int r) {
    disk(f, p, r, r, 0x53b5);
    disk(f, {p.x - 1, p.y - 1}, r - 1, r - 1, 0x8df8);
    line(f, {p.x - r + 1, p.y}, {p.x + r - 1, p.y + 2}, 0xccfb);
    pixel(f, p.x - 1, p.y - 2, paper);
}

void snail(Frame& f, Point p, bool scared, int scale = 1) {
    const int x = p.x - 4 * scale;
    const int y = p.y - 3 * scale;
    if (scared) {
        sprite(f, x, y, {"..111....", ".12221...", "1223221..", "1231221..", "1222221..", ".11111..."},
               {0x9450, 0xdb10, honey}, scale);
    } else {
        sprite(f, x, y, {"..111..4.", ".122214.4", "122322444", "123124441", "122224444", ".4444444."},
               {0x9450, 0xdb10, honey, 0x6c92}, scale);
    }
}

void insect(Frame& f, Point p, unsigned kind, unsigned frame) {
    if (kind == 1) {
        snail(f, p, false);
        return;
    }
    if (kind == 0) {
        const int flap = static_cast<int>(frame % 2);
        disk(f, {p.x - 3, p.y - 3 - flap}, 3, 2, paper);
        disk(f, {p.x + 2, p.y - 3 + flap}, 3, 2, paper);
        sprite(f, p.x - 4, p.y - 1, {".12123..", "1121233.", ".12123..", "...1...."}, {honey, 0x8bc5, ink});
    } else {
        sprite(f, p.x - 4, p.y - 3, {"..111....", ".122211..", "12232211.", "1232221..", ".122311..",
                                      "..111...."}, {ink, 0xe38e, blush});
    }
}

void drop(Frame& f, Point p, int scale = 1) {
    sprite(f, p.x - 3 * scale, p.y - 3 * scale,
           {"...1...", "...1...", "..121..", ".12231.", ".12331.", ".13331.", "..111.."},
           {0x3c58, 0xb71e, 0x759c}, scale);
}

void bubble(Frame& f, Point p, int r, bool prize) {
    for (int y = -r; y <= r; ++y) {
        for (int x = -r; x <= r; ++x) {
            const int d = x * x + y * y;
            if (d <= r * r && d >= (r - 2) * (r - 2)) {
                pixel(f, p.x + x, p.y + y, x + y < 0 ? uint16_t{0x76bd} : uint16_t{0xacfa});
            }
        }
    }
    rect(f, p.x - r / 2, p.y - r / 2, 2, 2, paper);
    if (prize) star(f, p);
}

void paper_boat(Frame& f, Point p) {
    sprite(f, p.x - 5, p.y - 5, {"....1.....", "....11....", "...1211...", "...12211..", "..122221..",
           "1111111111", ".23323332.", "..222222..", "...1111..."}, {0x248e, paper, 0xf3b4});
}

void prickly_pear(Frame& f, Point p, unsigned phase, int scale = 1) {
    const uint16_t skin[] = {0, 0x9e27, 0xfcec, 0xfb51};
    sprite(f, p.x - 6 * scale, p.y - 7 * scale,
        {"...22..222..","....2122....","...111111...","..13333331..",".1344333331.",".1343332331.",
         ".1333233331.",".1333333231.",".1332333331.","..13333231..","..13333331..","...133331...","....1111...."},
        {0xb16a, 0x4ca9, skin[phase], 0xff99}, scale);
}

void embroidery(Frame& f, Point p, Growth stage) {
    if (stage == Growth::fruit) {
        sprite(f, p.x - 2, p.y - 3, {"1...1",".111.","23332","23332",".222."}, {0x970e, blush, 0xff8e});
        return;
    }
    const int x = p.x, y = p.y;
    line(f, {x, y}, {x, y+2}, 0xbff5);
    pixel(f, x-1, y-1, 0xbff5);
    pixel(f, x+1, y-1, 0xbff5);
    if (stage >= Growth::branch) line(f, {x-2,y}, {x,y+1}, 0xbff5);
    if (stage >= Growth::blossom) star(f, {x,y-1}, 0xfe55);
    if (stage >= Growth::bouquet) for (int dx : {-3,3}) pixel(f, x+dx, y, 0xf994);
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

void horizon(Frame& f, const View& v, unsigned frame, Point shadow_center) {
    const auto [sky, ground, shadow] = landscape(v);
    const bool dark = v.light == Light::night;
    for (int y = ground_y; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            auto& out = f[y * size + x];
            if (out != sky) continue;
            const int dx = x - shadow_center.x;
            const int dy = y - shadow_center.y;
            out = dx * dx + dy * dy * 16 < 18 * 18 ? shadow : ground;
        }
    }
    if (v.arrival == Arrival::hello) return;
    if (v.weather == Weather::rain) draw_rain(f, dark ? night_rain : day_rain, frame);
    else if (v.weather == Weather::snow) draw_snow(f, dark ? night_snow : day_snow, frame);
    else if (v.weather == Weather::partly_cloudy) draw_clouds(f, sky, dark, frame);

    if (v.weather != Weather::snow && v.weather != Weather::rain) {
        const auto fade = has_thought(v) && v.light != Light::morning ? v.thought_opacity : 0;
        if (dark) {
            if (fade < 32) moon(f, {68, 11}, 1, mix565(honey, sky, fade));
            for (const Point p : {Point{12, 13}, Point{22, 7}, Point{57, 14}}) pixel(f, p.x, p.y, honey);
        } else {
            if (fade == 32) return;
            const Point p = v.light == Light::morning ? Point{12, 16} :
                            v.light == Light::evening ? Point{68, 22} : Point{69, 10};
            sprite(f, p.x - 3, p.y - 3, {"..111..", ".12221.", "1222221", "1222221", "1222221", ".12221.", "..111.."},
                   {mix565(v.light == Light::evening ? 0xf510 : 0xf6d0, sky, fade), mix565(0xff16, sky, fade)});
        }
    }
}

// The loose ribbon runs behind the plant, so the pot and paws can cover it.
void draw_balloon(Frame& f, const View& v, unsigned frame, Point anchor) {
    const auto p = balloon_center(v, frame);
    const bool dark = v.light == Light::night;
    const int r = v.balloon_left < 2 * hour ? 4 : v.balloon_left < 5 * hour ? 5 : 6;
    const int flutter = Renderer::lookupSinI((frame % 60) * 6) * 3 / unit;
    const Point knot{p.x, p.y + r + 2};
    const Point bend{(p.x + anchor.x) / 2 - 3 + flutter, (knot.y + anchor.y) / 2 + 2};
    const uint16_t ribbon = dark ? 0xb4b3 : 0xa32d;
    line(f, knot, bend, ribbon);
    line(f, bend, anchor, ribbon);
    const uint16_t rim = dark ? 0x80e9 : 0xb12b;
    rect(f, knot.x - 1, knot.y, 3, 1, rim);
    disk(f, p, r, r + 1, rim);
    disk(f, {p.x, p.y - 1}, r - 1, r, dark ? 0xd1ce : 0xf24d);
    disk(f, {p.x - 1, p.y - 2}, r - 2, r - 2, dark ? 0xe291 : 0xfc10);
    rect(f, p.x - r + 3, p.y - r + 2, 2, 1, paper);
    pixel(f, p.x - r + 2, p.y - r + 3, paper);
}

// Each disc travels with its object, including both neighbours during a swipe.
constexpr uint16_t bag_disc(Item kind) {
    if (toy_game(kind) != MiniGame::none) return 0xcf7f; // sky
    switch (kind) {
        case Item::water: case Item::berry: case Item::blanket: return 0xdfbb; // mint
        case Item::cake: case Item::balloon: return 0xfeda; // peach
        default: return 0xe71f; // lilac
    }
}

void draw_label(Frame& frame, std::u32string_view name, int top = 66, uint16_t color = 0x29a8) {
    constexpr int scale = 2, center = 40;
    struct Glyph { char32_t letter; std::array<uint8_t, 5> rows; int width = 3; };
    static constexpr Glyph glyphs[] = {
        {U'A', {2, 5, 7, 5, 5}}, {U'Â', {2, 5, 7, 5, 5}}, {U'B', {6, 5, 6, 5, 6}},
        {U'C', {3, 4, 4, 4, 3}}, {U'D', {6, 5, 5, 5, 6}}, {U'H', {5, 5, 7, 5, 5}},
        {U'É', {7, 4, 6, 4, 7}}, {U'E', {7, 4, 6, 4, 7}}, {U'G', {3, 4, 5, 5, 3}}, {U'M', {17, 27, 21, 17, 17}, 5},
        {U'I', {7, 2, 2, 2, 7}}, {U'L', {4, 4, 4, 4, 7}}, {U'R', {6, 5, 6, 5, 5}},
        {U'N', {9, 13, 11, 9, 9}, 4}, {U'O', {2, 5, 5, 5, 2}}, {U'P', {6, 5, 6, 4, 4}},
        {U'S', {3, 4, 2, 1, 6}}, {U'T', {7, 2, 2, 2, 2}}, {U'U', {5, 5, 5, 5, 7}}, {U'V', {5, 5, 5, 5, 2}},
    };
    const auto get_glyph = [&](char32_t letter) {
        return std::find_if(std::begin(glyphs), std::end(glyphs),
                            [letter](const Glyph& g) { return g.letter == letter; });
    };
    int width = 0;
    for (const auto letter : name) {
        const auto glyph = get_glyph(letter);
        if (glyph != std::end(glyphs)) width += glyph->width * scale + 1;
    }
    int left = center - width / 2;
    for (const auto letter : name) {
        const auto glyph = get_glyph(letter);
        if (glyph == std::end(glyphs)) continue;
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < glyph->width; ++col) {
                if (!(glyph->rows[row] & (1 << (glyph->width - 1 - col)))) continue;
                const int x = left + col * scale;
                const int y = top + row * scale;
                rect(frame, x, y, scale, scale, color);
            }
        }
        if (letter == U'É') sprite(frame, left + 2, top - 4, {"..11", ".11.", "11.."}, {color});
        if (letter == U'Â') sprite(frame, left + 1, top - 4, {".11.", "1..1"}, {color});
        left += glyph->width * scale + 1;
    }
}

void eye(Frame& f, Point p, bool closed, bool happy, int gaze) {
    if (closed) {
        if (happy) sprite(f, p.x - 2, p.y - 1, {".111.", "1...1"}, {ink});
        else sprite(f, p.x - 2, p.y - 1, {"1...1", ".111."}, {ink});
    } else {
        sprite(f, p.x + gaze - 1, p.y - 2, {".1.", "111", "111", "111", ".1."}, {ink});
        pixel(f, p.x + gaze - 1, p.y - 1, paper);
    }
}

void shooting_star(Frame& f, Point soil, unsigned ms) {
    // The star starts in the upper left and curves down into the soil.
    const auto position = [&](int t) {
        const int q = std::clamp(t - 480, 0, int(landing_ms) - 480);
        const int span = landing_ms - 480;
        return Point{9 + (soil.x - 9) * q / span, 9 + (soil.y - 9) * q * q / (span * span)};
    };
    constexpr Point sky[]{{6,32},{27,22},{47,8},{57,29},{72,42},{17,41},{35,5},{65,23}};
    for (unsigned i = 0; i < std::size(sky); ++i) {
        const auto p = sky[i];
        if (ms > peek_ms && p.y < 24 && p.x > 14 && p.x < 66) continue;
        if ((ms / 160 + i * 5) % 19 == 0) star(f, p, 0xb61c);
        else pixel(f, p.x, p.y, i % 2 ? 0x94f8 : 0xe6db);
    }
    if (ms < landing_ms) {
        for (int i = 8; i > 0; --i) {
            const int age = int(ms) - 58*i;
            if (age <= 480) continue;
            const auto p = position(age);
            const auto q = position(age+58);
            line(f, p, q, i > 5 ? 0xa474 : i > 2 ? 0xf50e : honey);
            if (i % 3 == 0) pixel(f, p.x+3, p.y-1, paper);
        }
        const auto p = position(ms);
        if (ms < 300) star(f, p);
        else sprite(f, p.x-4, p.y-4, {"....1....","...121...","...121...",".1122211.",
            "122232221",".1122211.","...121...","...121...","....1...."}, {0xe50a,0xff6a,paper});
        return;
    }
    const int age = int(ms - landing_ms);
    if (age < 850) {
        for (int i = -3; i <= 3; ++i) {
            const int lift = 77 - std::abs(i)*9;
            const Point p{soil.x + i*age/90, soil.y - age*(850-age)/9000*lift/65};
            if (age < 580 && i%2) star(f, p, paper);
            else disk(f, p, 1, 1, honey);
        }
    }
    if (age < 320) return;
    const int rise = std::min(10, (age-320)/40);
    const int bob = age > 760 && (age/420)%3 == 0 ? 1 : 0;
    const Point head{soil.x, soil.y + 3 - rise - bob};
    // Two curious eyes peek above the rim. A generous tap anywhere works.
    for (int y = -7; y <= 6; ++y) {
        if (head.y+y > soil.y+1) break;
        for (int x = -10; x <= 10; ++x)
            if (x*x*49 + y*y*100 <= 4900)
                pixel(f, head.x+x, head.y+y, x < -5 ? 0x9670 : x > 5 ? 0x3c8b : 0x65ce);
    }
    if (rise < 7) return;
    const bool blink = age % 2900 > 2700;
    for (int side : {-1,1}) {
        eye(f, {head.x+4*side,head.y}, blink, false, 0);
        rect(f,head.x+6*side-1,head.y+3,3,1,blush);
    }
    if (age < 1300) return;
    draw_label(f, U"TOUCHE", 10, paper);
    const int y = 24 + int(ms/240 % 3);
    sprite(f, 36, y, {"11.....11",".11...11.","..11.11..","...111...","....1...."}, {honey});
}

void welcome(Frame& f, const View& v) {
    const auto age = v.arrival_ms;
    if (age < 1400) {
        for (int i = 0; i < 10; ++i) {
            const int t = int(age) - (i%3)*95;
            if (t <= 0 || t >= 1050) continue;
            const int dir = i%2 ? -1 : 1;
            const Point p{40+dir*(10+t*(i/2+2)/230), 44 - t*(1050-t)/9500 + (i/2)*4};
            if (t < 740) star(f,p,i%3 ? honey : paper);
            else pixel(f,p.x,p.y,0xe3ce);
        }
    }
    if (age >= 1050 && age < 2670) {
        draw_label(f,U"MOUSSE",7,v.light == Light::night ? paper : ink);
        if (age < 1900) {
            star(f,{10,12},blush);
            star(f,{70,12},blush);
        }
    }
}

void note_icon(Frame& f, Point p, uint16_t color, int scale = 1) {
    sprite(f, p.x - 3 * scale, p.y - 4 * scale,
           {"...11..", "...111.", "...1.11", "...1...", "...1...", ".111...", "1111...", ".11...."},
           {color}, scale);
}

void basket(Frame& f, Point p, int scale = 1) {
    sprite(f, p.x - 5 * scale, p.y - 4 * scale,
           {"...11111...", "..1.....1..", ".1.......1.", "12222222221", ".133333331.",
            ".123232321.", "..1323231..", "..1111111.."}, {0x8ac6, 0xff32, 0xed6b}, scale);
}

void ladybird(Frame& f, Point p, int scale = 1) {
    sprite(f, p.x - 4 * scale, p.y - 3 * scale,
           {"..1...1..", "...111...", ".1121211.", "123212221", "122212321", ".1211121.", "..11111.."},
           {ink, 0xf20b, paper}, scale);
}

void thought(Frame& f, const View& v, unsigned frame) {
    const int x = thought_center.x;
    const int y = thought_center.y + Renderer::lookupSinI((frame % 64) * 360 / 64) * 3 / (2 * unit);
    // Keep a small patch of sky for fading the icon and the cloud together.
    static_assert(thought_center.x >= 19 && thought_center.x + 10 < size &&
                  thought_center.y >= 9 && thought_center.y + 15 < size);
    constexpr int top[]    = {8,8,8,7,6,6,6,6,5,4,2};
    constexpr int bottom[] = {7,7,7,7,6,6,6,6,5,4,2};
    constexpr int w = 21, h = 17;
    uint16_t sky[w * h];
    if (v.thought_opacity < 32) {
        for (int i = 0; i < h; ++i)
            std::copy_n(&f[(y+i-8)*size+x-10], w, sky + i*w);
    }
    for (int dx = -10; dx <= 10; ++dx) {
        const int hi = y - top[std::abs(dx)], lo = y + bottom[std::abs(dx)];
        for (int row = hi; row <= lo + 1; ++row) {
            auto& out = f[row * size + x + dx];
            if (row > lo) out = mix565(out, ink, 5);
            else if (row == hi || row == lo || std::abs(dx) == 10) out = mix565(out, 0xffff, 26);
            else out = mix565(out, 0xffff, v.light == Light::night ? 16 : 13);
        }
    }
    // On the taller silhouettes the trail runs above the right flower.
    const bool tall = v.growth >= Growth::blossom;
    for (int dot = 0; dot < 2; ++dot) {
        const Point p = tall ? Point{x-13-5*dot, y+4+2*dot} : Point{x-8-5*dot, y+10+3*dot};
        const int r = 2 - dot;
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (dx*dx + dy*dy > r*r+1-dot) continue;
                auto& out = f[(p.y+dy)*size+p.x+dx];
                out = mix565(out, 0xffff, v.thought_opacity * 3 / 4);
            }
        }
    }
    switch (v.moment) {
        case Moment::cuddle:
            sprite(f, x-5, y-4, {".111...111.","11211.11111","12111111111","11111111111",
                   ".111111111.","..1111111..","...11111...","....111....",".....1....."}, {0xec12,0xff59});
            break;
        case Moment::bedtime:
            disk(f, {x,y}, 6, 6, night.sky);
            moon(f, {x,y});
            break;
        case Moment::thirst:
            sprite(f, x-4, y-5, {"....1....","....1....","...131...","..13331..","..13331..",
                   ".1323331.","132233331","132333331","133333331",".1333331.","..11111.."},
                   {0x3c58, 0xb71e, 0x759c});
            break;
        case Moment::hunger:
            sprite(f, x-5, y-6, {".....3333..",".....333...","....33.....","..1111111..",
                   ".112211111.","11221111111","11211111111","11111111111",".111111111.",
                   "..1111111..","...11111...","....111...."}, {0xc30c, 0xf6b8, 0x660d});
            break;
        case Moment::marble: marble(f, {x, y}, 5); break;
        case Moment::statues: snail(f, {x, y}, false); break;
        case Moment::melody: note_icon(f, {x, y}, 0x9a52); break;
        case Moment::ladybug: ladybird(f, {x, y}); break;
        case Moment::harvest: basket(f, {x, y}); break;
        case Moment::bubbles:
            bubble(f, {x + 3, y - 2}, 4, false);
            bubble(f, {x - 4, y + 3}, 3, false);
            break;
        default: break;
    }
    if (v.thought_opacity < 32) {
        for (int i = 0; i < w*h; ++i) {
            auto& out = f[(y-8+i/w)*size+x-10+i%w];
            out = mix565(sky[i], out, v.thought_opacity);
        }
    }
}

void marble_target(Frame& f, const View& v) {
    const int side = marble_side(v.step);
    const auto [x, y] = marble_goal;
    for (int dy = -marble_goal_half_height; dy <= marble_goal_half_height; ++dy) {
        const int outer = marble_goal_half_width + 5 - dy * dy / 3;
        const int inner = std::abs(dy) == marble_goal_half_height ? 1 : outer - 2;
        line(f, {x - 2 * side, y + dy}, {x + side * inner, y + dy}, 0xf6d1);
        line(f, {x + side * inner, y + dy}, {x + side * outer, y + dy}, 0xb3a7);
    }
}

constexpr int bite_ms = 300;
constexpr int inflate_ms = 450;

int boat_x(const View& v) {
    return puddle_center.x + std::clamp(v.tilt_x / 2, -26, 26);
}

void water_play(Frame& f, const View& v, unsigned frame) {
    const bool sailing = v.trick == Trick::boat;
    const int age = static_cast<int>(v.trick_age);
    const int remaining = (sailing ? 12'000 : 6'000) - age;
    const int radius = std::clamp(remaining / 25, 0, 34);
    disk(f, puddle_center, radius, radius / 7, 0x7597);
    disk(f, {40, 71}, radius, radius / 9, 0x9e5a);
    if (radius > 20) {
        rect(f, 16, 71, 5, 1, 0xcf3d);
        rect(f, 57, 72, 7, 1, 0xcf3d);
    }
    if (sailing) {
        const int x = boat_x(v);
        const int bob = Renderer::lookupSinI(int(frame % 42) * 360 / 42) * 2 / unit;
        const int progress = std::clamp(std::min(age, remaining), 0, 650);
        const Point boat{boat_dock.x + (x - boat_dock.x) * progress / 650, boat_dock.y + (3 + bob) * progress / 650};
        paper_boat(f, boat);
        if (progress == 650) rect(f, x - 5, boat.y + 4, 10, 1, paper);
    } else if (v.side && age < 1'250) {
        const int phase = age < 650 ? age : age - 650;
        const int x = 40 + (age < 650 ? v.side : -v.side) * 20;
        const int lift = Renderer::lookupSinI(std::min(phase, 600) * 180 / 600) * 10 / unit;
        for (int side : {-1, 1}) {
            disk(f, {x + side * (2 + phase / 70), 70 - lift}, 1, 2, 0x55bb);
            pixel(f, x + side * (2 + phase / 70), 69 - lift, paper);
        }
        rect(f, x - phase / 60, 72, 1 + phase / 30, 1, paper);
    }
}

Point cup_center(const View& v) {
    return {62 + std::clamp(v.tilt_x / 25, -3, 3), v.phase >= 3 ? 48 : 58};
}

void song_keys(Frame& f, const View& v, unsigned t) {
    constexpr uint16_t colors[]{0xd232, 0x3471, 0x4adb};
    for (int i = 0; i < 3; ++i) {
        const int x = lane_x(i);
        const bool singing = v.note == i;
        const int y = singing ? 61 : 68;
        disk(f, {x, y + 2}, 10, 8, 0x82e9);
        disk(f, {x, y}, 10, 8, singing ? honey : v.phase == 2 ? paper : 0xe6b8);
        note_icon(f, {x, y}, colors[i]);
        if (singing) {
            star(f, {x + 8, y - 9}, paper);
            star(f, {x - 9, y - 6});
        }
    }
    // A row of small beats fills one by one on the child's turn.
    for (unsigned i = 0; i < v.length; ++i) {
        const int y = 16 + int(i) * 7;
        disk(f, {7, y}, 3, 3, paper);
        if (i < v.step || (v.phase == 1 && i == v.step)) disk(f, {7, y}, 2, 2, 0x3c90);
    }
    if (v.phase == 2 && v.note < 0) {
        const int y = 49 + int(t / 6 % 3);
        for (int i = 0; i < 3; ++i)
            sprite(f, lane_x(i)-3, y, {"11...11",".11.11.","..111..","...1..."}, {0xca0e});
    }
}

void three_pots(Frame& f, const View& v, unsigned t) {
    for (int i = 0; i < 3; ++i) disk(f, {lane_x(i), 74}, 10, 2, 0xbcd0);
    for (int i = 0; i < 3; ++i) {
        int x = lane_x(i), y = 66;
        if (v.phase == 1 && (i == v.pair || i == v.pair + 1)) {
            const int direction = i == v.pair ? 1 : -1;
            const int progress = std::min(v.scene_age * 100 / swap_ms(v.rematch), 100u);
            const int arc = Renderer::lookupSinI(progress * 180 / 100);
            x += direction * 26 * progress / 100;
            y += (direction == 1 ? -13 : 4) * arc / unit;
        }
        if ((i == v.lane && (v.phase == 0 || v.phase == 4)) || (v.phase == 3 && i == v.pair)) {
            y -= v.phase == 0 ? std::clamp((1800 - int(v.scene_age)) / 20, 0, 16) : 16;
            if (i == v.lane) ladybird(f, {x, 69 - int(t/5%2)});
            else sprite(f,x-2,66,{"1...1",".1.1.","..1..",".1.1.","1...1"}, {0xab29});
        }
        sprite(f,x-10,y-7,{"..111111..","..122331..",".12223331.",".12223331.",".12223331.",
                         "1444444441","1222222221","1111111111"}, {0x9226,0xe4ac,0xbb47,0xfe32}, 2);
        if (v.phase == 2 && t % 24 < 16) star(f, {x, y-11}, 0xe4ce);
    }
}

void orchard(Frame& f, const View& v, unsigned t) {
    const auto fruit = [&](int x, int y, bool gold) {
        if (gold) sprite(f,x-4,y-4,{".....33..","....33...","..11111..",".1422221.",
            "142222221","122222221",".1222221.","..11111.."}, {0xb367,0xff65,0x5489,paper});
        else sprite(f,x-4,y-4,{"..33333..",".1313131.","142222221","142222221",
            ".1222221.",".1222221.","..12221..","...111..."}, {0xa108,0xf20e,0x4569,paper});
    };
    for (int i = 0; i < 3; ++i) {
        const int x = 28 + 12*i;
        const bool gold = v.rematch && i == 2;
        const bool done = gold ? v.golden > 0 : i < int(v.step - v.golden);
        disk(f, {x, 7}, 6, 6, paper);
        if (done) sprite(f, x-3, 5, {".....11","....11.","11.11..",".111...","..1...."},{0x346b});
        else fruit(x, 7, gold);
    }
    const int x = lane_x(v.lane);
    fruit(x, v.piece.y, v.falling_gold);
    if (v.piece.y > 15 && t % 12 < 7) pixel(f, x, v.piece.y-7, paper);
    basket(f, {v.piece.x, 70}, 2);
}

void gameplay(Frame& f, const View& v, unsigned t, Point pot_bottom, Point mouth) {
    if (v.trick == Trick::boat || v.trick == Trick::puddle) water_play(f, v, t);
    if (v.game == MiniGame::marble) {
        for (int i = 0; i < 3; ++i) disk(f, {13 + i * 5, 76}, 1, 1, i < v.step ? 0x9345 : 0xbcb0);
    }
    if (v.game == MiniGame::statues) {
        const int y = 70;
        const int steps = touig::detail::statue_steps(v.rematch);
        for (int step = 0; step <= steps; ++step) {
            const int x = 13 + step * 55 / steps;
            line(f, {x - 2, y + 3}, {x + 2, y + 3}, 0x8c4c);
        }
        const int dx = v.phase == 0 && v.scene_age % 600 < 420 ? 1 : 0;
        snail(f, {13 + v.step * 55 / steps + dx, y}, v.phase == 2, 1);
        line(f, {71, y + 5}, {71, y - 12}, 0x7290);
        sprite(f, 72, y - 12, {"12121", "21212", "12121", "21212"}, {paper, 0x686b});
        if (v.phase == 0) {
            const unsigned beats = std::min(v.scene_age / 500, 3u);
            for (unsigned beat = 0; beat <= beats; ++beat) {
                disk(f, {59 + static_cast<int>(beat) * 5, 39}, 1, 1, 0x8aaf);
            }
        }
    }
    if (v.game == MiniGame::melody) song_keys(f, v, t);
    if (v.game == MiniGame::ladybug) three_pots(f, v, t);
    if (v.game == MiniGame::harvest) orchard(f, v, t);
    if (v.game == MiniGame::bubbles || v.bubble_mask) {
        if (!v.bubble_mask) {
            if (t % 20 < 12) bubble(f, {68, 47}, 5, false);
        }
        for (size_t i = 0; i < v.bubbles.size(); ++i) {
            if (!(v.bubble_mask & (1u << i))) continue;
            bubble(f, v.bubbles[i], i == 3 ? 9 : 5 + static_cast<int>(i), i == 3);
            if (i == 1 && v.growth >= Growth::blossom) {
                disk(f, v.bubbles[i], 2, 2, 0xff4a);
                pixel(f, v.bubbles[i].x, v.bubbles[i].y - 1, paper);
            }
        }
    }
    if (v.item == Item::water) {
        if (v.phase >= 3) {
            const auto [x, y] = cup_center(v);
            line(f, mouth, {x - 3, y - 9}, 0xe26e);
            const int step = 9 - int(t % 10);
            pixel(f, mouth.x + (x - 3 - mouth.x) * step / 10, mouth.y + (y - 9 - mouth.y) * step / 10, paper);
        }
        if (v.mood == Mood::drink && v.mood_age < 850) {
            const int step = v.mood_age / 100;
            for (int i = -1; i <= 1; ++i) {
                const int dx = i * (step + 5);
                const int dy = step * 2 - 4 * (i + 1);
                pixel(f, mouth.x + dx, mouth.y + dy, 0x647b);
                pixel(f, mouth.x + dx + 1, mouth.y + dy, 0x8e7d);
            }
        }
        if (v.phase == 5) {
            for (const Point p : {Point{14, 69}, Point{62, 70}, Point{57, 74}}) {
                disk(f, p, 7, 2, 0x8df8);
                pixel(f, p.x + static_cast<int>(t % 5) - 2, p.y, paper);
            }
        }
    }
    if (v.mood == Mood::drink && v.item == Item::none && v.mood_age < 1200) {
        const int x = mouth.x + 11;
        line(f, {x, mouth.y + 4}, {x + 5, mouth.y - 4}, 0xe26e);
        star(f, {x+6, mouth.y-5}, paper);
    }
    if (v.item == Item::cake) {
        if (!v.phase) {
            if (t % 6 < 3) star(f, {66, 49});
        } else line(f, pot_bottom, {pot_bottom.x - 2, pot_bottom.y + 7}, 0xb48e);
    }
    // A successful roll or puff finishes with a bite. Keep the input timing unchanged.
    if (v.mood == Mood::eat) {
        const bool cake = v.item == Item::cake;
        const int age = v.mood_age;
        if (age >= bite_ms && age < 1200) {
            const int step = (age - bite_ms) / 100;
            for (int side : {-1, 0, 1}) {
                const int x = mouth.x + side * (step + 3);
                const int y = mouth.y - 4 - step / 2 + side * side * 3;
                pixel(f, x, y, cake ? 0xb388 : 0xc30c);
                if (step < 5) pixel(f, x + 1, y, cake ? 0xff8d : 0xf6b8);
            }
            if (step >= 4 && !v.hearts) petting_heart(f, mouth.x + 10, mouth.y - step, false);
        }
    }
    if (v.replay != MiniGame::none && v.game == MiniGame::none && v.item == Item::none) {
        const Point p = replay_center;
        disk(f, p, 8, 7, 0xff5b);
        switch (v.replay) {
            case MiniGame::marble: marble(f, p, 4); break;
            case MiniGame::statues: snail(f, p, false); break;
            case MiniGame::melody: note_icon(f, p, 0x9a52); break;
            case MiniGame::ladybug: ladybird(f, p); break;
            case MiniGame::harvest: basket(f, p); break;
            case MiniGame::bubbles: bubble(f, p, 5, false); break;
            case MiniGame::none: break;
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

void personality(Frame& f, const View& v, unsigned t, Point p) {
    if (v.boat) paper_boat(f, {boat_dock.x, boat_dock.y + int(t / 9 % 2)});
    if (v.moment == Moment::sip || v.moment == Moment::snack) {
        const int travel = std::clamp(int(v.scene_age) - 3000, 0, 1400);
        const Point tip{p.x + 19 - 19 * travel / 1400, p.y - 23 + 26 * travel / 1400};
        if (v.moment == Moment::sip) drop(f, tip, 1);
        else sprite(f, tip.x - 3, tip.y - 3, {"...11.",".2222.","232222","222222",".2222.","..22.."},
                    {0x660d, 0xc30c, paper});
    }
    if (v.moment == Moment::feather) {
        sprite(f, p.x + 3, p.y + 1, {".....11", "...1121", "..1121.", ".1121..", "1121...", ".11...."},
               {paper, 0xb4bd});
    }
    if (v.moment == Moment::visitor) {
        const auto angle = static_cast<int>(v.scene_age / 6 % 360);
        const Point pet = v.visitor_loop ? Point{40 + Renderer::lookupCosI(angle) * 25 / unit,
                                                 50 + Renderer::lookupSinI(angle) * 12 / unit}
                                         : Point{13 + static_cast<int>(t % 9) / 3, 61 - static_cast<int>(t % 4) / 2};
        insect(f, pet, v.visitor_kind, t);
    }
    if (v.moment == Moment::leaf) {
        draw_breeze(f, landscape(v), t % 22, v.light == Light::night);
        const int x = 51 + static_cast<int>(t % 23);
        const int y = 33 + Renderer::lookupSinI(static_cast<int>(t % 24) * 15) * 5 / unit;
        sprite(f, x, y, {".112.", "11122", ".122.", "2...."}, {0x9be9, 0x760a});
    }
    if (v.moment == Moment::sunbathe) {
        for (int i = 0; i < 3; ++i) star(f, {16 + i * 5, 32 + static_cast<int>((t + i) % 5)}, honey);
    }
    if (v.moment == Moment::rainwatch) {
        disk(f, {61, 64}, 9, 2, 0x8e39);
        pixel(f, 57 + static_cast<int>(t % 9), 64, paper);
    }
    if (v.moment == Moment::humming || v.mood == Mood::hum) {
        const int y = p.y - 3 - static_cast<int>(t % 10);
        sprite(f, 60, y, {"..111", "..1.1", "..1.1", "111.1", "11.11"}, {0x7c5b});
    }
    if (v.mood == Mood::dizzy || v.mood == Mood::hiccup) {
        for (int i = 0; i < 3; ++i) {
            const int angle = i * 120 + static_cast<int>(t % 24) * 15;
            star(f, {p.x + Renderer::lookupCosI(angle) * 17 / unit,
                     p.y - 13 + Renderer::lookupSinI(angle) * 4 / unit}, 0xf3cb);
        }
    }
    if (v.mood == Mood::goodbye) {
        const int y = p.y + 6 - static_cast<int>(t % 6);
        line(f, {p.x - 10, p.y + 9}, {p.x - 20, y}, 0x65af);
        disk(f, {p.x - 20, y - 1}, 3, 4, 0x75ed);
        line(f, {p.x - 25, y - 1}, {p.x - 25, y + 3}, 0xa616);
    }
    if (v.mood == Mood::blow || v.trace == Gesture::blow || v.mood == Mood::sneeze)
        wind_effect(f, v.mood_age / 100, p.y - 9, v.light == Light::night);
    petting_hearts(f, v, p.x);
    if (v.star_burst_ms) {
        star_burst(f, (v.star_burst_ms - 1) / 80, p);
    } else if (!v.heart_burst && (v.hearts || v.trace == Gesture::stroke)) {
        for (int i = 0; i < (v.hearts ? 7 : 3); ++i) {
            const int age = static_cast<int>(v.mood_age / 90);
            const int x = p.x + ((i * 13 + 19) % 49) - 24;
            const int y = p.y - 8 - (age + i * 6) % 19;
            heart(f, {std::clamp(x, 3, 76), std::clamp(y, 3, 76)});
        }
    } else if (v.mood == Mood::dance || v.trace == Gesture::shake || v.trace == Gesture::dizzy || v.trace == Gesture::tickle ||
               v.trace == Gesture::tilt || v.trace == Gesture::rock) {
        rising_stars(f, v.mood_age / 100, p);
    }
    if (v.asleep) {
        const int lean = std::clamp(v.tilt_x / 8, -4, 4);
        for (int i = 0; i < 2; ++i) {
            const int phase = static_cast<int>((t / 2 + i * 9) % 18);
            sprite(f, p.x + 13 + phase / 3 + lean, p.y - phase - 3,
                   {"1111", "..1.", ".1..", "1111"}, {v.light == Light::night ? uint16_t{0xc6ff} : uint16_t{0x6495}});
        }
    }
}

void sun_picker(Frame& f, const View& v) {
    f.fill(0x3a71);
    for (int i = 0; i < 4; ++i) {
        const Point p{11 + 19 * i, i == 1 || i == 2 ? 24 : 34};
        const bool current = i == v.sun_slot;
        disk(f, p, 9, 9, current ? uint16_t{0xff3a} : uint16_t{0x52d3});
        disk(f, p, 7, 7, i == 3 ? uint16_t{0x31c9} : static_cast<uint16_t>(0x986c + i * 0x0905));
        if (i == 3) moon(f, p);
        else {
            disk(f, {p.x, p.y + (i == 1 ? -1 : 2)}, 4, 4, honey);
            if (i != 1) line(f, {p.x - 5, p.y + 3}, {p.x + 5, p.y + 3}, 0x926b);
        }
    }
    const Point p{11 + 19 * v.sun_slot, v.sun_slot == 1 || v.sun_slot == 2 ? 37 : 47};
    sprite(f, p.x - 2, p.y, {"..1..", ".111.", "11111"}, {paper});
    const int roll = v.tilt_x / 18;
    line(f, {23, 57 - roll}, {57, 57 + roll}, 0x9898);
    line(f, {23, 58 - roll}, {57, 58 + roll}, paper);
    disk(f, {40 + v.tilt_x / 8, 53}, 3, 3, honey);
    rect(f, 21, 67, 38, 4, 0x6316);
    rect(f, 21, 67, static_cast<int>(38 * v.sun_progress / 2'000), 4, honey);
}

struct Pose {
    Vector3 position;
    Vector3 rotation;
};

struct PlantPose {
    Pose pot, plant;
    Vector3 camera;
    int width, height;
    bool floaty, hiding;
};

struct Rotation {
    float sine, cosine;

    explicit Rotation(int angle)
        : sine(Renderer::lookupSinI(angle) / float(unit)), cosine(Renderer::lookupCosI(angle) / float(unit)) {}

    void apply(float& a, float& b) const {
        const float previous = a;
        a = a * cosine - b * sine;
        b = previous * sine + b * cosine;
    }
};

Vector3 attached(const Pose& parent, Vector3 local) {
    float x = local.x, y = local.y, z = local.z;
    Rotation(parent.rotation.x).apply(y, z);
    Rotation(parent.rotation.y).apply(z, x);
    Rotation(parent.rotation.z).apply(x, y);
    return parent.position + Vector3{int(x), int(y), int(z)};
}

class Projection {
public:
    Projection(const PlantPose& plant, const Pose& pose)
        : offset_(pose.position - plant.camera), yaw_(pose.rotation.y), pitch_(pose.rotation.x), roll_(pose.rotation.z) {}

    Point operator()(Vector3 v) const {
        float x = v.x, y = v.y, z = v.z;
        pitch_.apply(y, z);
        yaw_.apply(z, x);
        roll_.apply(x, y);
        x += offset_.x;
        y += offset_.y;
        z += offset_.z;
        camera_pitch_.apply(y, z);
        const float scale = focal_length / static_cast<int>(z);
        return {size / 2 + static_cast<int>(static_cast<int>(x) * scale),
                size / 2 - static_cast<int>(static_cast<int>(y) * scale)};
    }

private:
    Vector3 offset_;
    Rotation yaw_, pitch_, roll_;
    Rotation camera_pitch_{-camera_pitch};
};



bool wears_beanie(const View& v) {
    return v.beanie;
}

bool wears_hat(const View& view) {
    return view.hat || view.beanie;
}

int pom_height(int width) { return 34 + width * 39 / 100; }

Pose paw_pose(const PlantPose& pose, const View& v, unsigned frame) {
    auto paw = pose.plant;
    if (v.waving) paw.position.y += 12 + Renderer::lookupSinI(int(frame % 10) * 36) * 10 / unit;
    return paw;
}

Vector3 flower_anchor(const PlantPose& pose, bool hat) {
    return {hat ? pose.width * 2 / 3 : pose.width / 3, pose.height - (hat ? 27 : 4), -3 * pose.width / 4 - 4};
}

Pose worn_hat(const PlantPose& pose, const View& v) {
    if (wears_beanie(v)) {
        const int age = v.trick == Trick::pompom ? int(std::min(v.trick_age, 900u)) : 900;
        const int bounce = std::abs(Renderer::lookupSinI(age * 540 / 900)) * (900 - age) / (unit * 65);
        const Vector3 base{0, pose.height - pose.width / 3 + bounce, -2};
        return {attached(pose.plant, base), pose.plant.rotation + Vector3{0, 0, 4 + bounce / 2}};
    }
    const int slide = v.trick == Trick::slipped_hat
        ? std::clamp(std::min(int(v.trick_age) - 200, 3600 - int(v.trick_age)), 0, 450) : 0;
    const auto mix = [slide](int a, int b) { return a + (b - a) * slide / 450; };
    const Vector3 base{mix(v.growth >= Growth::blossom ? -19 : -5, -pose.width * 37 / 100),
                       mix(pose.height - 9, pose.height * 5 / 8 - 7),
                       mix(-pose.width / 3, -pose.width * 3 / 4 - 20)};
    const int wobble = v.mood == Mood::blow && v.mood_age < 700
        ? Renderer::lookupSinI(v.mood_age * 360 / 700) * 8 / unit : 0;
    return {attached(pose.plant, base), pose.plant.rotation + Vector3{-5, 0, mix(6, 23) + wobble}};
}

Point hat_target(const PlantPose& pose, const View& v) {
    if (wears_beanie(v))
        return Projection(pose, worn_hat(pose, v))({-5, pom_height(pose.width), 0});
    return Projection(pose, worn_hat(pose, v))({-3, 17, -8});
}

PlantPose plant_pose(const View& v, unsigned frame) {
    const auto stage = static_cast<unsigned>(v.growth);
    struct Framing { int height, width, distance, camera_y, jump, rise; };
    constexpr Framing stages[] = {{105, 51, 355, 15, 35, 46}, {161, 60, 402, 38, 35, 42},
                                  {206, 67, 456, 74, 29, 33}, {228, 86, 505, 86, 21, 23},
                                  {244, 91, 525, 94, 19, 21}};
    static_assert(std::size(stages) == growth_stages);
    const auto& framing = stages[stage];
    const bool floaty = v.item == Item::cake && v.phase != 0;
    const int inflation = floaty ? std::clamp(int(v.scene_age) - bite_ms, 0, inflate_ms) : 0;
    const bool hiding = v.trick == Trick::hiding || v.arrival == Arrival::star;
    const bool joyful = v.mood == Mood::reunion || v.mood == Mood::cheer || v.mood == Mood::growth ||
                         v.mood == Mood::smile || v.mood == Mood::hiccup || v.mood == Mood::sneeze;
    const unsigned beat = v.mood_age / 30;
    int hop = joyful && v.mood_age < 650
        ? Renderer::lookupSinI(static_cast<int>(beat) * 9) * (v.mood == Mood::reunion ? framing.jump : 20) / unit : 0;
    if (v.heart_burst && !v.asleep) {
        const int age = *v.heart_burst;
        hop = Renderer::lookupSinI(age % 6 * 30) * (age < 6 ? 23 : 15) / unit;
    }
    if (floaty) {
        const int drift = Renderer::lookupSinI(static_cast<int>(frame % 72) * 5) * 7 / unit;
        hop = (framing.rise + drift - v.tilt_y / 18) * inflation / inflate_ms;
    }
    const bool playful = v.mood == Mood::laugh || v.mood == Mood::dance || v.mood == Mood::dizzy;
    const unsigned idle_time = v.tired ? frame / 2 : frame;
    const int phase = static_cast<int>(idle_time % 72) * 5;
    int sway = Renderer::lookupSinI(phase) * (v.asleep || v.tired ? 1 : 3) / unit;
    if (playful) sway = Renderer::lookupSinI(v.mood_age * 112 / 100) * 7 / unit;
    if (v.mood == Mood::blow && v.mood_age < 1000)
        sway -= Renderer::lookupSinI(v.mood_age * 180 / 1000) * 12 / unit;
    if (v.mood == Mood::eat && !floaty && !v.heart_burst && v.mood_age >= bite_ms && v.mood_age < bite_ms + 1200) {
        const int age = v.mood_age - bite_ms;
        hop = Renderer::lookupSinI(age % 600 * 180 / 600) * (age < 600 ? 23 : 15) / unit;
    }
    if (v.trick == Trick::pop) {
        const int jump = Renderer::lookupSinI(std::min(v.trick_age, 600u) * 180 / 600);
        hop = jump * framing.jump / unit;
        sway = -v.side * jump * 14 / unit;
    }
    if (v.trick == Trick::puddle && v.side && v.trick_age >= 650 && v.trick_age < 1250)
        sway = v.side * Renderer::lookupSinI((v.trick_age - 650) * 180 / 600) * 12 / unit;
    int nod = 0;
    if (v.asleep) {
        nod = -13;
        if (v.mood == Mood::stroke)
            nod -= Renderer::lookupSinI(std::min(v.mood_age, 1200u) * 180 / 1200) * 13 / unit;
    }
    else if (v.tired) nod = -10 + Renderer::lookupSinI(phase) * 5 / unit;
    else if (v.mood == Mood::drink) nod = Renderer::lookupSinI(v.mood_age * 360 / 600) * 5 / unit;
    else if (v.moment == Moment::hunger) nod = Renderer::lookupSinI(phase * 2) * 4 / unit;
    int turn = v.moment == Moment::thirst ? 12 : 0;
    if (v.game == MiniGame::melody && v.note >= 0) {
        const int beat = Renderer::lookupSinI(std::min(v.scene_age, 580u) * 180 / 580);
        sway = (1 - v.note) * 17 * beat / unit;
        if (v.note == 1) hop = beat * 34 / unit;
    }
    if (v.trick == Trick::boat) turn = (40 - boat_x(v)) / 2;
    if (v.game == MiniGame::marble) turn = (40 - v.piece.x) / 2;
    if (v.trick == Trick::tickled) turn = -v.side * 8;
    const bool crowded = has_thought(v);
    if (v.trick == Trick::tickled && v.trick_age > 480)
        hop -= int(std::min(v.trick_age - 480, 220u)) * 16 / 220;
    // With three flowers, a full jump and maximum tilt can otherwise
    // carry the outer petals beyond the edge of the display.
    const bool bouquet = v.growth >= Growth::bouquet;
    const int lean = sway - v.tilt_x / (crowded || bouquet ? 12 : 8);
    const int roll = bouquet ? std::clamp(lean, -18, 18) : lean;
    const int drift = bouquet ? 8 : floaty ? 4 : crowded ? 10 : 5;
    const int x = v.tilt_x / drift;
    const int swell = v.mood == Mood::growth ? static_cast<int>(std::min(v.mood_age, 600u)) / 25 - 24 : 0;
    const int emergence = v.arrival == Arrival::hello && v.arrival_ms < 400
        ? (400 - int(v.arrival_ms)) * (400 - int(v.arrival_ms)) / 4000 : 0;
    const int height = framing.height + swell - 8 * inflation / inflate_ms - emergence;
    PlantPose pose{{{x, floaty ? 0 : hop, 0}, {0, 0, -v.tilt_x / 13}},
                   {{x, soil_y - (v.asleep ? 10 : 4) + hop, 0},
                    {v.tilt_y / 11 + nod, 6 + sway + turn + v.tilt_x / 7, roll}},
                   {0, framing.camera_y, -framing.distance},
                   framing.width + 13 * inflation / inflate_ms - emergence/4, height, floaty, hiding};
    if (!hiding) {
        const Projection project(pose, pose.plant);
        const auto tip = project({0, height, -5});
        const int order = v.game == MiniGame::harvest ? 12 : 0;
        const int clearance = order + (wears_hat(v) ? 12 : stage >= 2 ? 7 : 2);
        int lower = std::max(0, clearance - tip.y) * 5;
        if (wears_hat(v)) {
            const Projection project_hat(pose, worn_hat(pose, v));
            const int top = wears_beanie(v) ? project_hat({-5, pom_height(pose.width) + 16, -3}).y
                                            : project_hat({-9, 53, -4}).y;
            lower = std::max(lower, (3 + order - top) * (framing.distance / 85 + 1));
        }
        if (floaty) pose.plant.position.y -= lower;
        else pose.camera.y += lower;
    }
    return pose;
}

constexpr int eye_offset(int width) { return width * 37 / 100; }
constexpr int glasses_depth = 8;
constexpr int glasses_lift = 5;

Point plant_head(const PlantPose& pose, const Projection& project) {
    return project({0, pose.height * 5 / 8, -3 * pose.width / 4});
}

// Keep the features in the same local coordinates as the sculpted head.
// Rasterize at LCD resolution so even a distant eye retains its glint.
Point face(Frame& f, const View& v, const PlantPose& pose, const Projection& project, unsigned frame) {
    const int w = pose.width, y = pose.height * 5 / 8, z = -3 * w / 4;
    const bool laugh = v.mood == Mood::laugh || v.mood == Mood::dance || v.mood == Mood::cheer ||
                       v.mood == Mood::reunion || v.mood == Mood::eat || v.heart_burst;
    const bool relaxed = v.mood == Mood::stroke || v.mood == Mood::scratch ||
                         (v.moment == Moment::sunbathe && frame % 28 < 15);
    const bool blinking = frame % 72 >= 56 && frame % 72 < 60;
    const bool closed = v.game == MiniGame::statues ? v.phase != 1 :
        v.asleep || (v.mood == Mood::blow && v.mood_age < 700) || v.mood == Mood::yawn ||
        v.mood == Mood::goodbye || relaxed || laugh || blinking;
    int gaze = v.tilt_x / 45;
    if (v.moment == Moment::hunger) gaze = 1;
    if (v.moment == Moment::leaf) gaze = static_cast<int>(frame / 6 % 5) - 2;
    if (v.mood == Mood::glance) gaze = frame % 22 < 11 ? -1 : 1;
    if (v.game == MiniGame::marble) gaze = (v.piece.x - 40) / 8;
    if (v.game == MiniGame::melody && v.note >= 0) gaze = v.note - 1;
    if (v.game == MiniGame::harvest) gaze = v.lane - 1;
    if (v.trick == Trick::boat) gaze = (boat_x(v) - 40) / 6;
    if (v.trick == Trick::puddle && v.side) gaze = v.trick_age < 650 ? v.side : -v.side;
    if (v.trick == Trick::slipped_hat) gaze = -1;
    if (v.glance) gaze = v.glance;
    for (const int side : {-1, 1}) {
        const auto cheek = project({side * w * 57 / 100, y - (v.glasses ? w * 36 / 100 : 14), z + 4});
        rect(f, cheek.x - 2, cheek.y, 4, 1, 0xecf1);
        const auto speck = project({side * w * 59 / 100, y + std::min(29, pose.height / 5), z + 6});
        pixel(f, speck.x, speck.y, 0xbed2);
        // Keep the eyes legible through the tinted lenses at 80 px.
        const auto center = project({side * eye_offset(w), y + (v.glasses ? glasses_lift : 0),
                                     z - (v.glasses ? glasses_depth : 0)});
        if (v.glasses && std::abs(v.tilt_x) >= 10) {
            const int glint = std::clamp(v.tilt_x / 20, -2, 2);
            pixel(f, center.x + glint, center.y - 2, paper);
            pixel(f, center.x + glint - 1, center.y - 1, 0xafff);
        }
        const bool wink = v.mood == Mood::grimace && side == 1;
        if (!closed && !wink && v.tired && v.mood == Mood::neutral)
            disk(f, center, 2, 1, ink);
        else eye(f, center, closed || wink, laugh || relaxed, std::clamp(gaze, -1, 1));
    }
    const auto mouth = project({0, y - (v.glasses ? 22 : 14), z - 2});
    const int mx = mouth.x, my = mouth.y;
    if (v.mood == Mood::yawn || v.mood == Mood::hiccup || laugh || v.mood == Mood::sneeze) {
        disk(f, mouth, 2, 2, ink);
        if (laugh) rect(f, mx - 1, my + 1, 3, 1, blush);
    } else if (v.item == Item::water && v.phase >= 3) {
        disk(f, mouth, 1, 1, ink);
    } else if (v.moment == Moment::thirst && !v.asleep) {
        sprite(f, mx - 2, my, {"11111", ".222.", "..2.."}, {ink, 0xed14});
    } else if (v.mood == Mood::grimace || v.mood == Mood::grumble) {
        sprite(f, mx - 2, my, {".111.", "1...1"}, {ink});
    } else if (v.asleep || (v.mood == Mood::blow && closed)) {
        disk(f, mouth, 1, 1, ink);
    } else {
        pixel(f, mx - 1, my, ink);
        pixel(f, mx, my + 1, ink);
        pixel(f, mx + 1, my, ink);
    }
    if (v.cream && !(v.item == Item::cake && v.scene_age < bite_ms)) {
        const bool tasting = v.item == Item::cake && v.scene_age < 2100;
        if (tasting && v.scene_age < 1500)
            sprite(f, mx - 4, my - 1, {".11...11.", "1111.1111", "..11111.."}, {paper});
        else sprite(f, mx + 1, my - 1, {".11.", "1111", ".11."}, {paper});
        if (tasting && v.scene_age >= 900) {
            const int reach = Renderer::lookupSinI((v.scene_age - 900) * 180 / 1200) * 3 / unit;
            disk(f, {mx - reach, my + 1}, 1, 1, 0xf3b4);
        }
    }
    return mouth;
}

bool in_triangle(Point p, Point a, Point b, Point c) {
    const auto cross = [](Point a, Point b, Point c) {
        return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    };
    const int winding = cross(a, b, c);
    if (!winding) return false;
    const int ab = cross(a, b, p), bc = cross(b, c, p), ca = cross(c, a, p);
    return winding > 0 ? ab >= 0 && bc >= 0 && ca >= 0 : ab <= 0 && bc <= 0 && ca <= 0;
}

bool on_plant_mesh(Point point, PlantMesh mesh, const Projection& project) {
    std::array<Point, 12> previous{}, current{};
    for (int row = 0; row < mesh.count; ++row) {
        for (int side = 0; side < mesh.sides; ++side) {
            current[side] = project(ring_vertex(mesh.rings[row], side * 360 / mesh.sides));
        }
        if (row) {
            for (int side = 0; side < mesh.sides; ++side) {
                const int next = (side + 1) % mesh.sides;
                if (in_triangle(point, previous[side], previous[next], current[next]) ||
                    in_triangle(point, current[next], current[side], previous[side])) return true;
            }
        }
        previous = current;
    }
    return false;
}

} // namespace

Point balloon_center(const View& v, unsigned frame) {
    if (Renderer::sin_table[90] == 0) Renderer::initializeTrigTables();
    const int swing = Renderer::lookupSinI((frame % 90) * 4) * 2 / unit;
    const int bob = Renderer::lookupSinI((frame % 72) * 5) * 2 / unit;
    const int gust = v.mood == Mood::blow && v.mood_age < 1200
        ? Renderer::lookupSinI(v.mood_age * 180 / 1200) * 7 / unit : 0;
    const int bop = static_cast<int>(v.balloon_bop_ms);
    const int bounce = Renderer::lookupSinI(bop * 540 / 1000) * (1000 - bop) / (100 * unit);
    const int lift = 1000 - static_cast<int>(v.balloon_lift_ms);
    const int drop = std::max(0, 12 - static_cast<int>(v.balloon_left / (hour / 2)));
    const int x = 12 + swing - v.tilt_x / 10 + gust + lift / 100;
    const int y = 31 + bob + drop + lift * lift / 56000 - bounce - gust / 2;
    return {std::clamp(x, 7, 23), std::max(9, y)};
}

PlayTargets play_targets(const View& v, unsigned frame) {
    if (Renderer::sin_table[90] == 0) Renderer::initializeTrigTables();
    const auto pose = plant_pose(v, frame);
    const Projection project(pose, pose.plant);
    const Projection paw(pose, paw_pose(pose, v, frame));
    return {paw({-pose.width - 18, pose.height - 49, -10}),
            project(flower_anchor(pose, wears_hat(v))), hat_target(pose, v)};
}

bool cactus_contains(const View& v, unsigned frame, Point point) {
    // Jet fills its trigonometry tables on the first draw; touches may come before.
    if (Renderer::sin_table[90] == 0) Renderer::initializeTrigTables();
    if (v.hidden || v.off || v.sun || v.bag_item != Item::none || v.game == MiniGame::bubbles) return false;
    if (has_thought(v) && on_thought(point)) return false;
    const auto pose = plant_pose(v, frame);
    const Projection pot(pose, pose.pot);
    const auto rim = pot({0, soil_y, -59});
    if (v.trick == Trick::hiding)
        return std::abs(point.x - rim.x) <= 21 && std::abs(point.y - rim.y) <= 19;
    if (point.y >= rim.y) return false;
    if (pose.hiding) {
        return std::abs(point.x - rim.x) <= 9 && point.y >= rim.y - 8;
    }
    const Projection plant(pose, pose.plant);
    const Projection paw(pose, paw_pose(pose, v, frame));
    // A child's finger is wider than the sprout (about 0.35 mm per pixel), so accept
    // touches up to 7 pixels around the plant.
    constexpr Point around[] = {{0, 0}, {-7, 0}, {7, 0}, {0, -7}, {0, 7}, {-5, -5}, {5, -5}, {-5, 5}, {5, 5}};
    const Silhouette shape{pose.width, pose.height};
    for (const auto offset : around) {
        const Point p{point.x + offset.x, point.y + offset.y};
        if (p.y >= rim.y) continue;
        if (on_plant_mesh(p, shape.body(), plant) ||
            (v.growth >= Growth::branch && on_plant_mesh(p, shape.paw(), paw)) ||
            (v.growth >= Growth::blossom && on_plant_mesh(p, shape.arm(), plant))) return true;
    }
    return false;
}

Cactus::Cactus() {
    scene_.setCamera(&camera_);
    scene_.setDirectionalLight(&sun_);
    scene_.setAmbientLight(&ambient_);
    scene_.setClearBuffer(true);
    shell(pot_, {{soil_y + 2, 0, 1, 1, soil_}, {soil_y + 2, 0, 76, 58, rim_},
                 {soil_y + 7, 0, 82, 63, rim_}, {soil_y, 0, 89, 69, rim_},
                 {soil_y - 19, 0, 86, 66, rim_}, {soil_y - 24, 0, 78, 60, clay_},
                 {soil_y - 78, 0, 64, 47, clay_}, {soil_y - 84, 0, 55, 39, clay_}}, 12);
    prepare(pot_);
    hat_.vertices.reserve(90);
    hat_.triangles.reserve(160);
    fit_hat(false, 0);
    scarf_.vertices.reserve(60);
    scarf_.triangles.reserve(100);
    box(tail_, 0, -18, 0, 19, 40, 8, knit_);
    box(tail_, 0, -22, 0, 20, 6, 10, stripe_);
    box(tail_, 0, -33, 0, 20, 5, 10, stripe_);
    for (int x : {-7, 0, 7}) box(tail_, x, -40, 0, 4, 8, 6, knit_);
    prepare(tail_);
    blossom_mesh(blossom_, petals_, pollen_);
    lamp_.vertices.reserve(80);
    lamp_.triangles.reserve(132);
    shell(lamp_, {{38, 0, 2, 2, brass_}, {29, 0, 37, 34, bronze_}, {19, 0, 30, 27, glow_},
                  {-2, 0, 35, 32, glow_}, {-23, 0, 29, 25, bronze_}, {-34, 0, 37, 33, brass_},
                  {-44, 0, 29, 28, bronze_}}, 8);
    box(lamp_, 0, 48, 0, 24, 5, 6, bronze_);
    box(lamp_, -10, 41, 0, 5, 15, 6, bronze_);
    box(lamp_, 10, 41, 0, 5, 15, 6, bronze_);
    prepare(lamp_);
    glasses_.vertices.reserve(74);
    glasses_.triangles.reserve(116);
    for (auto* object : {&pot_, &trunk_, &left_, &right_, &item_, &hat_, &blossom_, &lamp_, &glasses_, &scarf_, &tail_}) {
        object->enabled = object == &item_;
        scene_.addObject(object);
    }
    constexpr size_t bag_faces = 160;
    const auto queue_bound = std::max(bag_faces, pot_.triangles.size());
    item_.vertices.reserve(90);
    item_.triangles.reserve(queue_bound);
    // Prime the queue with its worst case. Each pass submits only one opaque
    // mesh and all authored vertices stay between the camera's clip planes.
    item_.addVertex({{-25, -25, 0}});
    item_.addVertex({{25, -25, 0}});
    item_.addVertex({{0, 25, 0}});
    item_.triangles.resize(queue_bound, {0, 1, 2, &body_});
    item_.cullingMode = Renderer::CullingMode::NO_CULLING;
    prepare(item_);
    camera_.setPosition(0, 0, -350);
    camera_.setFOV(camera_fov, size);
    camera_.nearPlane = 16;
    camera_.farPlane = 2'000;
    scene_.prepareFrame();
    item_.enabled = false;
    item_.cullingMode = Renderer::CullingMode::CULL_BACKFACES;
    item_.vertices.clear();
    item_.triangles.clear();
    // Also prime the shared transform buffer with the largest mesh.
    draw(View{}, 0);
}

void Cactus::render_mesh(Object& object, Vector3 position, Vector3 rotation) {
    object.setPosition(position);
    object.setRotation(rotation);
    object.enabled = true;
    scene_.render();
    object.enabled = false;
}

void Cactus::fit_hat(bool beanie, int width) {
    const int key = beanie ? width : 0;
    if (hat_width_ == key) return;
    hat_width_ = key;
    hat_.vertices.clear();
    hat_.triangles.clear();
    if (beanie) {
        const int h = pom_height(width);
        const int d = width * 4 / 5;
        shell(hat_, {{h + 16, -5, 6, 6, yarn_}, {h, -5, 17, 17, yarn_},
                     {h - 14, -5, 10, 10, wool_}, {h - 18, -3, width * 3 / 5, d * 3 / 5, wool_},
                     {22, 0, width - 6, d - 5, wool_}, {17, 0, width - 5, d - 4, cuff_},
                     {14, 0, width + 2, d + 2, cuff_}, {0, 0, width + 2, d + 2, wool_},
                     {-2, 0, 1, 1, wool_}});
    } else {
        party_hat(hat_, felt_, ribbon_, pompom_, true);
    }
    prepare(hat_);
}

void Cactus::fit_scarf(int width) {
    if (scarf_width_ == width) return;
    scarf_width_ = width;
    scarf_.vertices.clear();
    scarf_.triangles.clear();
    const int d = width * 3 / 4;
    shell(scarf_, {{12, 0, width - 9, d - 8, stripe_}, {9, 0, width + 3, d + 5, knit_},
                   {2, 0, width + 5, d + 6, stripe_}, {-3, 0, width + 5, d + 6, knit_},
                   {-10, 0, width + 2, d + 4, knit_}, {-12, 0, width - 10, d - 9, stripe_}});
    scarf_.cullingMode = Renderer::CullingMode::NO_CULLING;
    prepare(scarf_);
}

void Cactus::draw_scarf(Vector3 centre, Vector3 rotation, int width, int swing) {
    fit_scarf(width);
    render_mesh(scarf_, centre, rotation);
    scene_.setClearBuffer(false);
    const auto knot = attached({centre, rotation}, {width / 2, 0, -width * 3 / 4 - 7});
    render_mesh(tail_, knot, rotation + Vector3{0, 0, 12 + swing});
}

// Both the slowly turning bag model and the fitted pair use this mesh.
// Rebuild only as the head changes width. Reserve both buffers at startup.
void Cactus::fit_glasses(int width) {
    if (glasses_width_ == width) return;
    glasses_width_ = width;
    glasses_.vertices.clear();
    glasses_.triangles.clear();
    const int offset = eye_offset(width);
    const int radius = offset - 2;
    const int band = std::max(4, width / 13);
    for (int side : {-1, 1}) {
        const int x = side * offset;
        const int base = static_cast<int>(glasses_.vertices.size());
        for (int ring = 0; ring < 3; ++ring) {
            const int r = ring == 0 ? radius - band : radius;
            for (int i = 0; i < 8; ++i) {
                const int angle = i * 45 + 22;
                glasses_.addVertex({{x + r * Renderer::lookupCosI(angle) / unit,
                                       r * Renderer::lookupSinI(angle) / unit, ring == 2 ? 5 : -3}});
            }
        }
        const int centre = base + 24;
        glasses_.addVertex({{x, 0, -6}});
        for (int i = 0; i < 8; ++i) {
            const int a = base + i, b = base + (i + 1) % 8;
            glasses_.addTriangle(centre, b, a, i == 2 ? &glint_ : &tint_);
            glasses_.addFace(a, b, b + 8, a + 8, &black_);
            glasses_.addFace(a + 8, b + 8, b + 16, a + 16, &black_);
        }
        const int length = width * 4 / 5;
        box(glasses_, side * (offset + radius - 4), 4, length / 2, band, band, length, black_);
    }
    box(glasses_, 0, 4, -2, 17, band + 1, 7, black_);
    glasses_.cullingMode = Renderer::CullingMode::NO_CULLING;
    prepare(glasses_);
}

void Cactus::model(Item kind, bool serving) {
    if (modeled_ == kind && serving_ == serving) return;
    serving_ = serving;
    modeled_ = kind;
    item_.vertices.clear();
    item_.triangles.clear();
    switch (kind) {
        case Item::melody:
            body_.color = 0x9a94;
            trim_.color = 0xfbd4;
            box(item_, 9, 8, 0, 13, 88, 14, body_);
            box(item_, 24, 40, 0, 41, 22, 14, body_);
            box(item_, 40, 26, 0, 12, 14, 14, trim_);
            shell(item_, {{-12,-12,1,1,trim_},{-17,-12,22,18,trim_},{-32,-12,30,22,body_},
                          {-46,-12,19,15,body_},{-48,-12,1,1,body_}}, 8);
            break;
        case Item::statues:
            body_.color = 0xf40c;
            trim_.color = 0xfef1;
            detail_.color = 0x4d13;
            shell(item_, {{43,-9,1,1,trim_},{34,-9,23,19,trim_},{15,-9,36,29,body_},
                          {-14,-9,34,25,body_},{-25,-9,15,12,body_}}, 8);
            box(item_, -10, 9,-27, 24,21,8, trim_);
            box(item_, 0,-29,0, 108,15,33, detail_);
            box(item_, 41,-10,0, 22,36,28, detail_);
            for (int z : {-10,10}) box(item_,45,15,z,6,20,6, detail_);
            break;
        case Item::ladybug:
            body_.color = 0xf20b;
            trim_.color = 0x29a8;
            detail_.color = 0xffbd;
            shell(item_, {{36,0,2,2,body_},{29,0,26,27,body_},{10,0,45,41,body_},
                          {-13,0,48,42,body_},{-26,0,38,32,trim_},{-27,0,1,1,trim_}}, 8);
            box(item_, 0,-4,-39,40,31,20,trim_);
            for (int side : {-1,1}) {
                box(item_,side*10,1,-50,7,7,3,detail_);
                box(item_,side*26,19,4,13,9,13,trim_);
            }
            break;
        case Item::harvest:
            body_.color = 0xc36a;
            trim_.color = 0xfe10;
            shell(item_, {{10,0,1,1,body_},{10,0,55,38,trim_},{0,0,55,38,body_},
                          {-19,0,49,32,trim_},{-30,0,45,30,body_},{-40,0,39,26,body_},
                          {-41,0,1,1,body_}}, 9);
            for (int side : {-1,1}) box(item_,side*39,30,0,9,43,9,trim_);
            box(item_,0,52,0,86,9,9,trim_);
            break;
        case Item::patch:
            body_.color = 0xfe93;
            trim_.color = 0xebef;
            detail_.color = 0xa2e9;
            box(item_, 0, 0, 0, 119, 43, 8, body_);
            box(item_, 0, 0, -6, 48, 42, 6, trim_);
            for (int x : {-44, -33, 33, 44})
                for (int y : {-7, 7}) box(item_, x, y, -5, 5, 5, 4, detail_);
            break;
        case Item::balloon:
            body_.color = 0xf24d;
            trim_.color = 0xfc10;
            detail_.color = 0xff9a;
            shell(item_, {{60, 0, 1, 1, trim_}, {54, 0, 24, 24, trim_}, {38, 0, 38, 38, body_},
                          {16, 0, 41, 41, body_}, {-6, 0, 33, 33, body_}, {-28, 0, 6, 6, body_},
                          {-37, 0, 11, 11, body_}}, 10);
            box(item_, 0, -49, 0, 4, 27, 4, detail_);
            box(item_, -16, 40, -30, 8, 13, 6, detail_);
            break;
        case Item::berry:
            body_.color = 0xe20d;
            trim_.color = 0xfc32;
            detail_.color = 0x76ec;
            shell(item_, {{33, 0, 5, 5, trim_}, {29, 0, 29, 26, trim_}, {12, 0, 44, 37, body_},
                          {-14, 0, 37, 31, body_}, {-43, 0, 8, 7, trim_}, {-45, 0, 1, 1, trim_}});
            box(item_, 0, 35, 0, 8, 25, 8, detail_);
            shell(item_, {{52, 23, 1, 1, detail_}, {43, 15, 17, 8, detail_}, {37, 6, 2, 1, detail_}}, 6);
            break;
        case Item::water:
            body_.color = 0x45bc;
            trim_.color = 0x9efe;
            detail_.color = 0xf3b5;
            shell(item_, {{26, 0, 1, 1, trim_}, {26, 0, 40, 40, trim_}, {15, 0, 40, 40, body_},
                          {13, 0, 37, 37, body_}, {-36, 0, 29, 29, trim_}, {-42, 0, 27, 27, body_}}, 10);
            box(item_, 3, 41, 0, 8, 34, 8, detail_);
            box(item_, -9, 54, 0, 26, 8, 8, detail_);
            break;
        case Item::cake:
            body_.color = 0xc36a;
            trim_.color = 0xfc76;
            detail_.color = 0xfe6e;
            shell(item_, {{36, -4, 1, 1, trim_}, {24, -2, 26, 24, trim_}, {4, 0, 48, 47, trim_},
                          {-9, 0, 44, 42, body_}, {-15, 0, 42, 40, body_},
                          {-50, 0, 30, 30, body_}, {-52, 0, 1, 1, body_}}, 9);
            if (serving) break; // The bite has no lit candle.
            box(item_, 0, 40, 0, 9, 24, 9, detail_);
            shell(item_, {{70, 5, 1, 1, detail_}, {58, 0, 9, 8, detail_}, {49, 0, 1, 1, detail_}}, 6);
            break;
        case Item::bubbles:
            body_.color = 0x5c39;
            trim_.color = 0xf3b5;
            detail_.color = 0xbbdf;
            shell(item_, {{52, 0, 1, 1, trim_}, {52, 0, 29, 23, trim_}, {31, 0, 29, 23, detail_},
                          {22, 0, 38, 30, body_}, {-42, 0, 38, 30, body_}, {-46, 0, 32, 25, body_}}, 8);
            shell(item_, {{14, -5, 1, 1, detail_, -31}, {-3, -5, 15, 5, detail_, -31},
                          {-18, -5, 1, 1, detail_, -31}}, 8);
            break;
        case Item::marble:
            body_.color = 0x6d1b;
            trim_.color = 0xecf1;
            detail_.color = 0xbfff;
            shell(item_, {{48, 0, 1, 1, detail_}, {39, 0, 27, 27, detail_}, {24, 0, 42, 42, body_},
                          {3, 0, 48, 48, trim_}, {-7, 0, 47, 47, body_}, {-35, 0, 33, 33, body_},
                          {-47, 0, 1, 1, body_}}, 12);
            break;
        case Item::blanket:
            body_.color = 0x4cfa;
            trim_.color = 0x9efe;
            detail_.color = 0xffbd;
            if (serving) {
                drape(item_, body_, trim_, detail_);
                break;
            }
            box(item_, 0, 0, 0, 99, 71, 21, body_);
            for (const int y : {-28, 4, 28}) box(item_, 0, y, 0, 101, 9, 25, trim_);
            for (int x = -37; x <= 38; x += 15) box(item_, x, -38, 0, 7, 11, 8, detail_);
            break;
        case Item::hat:
            party_hat(item_, felt_, ribbon_, pompom_, false);
            break;
        case Item::beanie:
        case Item::scarf:
        case Item::glasses:
        case Item::lantern: break; // These can coexist with a held object.
        case Item::none: break;
    }
    prepare(item_);
}

void Cactus::draw_props(const View& v, unsigned frame, Point mouth, Point rim) {
    // Props travel along screen-space game paths. Back-project their centres
    // so the same meshes can roll and spin without changing collision rules.
    const bool bite = v.mood == Mood::eat && v.mood_age < bite_ms;
    const bool rolling = v.game == MiniGame::marble;
    const bool bottle = v.game == MiniGame::bubbles && !v.bubble_mask;
    const bool catching = v.trick == Trick::catch_marble;
    const bool resting = v.marble && v.game == MiniGame::none && v.item == Item::none &&
                         !v.blanket && !bite && v.trick == Trick::none;
    const bool cake = v.item == Item::cake && !v.phase;
    if (!bite && !rolling && !bottle && !catching && !resting && !cake &&
        v.item != Item::water && v.item != Item::berry && !v.lantern && !v.flower) return;

    camera_.setPosition(0, 0, 0);
    camera_.setRotation(0, 0, 0);
    // The far lane passes behind the pot. Close-up props get their own
    // depth pass after the character, just like the held items in the bag.
    if (!rolling || v.piece.y >= 69) std::fill_n(buffers_.depth, std::size(buffers_.depth), uint16_t{0xffff});
    const auto at = [](Point p, int depth) {
        const float k = depth / focal_length;
        return Vector3{int((p.x - size / 2) * k), int((size / 2 - p.y) * k), depth};
    };
    const auto place = [&](Item kind, Point p, int depth, Vector3 rotation, bool serving = false) {
        model(kind, serving);
        render_mesh(item_, at(p, depth), rotation);
    };

    const bool lamp_left = v.lantern && (v.item == Item::water || v.item == Item::cake || v.game == MiniGame::bubbles);
    if (v.flower && !lamp_left && !rolling && v.item != Item::berry) {
        line(frame_, {19, 70}, {19, 65}, 0x6550);
        petals_.color = 0xf4b7;
        render_mesh(blossom_, at({19, 65}, 515), {15, 14, 8});
    }
    if (v.lantern && !rolling && v.item != Item::berry) {
        const int x = lamp_left ? 14 : 65;
        const int glow = Renderer::lookupSinI(int(frame % 60) * 6) * 2 / unit;
        disk(frame_, {x, 62}, 11 + glow, 11 + glow, 0x52ed);
        disk(frame_, {x, 62}, 9, 9, 0x9450);
        ambient_.color = {255, 222, 155};
        render_mesh(lamp_, at({x, 62}, 535), {7, 16, 0});
        for (int i = 0; i < 2; ++i) {
            const int phase = static_cast<int>(frame % 90) * 4 + i * 180;
            star(frame_, {x + Renderer::lookupCosI(phase) * 11 / unit,
                          49 + Renderer::lookupSinI(phase) * 6 / unit}, honey);
        }
    }
    ambient_.color = {213, 212, 224};
    if (rolling) {
        if (v.piece.y >= 69) disk(frame_, {v.piece.x, v.piece.y + 3}, 4, 1, 0xacae);
        place(Item::marble, v.piece, 960, {14, 12, -v.piece.x * 12});
    } else if (catching) {
        const int age = std::min(int(v.trick_age), 650);
        const int lift = Renderer::lookupSinI(age * 180 / 650) * 13 / unit;
        if (age < 650) place(Item::marble, {rim.x, 72 + (rim.y - 72) * age / 650 - lift},
                             960, {10, 0, -age / 2});
        else sparkle(frame_, rim.x, rim.y - 4, honey);
    } else if (v.item == Item::water) {
        place(Item::water, cup_center(v), 488, {6, 12, v.phase >= 3 ? 10 : 0});
    } else if (v.item == Item::berry) {
        place(Item::berry, v.piece, 715, {15, 20, (14 - v.piece.x) * 11});
    } else if (cake) {
        place(Item::cake, {63, 60}, 570, {7, 12, 0});
    } else if (bite) {
        const bool sweet = v.item == Item::cake;
        const Point from = sweet ? Point{63, 60} : Point{40, 65};
        const int age = v.mood_age;
        const int arc = Renderer::lookupSinI(age * 180 / bite_ms) * 7 / unit;
        place(sweet ? Item::cake : Item::berry,
              {mouth.x + (from.x - mouth.x) * (bite_ms - age) / bite_ms,
               mouth.y + (from.y - mouth.y) * (bite_ms - age) / bite_ms - arc},
              (sweet ? 570 : 715) + age * 2, {12, age / 2, -age / 4}, sweet);
    } else if (bottle) {
        place(Item::bubbles, {63, 63}, 540, {9, 9, 0});
    } else if (resting) {
        place(Item::marble, {54, 72}, 1210, {18, 5, 25});
    }
}

void Cactus::draw_bag(const View& v) {
    constexpr uint16_t background = 0xeed6;
    scene_.setBackcolor(background);
    scene_.setClearBuffer(true);
    sun_.color = {255, 246, 232};
    ambient_.color = {172, 168, 175};
    camera_.setPosition(0, 0, -368);
    camera_.setRotation(0, 0, 0);
    camera_.setFOV(40, size);
    camera_.nearPlane = 16;
    camera_.farPlane = 2'000;
    const int phase = static_cast<int>(v.bag_age * 360 / bag_turn_frames);
    const int sway = Renderer::lookupSinI(phase);
    // Project the whole strip into one depth buffer. The pot and sky are
    // absent in the bag, so successive passes need no extra frame storage.
    const auto draw_slot = [&](Item kind, int offset) {
        if (kind == Item::none || std::abs(offset) >= 51) return;
        Object* display = &item_;
        if (kind == Item::glasses) {
            fit_glasses(88);
            display = &glasses_;
        } else if (kind == Item::beanie) {
            fit_hat(true, 56);
            display = &hat_;
        } else if (kind == Item::scarf) {
            display = &scarf_;
        } else if (kind == Item::lantern) {
            display = &lamp_;
        } else {
            model(kind);
        }
        const bool flat = kind == Item::melody || kind == Item::statues || kind == Item::ladybug || kind == Item::patch || kind == Item::blanket || kind == Item::glasses;
        const Vector3 turn{13 + sway * 5 / unit, flat ? 34 * sway / unit : 16 + phase, kind == Item::blanket ? -12 : 0};
        const int cy = bag_center + offset;
        const int y = static_cast<int>((size / 2 - cy) * 368 / camera_.fovFactor);
        const int lift = kind == Item::beanie ? -31 : kind == Item::cake ? -9 : 0;
        const bool unknown = kind == Item::balloon && !v.knows_balloon;
        const bool empty = (kind == Item::cake && !v.cakes) || (kind == Item::balloon && !v.packed_balloon);
        sun_.intensity = empty ? 65 : 170;
        if (kind == Item::scarf) draw_scarf({0, y + 10, 0}, turn + Vector3{14, 0, 0}, 51, 0);
        else render_mesh(*display, {unknown ? 500 : 0, y + lift, 0}, turn);
        scene_.setClearBuffer(false);
        const auto disc = bag_disc(kind);
        for (int dy = -18; dy <= 18; ++dy) {
            if (cy + dy < 0 || cy + dy >= 60) continue;
            for (int x = -24; x <= 24; ++x) {
                auto& out = frame_[(cy + dy) * size + 40 + x];
                if (empty && out != background) {
                    const unsigned light = ((out >> 11) + ((out >> 6) & 31) + (out & 31) + 115) / 8;
                    out = uint16_t(((light + 2) << 11) | (light << 6) | (light - 2));
                }
                if (out == background && x * x * 9 + dy * dy * 16 <= 24 * 24 * 9) out = disc;
            }
        }
        if (unknown) sprite(frame_, 30, cy - 14,
            {".111.", "11.11", "...11", "..11.", "..1..", ".....", "..1.."}, {0x9969}, 4);
    };
    draw_slot(v.bag_item, v.bag_offset);
    draw_slot(v.bag_above, v.bag_offset - bag_pitch);
    draw_slot(v.bag_below, v.bag_offset + bag_pitch);
    // Soften the previews at the edges without dimming the selected item.
    for (int edge : {0, 59}) {
        for (int i = 0; i < 9; ++i) {
            const int row = edge ? edge - i : i;
            for (int x = 14; x < 66; ++x) {
                auto& p = frame_[row * size + x];
                if (p == background) continue;
                constexpr unsigned rb = 0xf81f, g = 0x07e0;
                const unsigned a = 6 + i, b = 16 - a;
                p = ((((p & rb) * a + (background & rb) * b) >> 4) & rb) |
                    ((((p & g) * a + (background & g) * b) >> 4) & g);
            }
        }
    }
    rect(frame_, 0, 60, size, 20, background);
    constexpr std::u32string_view labels[] = {
        U"EAU", U"BAIE", U"GÂTEAU", U"BULLES", U"BILLE", U"PLAID", U"CHAPEAU", U"LAMPE", U"LUNETTES", U"BONNET", U"ÉCHARPE", U"BALLON", U"PANSEMENT",
        U"STATUES", U"MÉLODIE", U"POTS", U"PANIER"
    };
    static_assert(std::size(labels) == static_cast<unsigned>(Item::none));
    const auto kind = v.bag_item;
    const bool mystery = kind == Item::balloon && !v.knows_balloon;
    if (mystery) {
        for (int i = 0; i < 3; ++i) disk(frame_, {33+i*7, 71}, 2, 2, 0xbacf);
    } else draw_label(frame_, labels[static_cast<unsigned>(kind)]);
    if (!mystery && (kind == Item::cake || kind == Item::balloon)) {
        const unsigned n = kind == Item::cake ? v.cakes : unsigned(v.packed_balloon);
        const uint16_t color = n ? ink : 0xbacf;
        sprite(frame_, 60, 9, {"1.1", ".1.", "1.1"}, {color}, 2);
        if (n == 2) sprite(frame_, 68, 7, {"111","..1","111","1..","111"}, {color}, 2);
        else if (n) sprite(frame_, 68, 7, {".1.","11.",".1.",".1.","111"}, {color}, 2);
        else sprite(frame_, 68, 7, {"111","1.1","1.1","1.1","111"}, {color}, 2);
    }
    if ((kind == Item::hat && v.hat) || (kind == Item::beanie && v.beanie) ||
        (kind == Item::scarf && v.scarf) || (kind == Item::glasses && v.glasses) ||
        (kind == Item::lantern && v.lantern) || (kind == Item::patch && v.patch)) {
        disk(frame_, {68,12}, 7, 7, 0x450e);
        sprite(frame_, 64, 10, {".......11","......11.","11...11..",".11.11...","..111...."}, {paper});
    }
    if (v.hint && (kind == Item::cake || kind == Item::balloon)) {
        disk(frame_, {40,30}, 20, 17, 0xffbc);
        if (kind == Item::cake) {
            disk(frame_, {40,31-int(v.bag_age%25)/5}, 8, 8, 0xfda4);
            rect(frame_, 28, 33, 25, 4, 0xb731);
        } else if (v.balloon_left) {
            line(frame_, {40,29}, {43,42}, ink);
            disk(frame_, {40,25}, 7, 8, 0xfb51);
            rect(frame_, 37, 39, 12, 4, 0xba89);
        } else bubble(frame_, {40,30}, 12, true);
    }
}

const Frame& Cactus::draw(const View& v, unsigned frame, bool low_battery) {
    if (v.off || v.hidden) {
        frame_.fill(0);
        return frame_;
    }
    if (v.sun) sun_picker(frame_, v);
    else if (v.bag_item != Item::none) draw_bag(v);
    else draw_scene(v, frame);

    if (low_battery) {
        sprite(frame_, 3, 3, {".111.", "11111", "11111", "11111", ".111."}, {0xe945});
    }
    return frame_;
}

void Cactus::draw_scene(const View& v, unsigned frame) {
    const auto stage = static_cast<unsigned>(v.growth);
    const auto pose = plant_pose(v, frame);
    const bool night_time = v.light == Light::night;
    camera_.setRotation(camera_pitch, 0, 0);
    camera_.setFOV(camera_fov, size);
    camera_.setPosition(pose.camera);
    sun_.color = v.lantern ? Renderer::Color{255, 202, 117} : Renderer::Color{255, 246, 227};
    sun_.intensity = night_time ? v.lantern ? 151 : 89 : v.weather == Weather::rain ? 126 : 156;
    ambient_.color = night_time ? Renderer::Color{131, 140, 164} : Renderer::Color{176, 179, 176};
    soil_.color = v.wet ? 0x5a46 : 0x8b29;
    if (plant_width_ != pose.width || plant_height_ != pose.height) {
        plant_width_ = pose.width;
        plant_height_ = pose.height;
        const Silhouette shape{pose.width, pose.height};
        shape_plant(trunk_, shape.body(), stem_);
        shape_plant(left_, shape.paw(), bud_);
        shape_plant(right_, shape.arm(), bud_);
    }
    const auto left_pose = paw_pose(pose, v, frame);
    scene_.setBackcolor(landscape(v).sky);
    scene_.setClearBuffer(true);
    scene_.render();
    const Projection pot(pose, pose.pot);
    const Projection ground(pose, {{pose.pot.position.x, 0, 0}, {}});
    horizon(frame_, v, frame, ground({0, soil_y - 84, 0}));
    if (v.balloon_left) draw_balloon(frame_, v, frame, pot({-68, soil_y - 4, 0}));
    if (v.game == MiniGame::marble) {
        marble_target(frame_, v);
        if (v.piece.y < 69) disk(frame_, {v.piece.x, v.piece.y + 3}, 4, 1, 0xacae);
    }

    // One mesh per pass keeps the triangle queue small. The depth buffer
    // stays in place so the pot and plant still occlude one another.
    scene_.setClearBuffer(false);
    render_mesh(pot_, pose.pot.position, pose.pot.rotation);
    if (!pose.hiding) {
        render_mesh(trunk_, pose.plant.position, pose.plant.rotation);
        if (stage >= 1) render_mesh(left_, left_pose.position, left_pose.rotation);
        if (stage >= 2) render_mesh(right_, pose.plant.position, pose.plant.rotation);
    }
    const Projection project(pose, pose.plant);
    const auto head = plant_head(pose, project);
    auto mouth = head;
    if (!pose.hiding) {
        const bool hat = wears_hat(v);
        // Keep the tiny details legible under the same directional light.
        ambient_.color = night_time ? Renderer::Color{175, 172, 195} : Renderer::Color{221, 216, 226};
        if (v.scarf) {
            const int breeze = v.mood == Mood::blow && v.mood_age < 1200
                ? Renderer::lookupSinI(v.mood_age * 180 / 1200) * 74 / unit : 0;
            const auto collar = attached(pose.plant, {0, pose.height * 30 / 100, 0});
            const int wind = v.moment == Moment::leaf || v.weather == Weather::partly_cloudy
                ? Renderer::lookupSinI(int(frame % 60) * 6) * 14 / unit : 0;
            draw_scarf(collar, pose.plant.rotation, pose.width, breeze + wind + v.tilt_x / 7);
        }
        if (v.glasses) {
            fit_glasses(pose.width);
            const Vector3 bridge{0, pose.height * 5 / 8 + glasses_lift, -3 * pose.width / 4 - glasses_depth};
            render_mesh(glasses_, attached(pose.plant, bridge), pose.plant.rotation);
        }
        mouth = face(frame_, v, pose, project, frame);
        if (hat) {
            fit_hat(wears_beanie(v), pose.width);
            const auto accessory = worn_hat(pose, v);
            render_mesh(hat_, accessory.position, accessory.rotation);
        }
        if (stage >= 2) {
            const auto anchor = flower_anchor(pose, hat);
            petals_.color = 0xfb94;
            render_mesh(blossom_, attached(pose.plant, anchor), pose.plant.rotation + Vector3{8, 8, -8});
            const auto pollen = project(anchor);
            pixel(frame_, pollen.x - 1, pollen.y - 1, paper);
            if (v.ripeness && !v.giving) prickly_pear(frame_, {pollen.x, std::max(8,pollen.y)}, v.ripeness);
        }
        if (v.waving || stage >= 3) {
            const Projection paw_project(pose, left_pose);
            const auto paw = paw_project({-pose.width - 21, pose.height - 25, -24});
            if (v.waving) {
                line(frame_, {paw.x - 10, paw.y - 5}, {paw.x - 7, paw.y - 4}, 0x986c);
                line(frame_, {paw.x - 7, paw.y - 10}, {paw.x - 5, paw.y - 7}, 0x986c);
            }
            if (stage >= 3) {
                petals_.color = 0xf4b8;
                render_mesh(blossom_, attached(left_pose, {-pose.width - 21, pose.height - 25, -19}),
                            left_pose.rotation + Vector3{12, -8, 12});
                petals_.color = 0xe65d;
                render_mesh(blossom_, attached(pose.plant, {pose.width + 24, pose.height - 57, -18}),
                            pose.plant.rotation + Vector3{10, 4, -15});
            }
        }
        if (v.patch) {
            const Projection paw_project(pose, left_pose);
            const auto band = stage ? paw_project({-pose.width-19, pose.height-49, -19}) : Point{head.x-9,head.y+5};
            sprite(frame_, band.x-5, band.y-2, {".111111111.","12224442221","12324442321","12224442221",".111111111."},
                   {0x91e8,0xfe93,0xec70,0xffbb});
        }
    } else if (v.arrival == Arrival::star) {
        shooting_star(frame_, pot({0, soil_y, 0}), v.arrival_ms);
    } else {
        const auto rim = pot({0, soil_y, -59});
        const int x = rim.x + v.side * 4;
        const int y = rim.y - 4 + (v.trick_age < 200 ? 2 : 0);
        disk(frame_, {x, y + 1}, 9, 5, 0x75ed);
        eye(frame_, {x - 3, y}, false, false, v.side);
        if (v.trick_age > 900) eye(frame_, {x + 4, y}, v.trick_age % 1100 < 160, false, v.side);
        else rect(frame_, x + 2, y, 4, 1, ink);
        rect(frame_, x + 5, y + 2, 3, 1, 0xecf1);
    }
    if (v.blanket) {
        model(Item::blanket, true);
        auto position = pose.pot.position;
        if (v.mood == Mood::blow) position.y += Renderer::lookupSinI((frame % 12) * 30) * 5 / unit;
        render_mesh(item_, position, pose.pot.rotation);
        embroidery(frame_, pot({0,soil_y-30,-67}), v.growth);
    }
    if (v.seed && !v.flower) disk(frame_, {19, 65}, 2, 1, 0x7a87);
    draw_props(v, frame, mouth, pot({0, soil_y, -59}));
    personality(frame_, v, frame, head);
    const auto base = pose.floaty ? project({0, 0, -26}) : Point{};
    gameplay(frame_, v, frame, base, mouth);
    for (size_t i = 0; i < v.fireflies.size(); ++i) {
        if (!(v.firefly_mask & (1u << i))) continue;
        const Point p = v.fireflies[i];
        const int wing = (frame / 3 + i) % 2;
        for (int side : {-1, 1}) {
            disk(frame_, {p.x + side * 4, p.y - 2 - wing}, 2, 2 - wing, 0xcfff);
        }
        disk(frame_, p, 3, 3, 0xcb63);
        disk(frame_, p, 2, 2, 0xffad);
        pixel(frame_, p.x, p.y, paper);
        rect(frame_, p.x - 1, p.y - 4, 3, 2, ink);
    }
    if (has_thought(v)) thought(frame_, v, frame);
    if (!v.blanket && !pose.hiding && v.game == MiniGame::none && (v.care_ms || v.bud)) {
        const auto p = pot({0,soil_y-40,-66});
        embroidery(frame_, p, Growth::sprout);
        if (v.care_ms) star(frame_, {p.x+4,p.y-int(v.care_ms/130)}, 0xffda);
    }
    if (v.giving) {
        prickly_pear(frame_, {fruit_hand.x, fruit_hand.y+int(frame/8%2)}, 3, 2);
        if (frame % 23 < 12) star(frame_, {9,22});
        else star(frame_, {25,15});
    }
    if (v.sparkle_ms) {
        const int age = int(v.sparkle_ms);
        const Point p{62 + Renderer::lookupSinI(age * 360 / 980) * 7 / unit, 52 - age / 22};
        disk(frame_, p, 2, 2, 0xff4a);
        for (int dx : {-3,3}) disk(frame_, {p.x+dx,p.y-2-int(frame%2)}, 2, 1, 0xcfff);
    }
    if (v.harvest_ms) {
        for (int i = -2; i <= 2; ++i) {
            const int t = int(v.harvest_ms);
            const int x = fruit_hand.x + (i*8+9)*t/1400;
            const int y = fruit_hand.y - 26*t/400 + t*t/16000;
            disk(frame_, {x,y}, 1, 1, 0x9b27);
        }
    }
    if (v.arrival == Arrival::hello) welcome(frame_, v);
    if (v.mute_progress && !v.mute_banner) {
        rect(frame_, 30, 5, 20, 3, 0x526d);
        rect(frame_, 30, 5, int(v.mute_progress/100), 3, paper);
    }
    if (v.mute_banner) {
        rect(frame_, 29, 3, 22, 11, 0x526d);
        sprite(frame_, 34, 6, {"..11..", ".111..", "1111..", ".111..", "..11.."}, {paper});
        if (v.muted) line(frame_, {39, 5}, {44, 11}, blush);
        else sprite(frame_, 40, 5, {"1..", ".1.", "..1", ".1.", "1.."}, {paper});
    }
    if (!has_thought(v) && !v.asleep && v.light == Light::evening && (v.tired || v.mood == Mood::yawn)) moon(frame_, {67, 12});
}

} // namespace mousse::cactus
