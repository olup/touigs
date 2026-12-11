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
constexpr Landscape noon{0xdedc, 0xef19, 0xd615};
constexpr Landscape evening{0xe5d8, 0xde16, 0xbcf1};
constexpr Landscape night{0x31c9, 0x426b, 0x31a9};
constexpr RainPalette day_rain{{0xd71b, 0xc678, 0x9d95}, 0xb639, 0x9596, 0x9db7, 0x6cd5, 0xdf9d};
constexpr RainPalette night_rain{{0x21c9, 0x326b, 0x2188}, 0x322b, 0x3aed, 0x432f, 0x5c94, 0x9e39};
constexpr SnowPalette day_snow{{0xae1a, 0xe79e, 0xbebc}, 0xd71e, 0xf7df, 0xffff};
constexpr SnowPalette night_snow{{0x320c, 0x9559, 0x6415}, 0x7cd8, 0xa5fb, 0xdf9f};

const Landscape& landscape(const View& view) {
    const bool dark = view.light == Light::night;
    if (view.weather == Weather::rain) return (dark ? night_rain : day_rain).landscape;
    if (view.weather == Weather::snow) return (dark ? night_snow : day_snow).landscape;
    switch (view.light) {
        case Light::morning: return morning;
        case Light::noon: return noon;
        case Light::evening: return evening;
        case Light::night: return night;
    }
    return noon;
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

constexpr RingShape trunk_rings[] = {{150, 0, 1, 1}, {140, 0, 31, 24}, {116, 0, 47, 35},
                                     {74, 0, 53, 38}, {23, 0, 45, 31}, {0, 0, 34, 26}};
constexpr RingShape left_rings[] = {{113, -63, 1, 1}, {105, -64, 17, 15}, {83, -62, 24, 19},
                                    {63, -51, 25, 16}, {43, -30, 11, 12}};
constexpr RingShape right_rings[] = {{88, 65, 1, 1}, {80, 65, 17, 15}, {61, 60, 25, 19},
                                     {45, 50, 23, 17}, {29, 33, 11, 11}};
constexpr PlantMesh trunk_mesh{trunk_rings, std::size(trunk_rings), 12};
constexpr PlantMesh left_mesh{left_rings, std::size(left_rings), 8};
constexpr PlantMesh right_mesh{right_rings, std::size(right_rings), 8};

Vector3 plant_scale(Vector3 vertex, int width, int height) {
    return {vertex.x * width / 100, vertex.y * height / 150, vertex.z * width / 100};
}

void shape_plant(Object& object, PlantMesh mesh, Material& material, int width, int height) {
    const bool build = object.vertices.empty();
    if (build) {
        object.vertices.resize(mesh.count * mesh.sides);
        object.triangles.reserve((mesh.count - 1) * mesh.sides * 2);
    }
    for (int row = 0; row < mesh.count; ++row) {
        const int base = row * mesh.sides;
        for (int side = 0; side < mesh.sides; ++side) {
            object.vertices[base + side].position =
                plant_scale(ring_vertex(mesh.rings[row], side * 360 / mesh.sides), width, height);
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

void sparkle(Frame& f, Point p) {
    sprite(f, p.x - 3, p.y - 3, {"...1...", "..121..", "1122211", ".12221.", "..121..", ".11.11."},
           {0xf5c4, 0xffb3});
}

void star_burst(Frame& f, Point head, unsigned ms) {
    if (!ms) return;
    const int radius = 11 + int(ms) / 36;
    for (int i = 0; i < 10; ++i) {
        const int angle = i * 36 + int(ms) / 24;
        const Point p{head.x + Renderer::lookupCosI(angle) * radius / unit,
                      head.y + Renderer::lookupSinI(angle) * radius / unit - int(ms) / 100};
        if (ms > 630) pixel(f, p.x, p.y, honey);
        else sparkle(f, p);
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
    constexpr int tops[] = {23, 20, 20, 18};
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

void moon(Frame& f, Point p, int scale = 1) {
    sprite(f, p.x - 3 * scale, p.y - 3 * scale,
           {"..11...", ".11....", "11.....", "11.....", "111...1", ".11111.", "..111.."}, {honey}, scale);
}

void flower(Frame& f, Point p, int r, uint16_t petal) {
    for (int i = 0; i < 5; ++i) {
        const auto angle = 72 * i + 18;
        disk(f, {p.x + Renderer::lookupCosI(angle) * r / unit, p.y + Renderer::lookupSinI(angle) * r / unit},
             r, r, petal);
    }
    disk(f, p, r, r, honey);
    pixel(f, p.x - 1, p.y - 1, paper);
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

void item_sprite(Frame& f, Item item, Point p, int scale = 1, bool lit = true) {
    const int x = p.x - 4 * scale;
    const int y = p.y - 4 * scale;
    switch (item) {
        case Item::water:
            sprite(f, x, y, {"..444....", "....4....", ".3333333.", ".1222221.", "..13221..",
                              "..13221..", "..12221..", "..11111.."}, {0x3256, 0x561e, 0xdfff, 0xe26e}, scale);
            break;
        case Item::berry:
            sprite(f, x, y, {"....33...", "...33....", "..11211..", ".1121111.", ".1121111.",
                              "..11111..", "...111...", "....1...."}, {0xc30c, 0xf6b8, 0x660d}, scale);
            break;
        case Item::cake:
            sprite(f, x, y, {lit ? "....3...." : ".........", lit ? "...33...." : ".........",
                              "....4....", "..11111..", ".1313131.", ".2222222.", "..11111..", "..22222.."},
                   {0xed14, 0xab05, honey, 0x8b19}, scale);
            break;
        case Item::bubbles:
            sprite(f, x, y, {"..111....", "..111.33.", ".22222.3.", ".23332...", ".23232...",
                              ".23332...", ".22222...", "..222...."}, {0xcaf5, 0x5c39, 0xbbdf}, scale);
            break;
        case Item::marble: marble(f, p, 4 * scale); break;
        case Item::blanket:
            sprite(f, x, y, {".2222222.", "211311112", "211111312", "222222222", "213111112",
                              "211113112", ".2222222.", ".1.1.1.1."}, {0x659b, 0x4b94, 0xc6ff}, scale);
            break;
        case Item::hat:
            sprite(f, x, y, {"..3......", "..31.....", "..111....", "..1211...", ".111211..",
                              ".1111111.", "222222222", "........."}, {0xe28e, 0xf5b2, paper}, scale);
            break;
        case Item::lantern:
            sprite(f, x, y, {"...111...", "..1...1..", "..11111..", ".1122211.", ".1233321.",
                              ".1233321.", ".1122211.", "..11111.."}, {0x9b66, 0xe4ce, lit ? honey : uint16_t{0xaf1b}}, scale);
            break;
        case Item::none: break;
    }
}

void memory_sprite(Frame& f, Memory item, Point p, int scale = 1) {
    const int x = p.x - 5 * scale;
    const int y = p.y - 5 * scale;
    switch (item) {
        case Memory::scarf:
            sprite(f, x, y, {"..111111..", ".12222221.", ".12....21.", ".12222221.", "..1112321.",
                              "...12321..", "..1322121.", "..1221.131", ".1321..111", ".1.1...1.1"},
                   {0x3953, 0x7d7e, 0xdebf}, scale);
            break;
        case Memory::thimble:
            sprite(f, x, y, {".....2....", "...22222..", "....232...", ".....3....", "...3.3....",
                              "....33....", "...11111..", "...14141..", "...11111..", "....111..."},
                   {0x9dd8, 0xe453, 0x6490, 0xc71b}, scale);
            break;
        case Memory::garland:
            sprite(f, x, y, {"1........1", "111....111", ".21211212.", ".22233222.", "..2.333.2.",
                              ".....3...."}, {0x8550, 0xdb12, honey}, scale);
            break;
        case Memory::shell:
            sprite(f, x, y, {"...1111...", "..122321..", ".13232321.", ".12323221.", ".13232321.",
                              "..123321..", "...1111..."}, {0xbc72, 0xf639, 0xdecf}, scale);
            break;
        case Memory::boat:
            sprite(f, x, y, {"....1.....", "....11....", "...1211...", "...12211..", "..122221..",
                              "1111111111", ".23323332.", "..222222..", "...1111..."}, {0x95b6, paper, 0xbebd}, scale);
            break;
        case Memory::lantern: item_sprite(f, Item::lantern, p, scale); break;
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

void horizon(Frame& f, const View& v, unsigned frame, int shadow_x) {
    const auto [sky, ground, shadow] = landscape(v);
    const bool dark = v.light == Light::night;
    for (int y = ground_y; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            auto& out = f[y * size + x];
            if (out != sky) continue;
            const int dx = x - shadow_x;
            const int dy = y - 70;
            out = dx * dx + dy * dy * 25 < 19 * 19 ? shadow : ground;
        }
    }
    if (v.weather == Weather::rain) draw_rain(f, dark ? night_rain : day_rain, frame);
    else if (v.weather == Weather::snow) draw_snow(f, dark ? night_snow : day_snow, frame);
    else if (v.weather == Weather::partly_cloudy) draw_clouds(f, sky, dark, frame);

    if (v.memory_count) {
        constexpr int slots[] = {7, 17, 27, 53, 63, 73};
        rect(f, 4, 14, 72, 2, dark ? 0x7b10 : 0xb48e);
        rect(f, 7, 16, 2, 3, dark ? 0x630e : 0xa40d);
        rect(f, 71, 16, 2, 3, dark ? 0x630e : 0xa40d);
        for (size_t i = 0; i < v.memory_count; ++i) {
            memory_sprite(f, v.memories[i], {slots[i], 9});
        }
        if (v.moment == Moment::story) {
            const int x = slots[v.memory_count - 1];
            star(f, {x, 3});
            star(f, {std::min(x + 5, 76), 7}, paper);
        }
    } else if (v.weather != Weather::snow && v.weather != Weather::rain) {
        if (dark) {
            moon(f, {68, 11});
            for (const Point p : {Point{12, 13}, Point{22, 7}, Point{57, 14}}) pixel(f, p.x, p.y, honey);
        } else {
            const Point p = v.light == Light::morning ? Point{12, 16} :
                            v.light == Light::evening ? Point{68, 22} : Point{69, 10};
            disk(f, p, 5, 5, 0xee0c);
            disk(f, {p.x - 1, p.y - 1}, 4, 4, honey);
        }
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

void face(Frame& f, const View& v, Point p, unsigned frame, int vertical = 1) {
    const bool small = v.growth == Growth::sprout;
    const int width = small ? 4 : 5;
    const int mouth = small ? 4 : 6;
    const bool statue = v.game == MiniGame::statues;
    const bool laugh = v.mood == Mood::laugh || v.mood == Mood::dance || v.mood == Mood::cheer ||
                       v.mood == Mood::reunion || v.mood == Mood::eat || v.heart_burst;
    const bool sleep_smile = v.mood == Mood::stroke || v.mood == Mood::scratch || v.moment == Moment::sunbathe;
    const bool closed = statue ? v.phase != 1 : (v.asleep || v.mood == Mood::stroke ||
                         v.mood == Mood::blow || v.mood == Mood::yawn || v.mood == Mood::goodbye ||
                         laugh || (v.moment == Moment::sunbathe && frame % 28 < 15) || frame % 83 == 72);
    int gaze = v.tilt_x / 25;
    if (v.moment == Moment::hunger) gaze = 2;
    if (v.moment == Moment::leaf) gaze = static_cast<int>(frame / 6 % 5) - 2;
    if (v.mood == Mood::glance) gaze = frame % 22 < 11 ? -1 : 1;
    gaze = std::clamp(gaze, small ? -1 : -2, small ? 1 : 2);
    for (const int side : {-1, 1}) {
        const Point center{p.x + side * width, p.y};
        const int cheek = center.x + side * (small ? 1 : 2);
        rect(f, cheek - (small ? 1 : 2), center.y + vertical * (mouth - 1), small ? 3 : 5, 1, blush);
        eye(f, center, closed || (v.mood == Mood::grimace && side == 1), laugh || sleep_smile, gaze);
    }
    if (v.item == Item::water && v.phase >= 3 && v.phase < 5) {
        disk(f, {p.x, p.y + mouth}, 1, 1, ink);
    } else if (v.mood == Mood::yawn || v.mood == Mood::hiccup || laugh || v.mood == Mood::sneeze) {
        disk(f, {p.x, p.y + vertical * mouth}, laugh ? 3 : 2, small ? 2 : 3, ink);
        if (laugh) rect(f, p.x - 1, p.y + vertical * (mouth + 1), 3, 1, blush);
    } else if (v.moment == Moment::thirst && !v.asleep) {
        sprite(f, p.x - 2, p.y + mouth - 1, {"11111", ".222.", "..2.."}, {ink, 0xed14});
    } else if (v.mood == Mood::grimace) {
        sprite(f, p.x - 3, p.y + vertical * mouth - 1, {"..111..", "11...11"}, {ink});
    } else if (vertical < 0) {
        sprite(f, p.x - 2, p.y - mouth, {".111.", "1...1"}, {ink});
    } else {
        sprite(f, p.x - 2, p.y + mouth - 1, {"1...1", ".111."}, {ink});
    }
    if (v.cream) {
        sprite(f, p.x - 5, p.y + vertical * (mouth - 1) - 1, {".11...11.", "1111.1111", "..11111.."}, {paper});
    }
}

void peek_icon(Frame& f, Point p, unsigned frame, int scale) {
    const bool covered = frame / 12 % 2 == 0;
    sprite(f, p.x - 4 * scale, p.y - 4 * scale,
           {"..11111..", ".1122211.", "112222211", covered ? "133222331" : "124222421",
            covered ? "133222331" : "124222421", covered ? "132242231" : "122242221",
            ".1222221.", "333333333", ".3333333."},
           {0x3c8b, 0x7e12, 0x9eb5, ink}, scale);
    rect(f, p.x - 4 * scale, p.y + 3 * scale, 9 * scale, scale, 0xe50d);
    rect(f, p.x - 3 * scale, p.y + 4 * scale, 7 * scale, scale, 0xab86);
}

void turning_box(Frame& f, Point p, unsigned frame) {
    const bool flipped = frame / 12 % 2;
    const int x = p.x - 8, y = p.y - 8;
    if (flipped) {
        sprite(f, x, y + 3, {"......1.....1...", "....11111111111.", "...122222222231.",
                            "..1222222222331.", ".11111111111331.", ".1333333333131..",
                            ".133333333311...", ".13333333331....", ".11111111111...."},
               {ink, 0xe6bc, 0xc61a});
    } else {
        sprite(f, x, y + 3, {"....11111111111.", "...122222222231.", "..1222222222331.",
                            ".11111111111331.", ".1344444333131..", ".134444433311...",
                            ".13333333331....", ".11111111111....", "..1.......1....."},
               {ink, 0xe6bc, 0xc61a, 0x64b2});
    }
    sprite(f, x + 10, y - 3, {"111....", "..111..", "....11.", "....111", ".....1."}, {0x8bc5});
}

void thought(Frame& f, const View& v, unsigned frame) {
    const bool need = is_need(v.moment);
    if (!need && !is_invitation(v.moment)) return;
    const auto [x, y] = thought_center;
    const int w = thought_width;
    const int h = thought_height;
    rect(f, x - w / 2 + 2, y - h / 2, w - 4, h, 0xb574);
    rect(f, x - w / 2, y - h / 2 + 2, w, h - 4, 0xb574);
    rect(f, x - w / 2 + 2, y - h / 2 + 1, w - 4, h - 2, paper);
    rect(f, x - w / 2 + 1, y - h / 2 + 3, w - 2, h - 6, paper);
    disk(f, {x - 11, y + 12}, 2, 2, paper);
    pixel(f, x - 15, y + 14, paper);
    switch (v.moment) {
        case Moment::thirst: drop(f, {x, y}, 2); break;
        case Moment::hunger: item_sprite(f, Item::berry, {x, y}, 2); break;
        case Moment::marble: marble(f, {x, y}, 7); break;
        case Moment::statues: snail(f, {x, y}, false, 2); break;
        case Moment::peek: peek_icon(f, {x, y}, frame, 2); break;
        case Moment::bubbles:
            bubble(f, {x + 4, y - 3}, 6, false);
            bubble(f, {x - 5, y + 4}, 4, false);
            break;
        default: break;
    }
    if (!need) {
        const int time = static_cast<int>(v.scene_age > 3'000 ? v.scene_age - 3'000 : 0);
        const int width = std::max(0, 18 - time * 18 / 12'000);
        rect(f, x - 9, y + 9, width, 1, frame % 20 < 10 ? uint16_t{0x7cf2} : uint16_t{0x9d94});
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

void rolling_marble(Frame& f, Point p) {
    disk(f, {p.x, p.y + 3}, 4, 1, 0xacae);
    marble(f, p, 4);
}

void gameplay(Frame& f, const View& v, unsigned t, Point pot_bottom, Point head) {
    if (v.game == MiniGame::marble) {
        for (int i = 0; i < 3; ++i) disk(f, {13 + i * 5, 76}, 1, 1, i < v.step ? 0x9345 : 0xbcb0);
        if (v.piece.y >= 69) rolling_marble(f, v.piece);
    }
    if (v.game == MiniGame::statues) {
        const int y = 70;
        for (int step = 0; step < 6; ++step) {
            line(f, {11 + step * 11, y + 3}, {15 + step * 11, y + 3}, 0x8c4c);
        }
        const int dx = v.phase == 0 && v.scene_age % 600 < 420 ? 1 : 0;
        snail(f, {13 + v.step * 11 + dx, y}, v.phase == 2, 1);
        line(f, {71, y + 5}, {71, y - 12}, 0x7290);
        sprite(f, 72, y - 12, {"12121", "21212", "12121", "21212"}, {paper, 0x686b});
        if (v.phase == 0) {
            const unsigned beats = std::min(v.scene_age / 500, 3u);
            for (unsigned beat = 0; beat <= beats; ++beat) {
                disk(f, {59 + static_cast<int>(beat) * 5, 39}, 1, 1, 0x8aaf);
            }
        }
    }
    if (v.game == MiniGame::peek) {
        turning_box(f, {66, 42}, t);
    }
    if (v.game == MiniGame::bubbles) {
        if (!v.bubble_mask) {
            item_sprite(f, Item::bubbles, {63, 63}, 2);
            if (t % 20 < 12) bubble(f, {68, 47}, 5, false);
        }
        for (size_t i = 0; i < v.bubbles.size(); ++i) {
            if (v.bubble_mask & (1u << i)) bubble(f, v.bubbles[i], i == 3 ? 9 : 5 + static_cast<int>(i), i == 3);
        }
    }
    if (v.item == Item::water) {
        const int x = 62 + std::clamp(v.tilt_x / 25, -3, 3);
        const int y = v.phase >= 3 ? 48 : 58;
        item_sprite(f, Item::water, {x, y}, 2);
        if (v.phase >= 3) {
            const Point mouth{head.x + 1, head.y + (v.growth == Growth::sprout ? 4 : 6)};
            line(f, mouth, {x - 4, y - 8}, 0xe26e);
            const int step = 9 - int(t % 10);
            pixel(f, mouth.x + (x - 4 - mouth.x) * step / 10, mouth.y + (y - 8 - mouth.y) * step / 10, paper);
        }
        if (v.phase == 5) {
            for (const Point p : {Point{14, 69}, Point{62, 70}, Point{57, 74}}) {
                disk(f, p, 7, 2, 0x8df8);
                pixel(f, p.x + static_cast<int>(t % 5) - 2, p.y, paper);
            }
        }
    }
    if (v.item == Item::berry) item_sprite(f, Item::berry, v.piece);
    if (v.item == Item::cake) {
        item_sprite(f, Item::cake, {63, 60}, 2, v.phase == 0);
        if (!v.phase && t % 6 < 3) star(f, {66, 49});
        if (v.phase) line(f, pot_bottom, {pot_bottom.x - 2, pot_bottom.y + 7}, 0xb48e);
    }
    if (v.replay != MiniGame::none && v.game == MiniGame::none && v.item == Item::none) {
        const Point p = replay_center;
        disk(f, p, 8, 7, 0xff5b);
        switch (v.replay) {
            case MiniGame::marble: marble(f, p, 4); break;
            case MiniGame::statues: snail(f, p, false); break;
            case MiniGame::peek: peek_icon(f, p, t, 1); break;
            case MiniGame::bubbles: bubble(f, p, 5, false); break;
            case MiniGame::none: break;
        }
    }
}

void personality(Frame& f, const View& v, unsigned t, Point p) {
    if (v.moment == Moment::story && v.memory_count) {
        const Point prize{64, 37};
        disk(f, prize, 13, 12, 0xff5b);
        memory_sprite(f, v.memories[v.memory_count - 1], {prize.x, prize.y + 2}, 2);
        star(f, {73, 27});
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
    if (v.mood == Mood::blow || v.trace == Gesture::blow || v.mood == Mood::sneeze) {
        for (int i = 0; i < 3; ++i) {
            const int x = static_cast<int>((t * 3 + i * 21) % 89) - 10;
            sprite(f, x, p.y - 4 + i * 6, {".......111", "..........1", "1111111111."}, {0xa65c});
        }
    }
    petting_hearts(f, v, p.x);
    if (v.star_burst_ms) {
        star_burst(f, p, v.star_burst_ms);
    } else if (!v.heart_burst && (v.hearts || v.trace == Gesture::stroke || v.trace == Gesture::peek)) {
        for (int i = 0; i < (v.hearts ? 7 : 3); ++i) {
            const int age = static_cast<int>(v.mood_age / 90);
            const int x = p.x + ((i * 13 + 19) % 49) - 24;
            const int y = p.y - 8 - (age + i * 6) % 19;
            heart(f, {std::clamp(x, 3, 76), std::clamp(y, 3, 76)});
        }
    } else if (v.mood == Mood::dance || v.trace == Gesture::shake || v.trace == Gesture::dizzy || v.trace == Gesture::tickle ||
               v.trace == Gesture::tilt || v.trace == Gesture::rock) {
        for (const int side : {-1, 1}) {
            const int age = int((v.mood_age / 65 + (side == 1 ? 7 : 0)) % 20);
            sparkle(f, {p.x + side * (15 + age / 4), p.y + 3 - age});
        }
    }
    if (v.asleep) {
        const int lean = std::clamp(v.tilt_x / 8, -8, 8);
        for (int i = 0; i < 2; ++i) {
            const int phase = static_cast<int>((t + i * 9) % 18);
            sprite(f, p.x + 10 + phase / 3 + lean, p.y - phase - 3,
                   {"111", ".1.", "111"}, {v.light == Light::night ? uint16_t{0xc6ff} : uint16_t{0x6495}});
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
    bool floaty, hiding, upside_down;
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

const Vector3 crown_point{0, 147, -5};

bool wears_hat(const View& view) {
    return view.hat || (view.mood == Mood::peek && view.variant == 1);
}

Pose paw_pose(const PlantPose& pose, const View& v, unsigned frame) {
    auto paw = pose.plant;
    if (v.waving) paw.position.y += 12 + Renderer::lookupSinI(int(frame % 10) * 36) * 10 / unit;
    return paw;
}

Vector3 flower_anchor(bool hat) {
    return {hat ? 33 : 20, hat ? 122 : 145, -16};
}

PlantPose plant_pose(const View& v, unsigned frame) {
    const auto stage = static_cast<unsigned>(v.growth);
    struct Framing { int height, width, distance, camera_y, jump, rise; };
    constexpr Framing stages[] = {{80, 84, 350, 17, 35, 46}, {115, 100, 356, 17, 35, 42},
                                  {150, 103, 366, 25, 29, 33}, {182, 107, 376, 25, 21, 23}};
    const auto& framing = stages[stage];
    const bool thought_visible = has_thought(v);
    const bool floaty = v.item == Item::cake && v.phase != 0;
    const bool peeking = v.mood == Mood::peek;
    const bool upside_down = peeking && v.variant == 2;
    const bool hiding = peeking && (v.variant == 0 || (v.variant == 7 && v.mood_age < 1'000));
    const bool joyful = v.mood == Mood::reunion || v.mood == Mood::cheer || v.mood == Mood::growth ||
                         v.mood == Mood::smile || v.mood == Mood::hiccup || v.mood == Mood::sneeze;
    const unsigned beat = v.mood_age / 30;
    int hop = joyful && v.mood_age < 650
        ? Renderer::lookupSinI(static_cast<int>(beat) * 9) * (v.mood == Mood::reunion ? framing.jump : 20) / unit : 0;
    if (v.heart_burst && !v.asleep) {
        const int age = *v.heart_burst;
        hop = Renderer::lookupSinI(age % 6 * 30) * (age < 6 ? 23 : 15) / unit;
    }
    if (peeking && v.variant == 7 && v.mood_age >= 1'000 && v.mood_age < 1'600) {
        hop = Renderer::lookupSinI(static_cast<int>(v.mood_age - 1'000) * 180 / 600) * framing.jump / unit;
    }
    if (floaty) hop = framing.rise + Renderer::lookupSinI(static_cast<int>(frame % 72) * 5) * 7 / unit - v.tilt_y / 18;
    const bool playful = v.mood == Mood::laugh || v.mood == Mood::dance || v.mood == Mood::dizzy;
    const unsigned idle_time = v.tired ? frame / 2 : frame;
    const int idle = Renderer::lookupSinI(static_cast<int>(idle_time % 72) * 5) * 2 / unit;
    const int rock = -v.tilt_x / (thought_visible || v.memory_count ? 12 : 8) + idle +
        (playful ? Renderer::lookupSinI(static_cast<int>(frame % 8) * 45) * 8 / unit : 0);
    const int x = v.tilt_x / (floaty ? 4 : thought_visible || v.memory_count ? 10 : 5) - (thought_visible ? 29 : 0);
    const int swell = v.mood == Mood::growth ? static_cast<int>(std::min(v.mood_age, 600u)) / 25 - 24 : 0;
    const int height = framing.height + swell - (floaty ? 8 : 0);
    PlantPose pose{{{x, floaty ? 0 : hop, 0}, {0, 0, -v.tilt_x / 13}},
                   {{x, soil_y - (v.asleep ? 8 : 4) + hop + (upside_down ? height : 0), 0},
                    {v.tilt_y / 11 - (v.asleep || v.tired ? 9 : 0), 6 + v.tilt_x / 7, upside_down ? 180 : rock}},
                   {0, framing.camera_y + (v.memory_count ? 19 : 0), -framing.distance},
                   framing.width + (floaty ? 22 : 0), height, floaty, hiding, upside_down};
    if (!hiding && !upside_down) {
        const Projection project(pose, pose.plant);
        const auto tip = project(plant_scale(crown_point, pose.width, pose.height));
        const int clearance = wears_hat(v) ? 7 : stage >= 2 ? 5 : 2;
        const int lower = std::max(0, clearance - tip.y) * 5;
        if (floaty) pose.plant.position.y -= lower;
        else pose.camera.y += lower;
    }
    return pose;
}

Point plant_head(const View& v, const PlantPose& pose, const Projection& project) {
    return project(plant_scale({0, v.growth == Growth::sprout ? 89 : 92, -38}, pose.width, pose.height));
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

bool on_plant_mesh(Point point, PlantMesh mesh, const PlantPose& pose, const Projection& project) {
    std::array<Point, 12> previous{}, current{};
    for (int row = 0; row < mesh.count; ++row) {
        for (int side = 0; side < mesh.sides; ++side) {
            current[side] = project(plant_scale(ring_vertex(mesh.rings[row], side * 360 / mesh.sides),
                                                pose.width, pose.height));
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

PlayTargets play_targets(const View& v, unsigned frame) {
    if (Renderer::sin_table[90] == 0) Renderer::initializeTrigTables();
    const auto pose = plant_pose(v, frame);
    const Projection project(pose, pose.plant);
    const Projection paw(pose, paw_pose(pose, v, frame));
    return {paw(plant_scale({-63, 90, -10}, pose.width, pose.height)),
            project(plant_scale(flower_anchor(wears_hat(v)), pose.width, pose.height))};
}

bool cactus_contains(const View& v, unsigned frame, Point point) {
    // Jet fills its trigonometry tables on the first draw; touches may come before.
    if (Renderer::sin_table[90] == 0) Renderer::initializeTrigTables();
    if (v.hidden || v.off || v.sun || v.bag_item != Item::none || v.game == MiniGame::bubbles) return false;
    if (has_thought(v) && std::abs(point.x - thought_center.x) <= thought_width / 2 &&
                         std::abs(point.y - thought_center.y) <= thought_height / 2) return false;
    const auto pose = plant_pose(v, frame);
    const Projection pot(pose, pose.pot);
    const auto rim = pot({0, soil_y, -59});
    if (point.y >= rim.y) return false;
    if (pose.hiding) {
        return v.variant == 0 && std::abs(point.x - rim.x) <= 9 && point.y >= rim.y - 8;
    }
    const Projection plant(pose, pose.plant);
    const Projection paw(pose, paw_pose(pose, v, frame));
    if (v.mood == Mood::peek && v.variant == 3) {
        const auto head = plant_head(v, pose, plant);
        const int x = point.x - head.x, y = point.y - head.y;
        if (x * x + y * y <= 20 * 20) return true;
    }
    // A child's finger is wider than the sprout (about 0.35 mm per pixel), so accept
    // touches up to 7 pixels around the plant.
    constexpr Point around[] = {{0, 0}, {-7, 0}, {7, 0}, {0, -7}, {0, 7}, {-5, -5}, {5, -5}, {-5, 5}, {5, 5}};
    for (const auto offset : around) {
        const Point p{point.x + offset.x, point.y + offset.y};
        if (p.y >= rim.y) continue;
        if (on_plant_mesh(p, trunk_mesh, pose, plant) ||
            (v.growth >= Growth::branch && on_plant_mesh(p, left_mesh, pose, paw)) ||
            (v.growth >= Growth::blossom && on_plant_mesh(p, right_mesh, pose, plant))) return true;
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
    shape_plant(trunk_, trunk_mesh, stem_, 100, 150);
    shape_plant(left_, left_mesh, bud_, 100, 150);
    shape_plant(right_, right_mesh, bud_, 100, 150);
    prepare(pot_);
    for (auto* object : {&pot_, &trunk_, &left_, &right_, &item_}) {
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
    for (auto* object : {&pot_, &trunk_, &left_, &right_}) object->enabled = false;
    camera_.setPosition(0, 0, -350);
    camera_.setFOV(camera_fov, size);
    camera_.nearPlane = 16;
    camera_.farPlane = 2'000;
    scene_.prepareFrame();
    item_.cullingMode = Renderer::CullingMode::CULL_BACKFACES;
    item_.vertices.clear();
    item_.triangles.clear();
    // Also prime the shared transform buffer with the largest mesh.
    draw(View{}, 0);
}

void Cactus::model(Item kind) {
    if (modeled_ == kind) return;
    modeled_ = kind;
    item_.vertices.clear();
    item_.triangles.clear();
    switch (kind) {
        case Item::berry:
            body_.color = 0xd32f;
            trim_.color = 0xf536;
            detail_.color = 0x758c;
            shell(item_, {{34, 0, 2, 2, trim_}, {29, 0, 32, 30, trim_}, {10, 0, 43, 37, body_},
                          {-16, 0, 35, 29, body_}, {-45, 0, 6, 6, body_}}, 10);
            box(item_, 0, 38, 0, 8, 26, 8, detail_);
            box(item_, 15, 44, 1, 31, 8, 16, detail_);
            break;
        case Item::water:
            body_.color = 0x4dbe;
            trim_.color = 0xbfff;
            detail_.color = 0xf2f1;
            shell(item_, {{26, 0, 1, 1, trim_}, {26, 0, 40, 40, trim_}, {18, 0, 40, 40, body_},
                          {16, 0, 37, 37, body_}, {-36, 0, 29, 29, trim_}, {-42, 0, 27, 27, body_}}, 10);
            box(item_, 3, 41, 0, 8, 34, 8, detail_);
            box(item_, -9, 54, 0, 26, 8, 8, detail_);
            break;
        case Item::cake:
            body_.color = 0xbc2a;
            trim_.color = 0xf639;
            detail_.color = 0xf6ad;
            shell(item_, {{10, 0, 1, 1, trim_}, {10, 0, 42, 40, trim_}, {0, 0, 46, 44, trim_},
                          {-13, 0, 43, 41, body_}, {-44, 0, 32, 30, body_}}, 10);
            box(item_, 0, 24, 1, 9, 30, 9, trim_);
            shell(item_, {{62, 1, 1, 1, detail_}, {47, 0, 9, 8, detail_}, {39, 0, 1, 1, detail_}}, 6);
            break;
        case Item::bubbles:
            body_.color = 0x759d;
            trim_.color = 0xf3b5;
            detail_.color = 0xb71f;
            shell(item_, {{52, 0, 1, 1, trim_}, {52, 0, 29, 23, trim_}, {31, 0, 29, 23, detail_},
                          {22, 0, 38, 30, body_}, {-42, 0, 38, 30, body_}, {-46, 0, 32, 25, body_}}, 8);
            box(item_, 0, -6, -29, 43, 33, 3, detail_);
            break;
        case Item::marble:
            body_.color = 0x64fc;
            trim_.color = 0xb45b;
            detail_.color = 0xa6bf;
            shell(item_, {{48, 0, 1, 1, detail_}, {39, 0, 27, 27, detail_}, {24, 0, 42, 42, body_},
                          {3, 0, 48, 48, trim_}, {-7, 0, 47, 47, body_}, {-35, 0, 33, 33, body_},
                          {-47, 0, 1, 1, body_}}, 12);
            break;
        case Item::blanket:
            body_.color = 0x659b;
            trim_.color = 0x4b94;
            detail_.color = 0xc6ff;
            box(item_, 0, 0, 0, 99, 71, 21, body_);
            for (const int y : {-28, 4, 28}) box(item_, 0, y, 0, 101, 9, 25, trim_);
            for (int x = -37; x <= 38; x += 15) box(item_, x, -38, 0, 7, 11, 8, detail_);
            break;
        case Item::hat:
            body_.color = 0xeaaf;
            trim_.color = 0xfe55;
            detail_.color = 0xffbb;
            shell(item_, {{59, -14, 1, 1, detail_}, {46, -13, 10, 10, body_},
                          {10, -5, 25, 21, body_}, {-27, 0, 41, 34, trim_},
                          {-38, 0, 43, 36, body_}, {-39, 0, 1, 1, body_}}, 10);
            break;
        case Item::lantern:
            body_.color = 0xa32a;
            trim_.color = 0xe50e;
            detail_.color = 0xfed2;
            shell(item_, {{38, 0, 2, 2, trim_}, {29, 0, 37, 34, body_}, {19, 0, 34, 32, detail_},
                          {-23, 0, 29, 25, body_}, {-34, 0, 37, 33, trim_},
                          {-44, 0, 29, 28, body_}}, 8);
            box(item_, 0, 48, 0, 24, 5, 6, body_);
            box(item_, -10, 41, 0, 5, 15, 6, body_);
            box(item_, 10, 41, 0, 5, 15, 6, body_);
            break;
        case Item::none: break;
    }
    prepare(item_);
}

void Cactus::draw_bag(const View& v) {
    model(v.bag_item);
    for (auto* o : {&pot_, &trunk_, &left_, &right_}) o->enabled = false;
    item_.enabled = true;
    const bool ready = v.bag_item != Item::cake || v.cake_ready;
    constexpr uint16_t background = 0xeed6;
    scene_.setBackcolor(background);
    scene_.setClearBuffer(true);
    sun_.color = {255, 246, 232};
    sun_.intensity = ready ? 170 : 72;
    ambient_.color = {172, 168, 175};
    camera_.setPosition(0, 0, -330);
    camera_.setRotation(0, 0, 0);
    camera_.setFOV(40, size);
    camera_.nearPlane = 16;
    camera_.farPlane = 2'000;
    const int yaw = 10 + Renderer::lookupSinI(static_cast<int>(v.bag_age) * 360 / 80) * 40 / unit;
    item_.setRotation(11, yaw, v.bag_item == Item::blanket ? -12 : 0);
    item_.setPosition(0, 13, 0);
    scene_.render();
    for (int y = 9; y <= 64; ++y) {
        for (int x = 10; x <= 70; ++x) {
            if (frame_[y * size + x] == background && (x - 40) * (x - 40) + (y - 36) * (y - 36) < 27 * 27) {
                frame_[y * size + x] = 0xf79c;
            }
        }
    }
    if (!v.asleep) {
        disk(frame_, {12, 66}, 8, 8, paper);
        disk(frame_, {67, 66}, 8, 8, paper);
        sprite(frame_, 9, 63, {"..11", ".11.", "11..", ".11.", "..11"}, {0x6b6d});
        sprite(frame_, 66, 63, {"11..", ".11.", "..11", ".11.", "11.."}, {0x6b6d});
    }
    disk(frame_, {40, 67}, 6, 5, ready ? uint16_t{0x8d92} : uint16_t{0xbd14});
    if (ready) sprite(frame_, 37, 65, {"....11", "1..11.", "1111..", ".11..."}, {paper});
    else moon(frame_, {40, 67});
}

const Frame& Cactus::draw(const View& v, unsigned frame) {
    if (v.off || v.hidden) {
        frame_.fill(0);
        return frame_;
    }
    if (v.sun) {
        sun_picker(frame_, v);
        return frame_;
    }
    if (v.bag_item != Item::none) {
        draw_bag(v);
        return frame_;
    }
    const auto stage = static_cast<unsigned>(v.growth);
    const auto pose = plant_pose(v, frame);
    const bool peeking = v.mood == Mood::peek;
    const bool night_time = v.light == Light::night;
    camera_.setRotation(camera_pitch, 0, 0);
    camera_.setFOV(camera_fov, size);
    camera_.setPosition(pose.camera);
    sun_.color = v.lantern ? Renderer::Color{255, 202, 117} : Renderer::Color{255, 246, 227};
    sun_.intensity = night_time ? v.lantern ? 151 : 89 : v.weather == Weather::rain ? 126 : 156;
    ambient_.color = night_time ? Renderer::Color{131, 140, 164} : Renderer::Color{176, 179, 176};
    soil_.color = v.wet ? 0x5a46 : 0x8b29;
    pot_.setPosition(pose.pot.position);
    pot_.setRotation(pose.pot.rotation);
    if (plant_width_ != pose.width || plant_height_ != pose.height) {
        plant_width_ = pose.width;
        plant_height_ = pose.height;
        shape_plant(trunk_, trunk_mesh, stem_, pose.width, pose.height);
        shape_plant(left_, left_mesh, bud_, pose.width, pose.height);
        shape_plant(right_, right_mesh, bud_, pose.width, pose.height);
    }
    for (auto* object : {&trunk_, &left_, &right_}) {
        object->setRotation(pose.plant.rotation);
        object->setPosition(pose.plant.position);
    }
    const auto left_pose = paw_pose(pose, v, frame);
    left_.setPosition(left_pose.position);
    for (auto* object : {&pot_, &trunk_, &left_, &right_, &item_}) object->enabled = false;
    scene_.setBackcolor(landscape(v).sky);
    scene_.setClearBuffer(true);
    scene_.render();
    horizon(frame_, v, frame, 40 + pose.pot.position.x / 6);
    if (v.game == MiniGame::marble) {
        marble_target(frame_, v);
        if (v.piece.y < 69) rolling_marble(frame_, v.piece);
    }

    // One mesh per pass keeps the triangle queue small. The depth buffer
    // stays in place so the pot and plant still occlude one another.
    scene_.setClearBuffer(false);
    pot_.enabled = true;
    scene_.render();
    pot_.enabled = false;
    if (!pose.hiding) {
        trunk_.enabled = true;
        scene_.render();
        trunk_.enabled = false;
        if (stage >= 1) {
            left_.enabled = true;
            scene_.render();
            left_.enabled = false;
        }
        if (stage >= 2) {
            right_.enabled = true;
            scene_.render();
            right_.enabled = false;
        }
    }
    const Projection project(pose, pose.plant);
    const Projection pot(pose, pose.pot);
    const auto head = plant_head(v, pose, project);
    const auto plant_point = [&](Vector3 point) {
        return project(plant_scale(point, pose.width, pose.height));
    };
    if (!pose.hiding) {
        face(frame_, v, head, frame, pose.upside_down ? -1 : 1);
        const auto crown = plant_point(crown_point);
        const bool hat = wears_hat(v) && !pose.upside_down;
        if (stage >= 2 && !pose.upside_down) {
            const auto blossom = plant_point(flower_anchor(hat));
            flower(frame_, {blossom.x, blossom.y + 1}, 3, 0xed14);
        }
        if (v.waving || stage == 3) {
            const Projection paw_project(pose, left_pose);
            const auto paw = paw_project(plant_scale({-63, 107, -10}, pose.width, pose.height));
            if (v.waving) {
                line(frame_, {paw.x - 10, paw.y - 5}, {paw.x - 7, paw.y - 4}, 0x986c);
                line(frame_, {paw.x - 7, paw.y - 10}, {paw.x - 5, paw.y - 7}, 0x986c);
            }
            if (stage == 3) {
                flower(frame_, paw, 2, 0xe436);
                flower(frame_, plant_point({65, 81, -12}), 2, 0xde5b);
            }
        }
        if (hat) item_sprite(frame_, Item::hat, {crown.x, crown.y - 1}, 1);
        if (peeking && v.variant == 3) {
            for (int i = 0; i < 7; ++i) {
                const int angle = i * 360 / 7;
                disk(frame_, {head.x + Renderer::lookupCosI(angle) * 11 / unit,
                              head.y + Renderer::lookupSinI(angle) * 12 / unit}, 4, 4, 0xf4d8);
            }
            disk(frame_, head, 9, 9, honey);
            eye(frame_, {head.x - 4, head.y}, false, false, 0);
            eye(frame_, {head.x + 4, head.y}, false, false, 0);
        }
    } else if (v.variant == 0) {
        const auto rim = pot({0, soil_y, -59});
        const auto peek = Point{rim.x, rim.y - 5};
        disk(frame_, {peek.x, peek.y + 1}, 10, 5, 0x7df0);
        eye(frame_, {peek.x - 4, peek.y}, false, false, 0);
        eye(frame_, {peek.x + 4, peek.y}, false, false, 0);
    }
    if (v.blanket) {
        const int dy = v.mood == Mood::blow ? static_cast<int>(frame % 3) : 0;
        const auto hem = pot({0, soil_y - 24, -61});
        sprite(frame_, hem.x - 11, hem.y - 4 + dy,
               {".222222222222222222222.", "21111111111111111111112", "21131113111311131113112",
                "21111111111111111111112", "21113111131111311113112", ".222222222222222222222.",
                "..1.1.1.1.1.1.1.1.1.1.."}, {0x659b, 0x4b94, 0xc6ff});
    }
    if (v.flower || v.seed) {
        const Point p{19, 65};
        if (v.flower) {
            line(frame_, {p.x, 70}, p, 0x6550);
            flower(frame_, p, 2, 0xf4b7);
        } else disk(frame_, p, 2, 1, 0x7a87);
    }
    if (v.lantern) {
        disk(frame_, {65, 62}, 11, 9, 0xa552);
        item_sprite(frame_, Item::lantern, {65, 62}, 2);
        for (int i = 0; i < 2; ++i) {
            const int phase = static_cast<int>(frame % 90) * 4 + i * 180;
            star(frame_, {63 + Renderer::lookupCosI(phase) * 11 / unit,
                          49 + Renderer::lookupSinI(phase) * 6 / unit}, honey);
        }
    }
    if (v.marble && v.game != MiniGame::marble) marble(frame_, {54, 72}, 3);
    personality(frame_, v, frame, head);
    const auto base = pose.floaty ? plant_point({0, 0, -26}) : Point{};
    gameplay(frame_, v, frame, base, head);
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
    if (v.mute_banner) {
        rect(frame_, 29, 3, 22, 11, 0x526d);
        sprite(frame_, 34, 6, {"..11..", ".111..", "1111..", ".111..", "..11.."}, {paper});
        if (v.muted) line(frame_, {39, 5}, {44, 11}, blush);
        else sprite(frame_, 40, 5, {"1..", ".1.", "..1", ".1.", "1.."}, {paper});
    }
    if (!v.asleep && v.light == Light::evening && (v.tired || v.mood == Mood::yawn)) moon(frame_, {67, 12});
    return frame_;
}

} // namespace mousse::cactus
