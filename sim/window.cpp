#include "window.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace mousse::sim {
namespace {

constexpr int width = 788;
constexpr int height = 634;
constexpr SDL_Rect display{40, 88, 400, 400};
constexpr int pixel = display.w / size;
constexpr SDL_Color paper{237, 239, 227, 255};
constexpr SDL_Color plum{58, 48, 61, 255};
constexpr SDL_Color rim{99, 86, 105, 255};
constexpr SDL_Color panel{248, 249, 242, 255};
constexpr SDL_Color button{229, 232, 217, 255};
constexpr SDL_Color highlight{198, 219, 170, 255};
constexpr SDL_Color outline{205, 211, 191, 255};
constexpr SDL_Color text{40, 49, 39, 255};
constexpr SDL_Color muted{79, 93, 73, 255};
constexpr SDL_Color off_screen{35, 40, 34, 255};
constexpr SDL_Color shade{88, 111, 77, 255};

enum Font { caption, normal, title };

struct Control {
    SDL_Rect bounds;
    const char* label;
};

constexpr std::array<Control, static_cast<size_t>(Action::count)> buttons{{
    {{652, 120, 44, 37}, nullptr},
    {{602, 162, 44, 37}, nullptr},
    {{652, 162, 44, 37}, nullptr},
    {{702, 162, 44, 37}, nullptr},
    {{508, 266, 76, 36}, "−90°"},
    {{590, 266, 76, 36}, "+90°"},
    {{672, 266, 82, 36}, "À plat"},
    {{508, 373, 119, 43}, "Souffler"},
    {{635, 373, 119, 43}, "Secouer"},
    {{508, 424, 119, 43}, "Faire dodo"},
    {{635, 424, 119, 43}, "Éteindre"},
    {{24, 565, 168, 37}, "Passer à la nuit"},
    {{640, 229, 114, 31}, "Retourner"},
}};

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

Action hit(Point cursor) {
    const SDL_Point at{cursor.x, cursor.y};
    for (size_t i = 0; i < buttons.size(); ++i) {
        if (SDL_PointInRect(&at, &buttons[i].bounds)) return static_cast<Action>(i);
    }
    return Action::none;
}

// RenderCopyEx turns the display clockwise. Inputs rotate back into game coordinates.
Point to_game(Point point, int turns, int max) {
    switch (turns) {
        case 1: return {point.y, max - point.x};
        case 2: return {max - point.x, max - point.y};
        case 3: return {max - point.y, point.x};
        default: return point;
    }
}

Point direction(Action action) {
    switch (action) {
        case Action::up: return {0, -80};
        case Action::left: return {-80, 0};
        case Action::down: return {0, 80};
        case Action::right: return {80, 0};
        default: return {0, 0};
    }
}

TTF_Font* open_font(int points, bool bold) {
    if (auto* font = TTF_OpenFontIndex("/System/Library/Fonts/Avenir Next.ttc",
                                       points, bold ? 2 : 7)) return font;
    auto* font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", points);
    require(font != nullptr, TTF_GetError());
    TTF_SetFontStyle(font, bold ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
    return font;
}

} // namespace

void Controls::press(Point cursor, uint32_t now, Input& input) {
    motion(cursor);
    if (hover != Action::none) {
        activate(hover, now, input);
        return;
    }

    const SDL_Point at{cursor.x, cursor.y};
    if (!face_down && SDL_PointInRect(&at, &display)) {
        const Point local{(cursor.x - display.x) / pixel, (cursor.y - display.y) / pixel};
        input.tap = to_game(local, turns, size - 1);
    }
}

void Controls::activate(Action action, uint32_t now, Input& input) {
    switch (action) {
        case Action::up:
        case Action::down:
        case Action::left:
        case Action::right:
            held = pulse = action;
            pulse_at = now;
            input.moved = true;
            break;
        case Action::counterclockwise: turns = (turns + 3) % 4; input.moved = true; break;
        case Action::clockwise: turns = (turns + 1) % 4; input.moved = true; break;
        case Action::flat: turns = 0; input.moved = true; break;
        case Action::blow: input.blow = true; break;
        case Action::shake: input.shake = true; break;
        case Action::blanket: input.blanket = true; break;
        case Action::power: input.power = true; break;
        case Action::phase: input.next_phase = true; break;
        case Action::flip:
            face_down = !face_down;
            held = pulse = Action::none;
            break;
        default: break;
    }
}

void Controls::motion(Point cursor) {
    hover = hit(cursor);
    if (held != Action::none && hover != held) release();
}

void Controls::tilt(uint32_t now, Point keys, Input& input) {
    input.face_down = face_down;
    if (face_down) {
        previous_tilt = {0, 0};
        return;
    }
    if (now - pulse_at >= 170) pulse = Action::none;
    Point force = direction(held != Action::none ? held : pulse);
    if (force.x == 0 && force.y == 0) force = keys;
    if (force.x == 0 && force.y == 0 && turns != 0) force.y = 95;
    const Point local = to_game(force, turns, 0);
    input.tilt_x = local.x;
    input.tilt_y = local.y;
    input.moved |= local.x != previous_tilt.x || local.y != previous_tilt.y;
    previous_tilt = local;
}

Screen::Screen(bool hidden)
    : window_(SDL_CreateWindow("Mousse", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               width, height, hidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_ALLOW_HIGHDPI),
              SDL_DestroyWindow),
      renderer_(nullptr, SDL_DestroyRenderer),
      texture_(nullptr, SDL_DestroyTexture),
      fonts_{{{open_font(13, false), TTF_CloseFont},
              {open_font(17, true), TTF_CloseFont},
              {open_font(32, true), TTF_CloseFont}}} {
    require(window_ != nullptr, SDL_GetError());
    renderer_.reset(SDL_CreateRenderer(window_.get(), -1, 0));
    require(renderer_ != nullptr, SDL_GetError());
    require(SDL_RenderSetLogicalSize(renderer_.get(), width, height) == 0, SDL_GetError());
    texture_.reset(SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_RGB565,
                                    SDL_TEXTUREACCESS_STREAMING, size, size));
    require(texture_ != nullptr, SDL_GetError());
    require(SDL_SetTextureScaleMode(texture_.get(), SDL_ScaleModeNearest) == 0, SDL_GetError());
    if (!hidden) SDL_RaiseWindow(window_.get());
}

void Screen::draw(const Game& game, const Controls& controls, bool asleep) {
    compose(game, controls, asleep);
    SDL_RenderPresent(renderer_.get());
}

void Screen::capture(const Game& game, const Controls& controls, bool asleep, const char* path) {
    compose(game, controls, asleep);
    std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> pixels(
        SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888),
        SDL_FreeSurface);
    require(pixels != nullptr, SDL_GetError());
    require(SDL_RenderReadPixels(renderer_.get(), nullptr, SDL_PIXELFORMAT_ARGB8888,
                                 pixels->pixels, pixels->pitch) == 0, SDL_GetError());
    require(SDL_SaveBMP(pixels.get(), path) == 0, SDL_GetError());
}

void Screen::fill(SDL_Rect rect, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer_.get(), color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(renderer_.get(), &rect);
}

void Screen::round(SDL_Rect rect, int radius, SDL_Color color) {
    fill({rect.x, rect.y + radius, rect.w, rect.h - 2 * radius}, color);
    for (int i = 0; i < radius; ++i) {
        const int distance = radius - i - 1;
        const int inset = radius - static_cast<int>(std::sqrt(radius * radius - distance * distance));
        fill({rect.x + inset, rect.y + i, rect.w - 2 * inset, 1}, color);
        fill({rect.x + inset, rect.y + rect.h - 1 - i, rect.w - 2 * inset, 1}, color);
    }
}

void Screen::label(const char* string, int x, int y, int font, SDL_Color color, bool centered) {
    auto entry = std::find_if(labels_.begin(), labels_.end(), [&](const Label& current) {
        return current.font == font && current.text == string && current.color.r == color.r &&
               current.color.g == color.g && current.color.b == color.b;
    });
    if (entry == labels_.end()) {
        std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
            TTF_RenderUTF8_Blended(fonts_[font].get(), string, color), SDL_FreeSurface);
        require(surface != nullptr, TTF_GetError());
        std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture(
            SDL_CreateTextureFromSurface(renderer_.get(), surface.get()), SDL_DestroyTexture);
        require(texture != nullptr, SDL_GetError());
        SDL_SetTextureScaleMode(texture.get(), SDL_ScaleModeLinear);
        labels_.push_back({string, font, color, std::move(texture), surface->w, surface->h});
        entry = labels_.end() - 1;
    }
    const SDL_Rect destination{centered ? x - entry->width / 2 : x,
                               y - entry->height / 2, entry->width, entry->height};
    SDL_RenderCopy(renderer_.get(), entry->texture.get(), nullptr, &destination);
}

void Screen::compose(const Game& game, const Controls& controls, bool asleep) {
    SDL_SetRenderDrawColor(renderer_.get(), paper.r, paper.g, paper.b, paper.a);
    require(SDL_RenderClear(renderer_.get()) == 0, SDL_GetError());

    label("Mousse", 25, 36, title, text);
    round({24, 72, 432, 432}, 22, plum);
    round({34, 82, 412, 412}, 13, rim);
    if (controls.face_down) {
        round(display, 11, plum);
        label("Écran face en bas", 240, 260, title, paper, true);
        if (asleep) {
            label("En pause", 240, 310, normal, highlight, true);
        } else {
            const uint32_t elapsed = game.face_down_ms();
            const bool before_dodo = elapsed < face_down_dodo_ms;
            const uint32_t deadline = before_dodo ? face_down_dodo_ms : face_down_power_ms;
            const auto seconds = (deadline - elapsed + 999) / 1'000;
            const auto countdown = (before_dodo ? "Dodo dans " : "Extinction dans ") +
                                   std::to_string(seconds) + " s";
            label(countdown.c_str(), 240, 310, normal, highlight, true);
        }
    } else if (asleep) {
        fill(display, off_screen);
    } else {
        game.draw(frame_);
        require(SDL_UpdateTexture(texture_.get(), nullptr, frame_.data(), size * sizeof(uint16_t)) == 0,
                SDL_GetError());
        require(SDL_RenderCopyEx(renderer_.get(), texture_.get(), nullptr, &display,
                                 controls.turns * 90.0, nullptr, SDL_FLIP_NONE) == 0, SDL_GetError());
    }

    constexpr Point markers[] = {{240, 78}, {450, 288}, {240, 498}, {30, 288}};
    const auto marker = markers[controls.turns];
    if (!controls.face_down) round({marker.x - 3, marker.y - 3, 6, 6}, 3, highlight);
    const auto state = game.status();
    const char* stages[] = {"Bébé", "Jeune", "Adulte"};
    label(stages[static_cast<unsigned>(state.stage)], 25, 528, normal, text);
    label(asleep ? "En pause" : state.night ? "Nuit dans la mare" : "Jour dans la mare",
          25, 550, caption, muted);
    if (!asleep && !controls.face_down && !game.tucked()) {
        label("Touche une goutte, une baie ou Mousse", 214, 583, caption, muted);
    }

    round({479, 72, 289, 544}, 18, outline);
    round({480, 73, 287, 542}, 17, panel);
    label("Incliner", 508, 99, normal, text);
    round({512, 132, 66, 66}, 33, outline);
    round({513, 133, 64, 64}, 32, button);
    fill({522, 164, 46, 1}, outline);
    fill({544, 142, 1, 46}, outline);
    const int bubble_x = 545 + (asleep ? 0 : controls.previous_tilt.x / 5);
    const int bubble_y = 165 + (asleep ? 0 : controls.previous_tilt.y / 5);
    round({bubble_x - 8, bubble_y - 8, 16, 16}, 8, muted);
    round({bubble_x - 6, bubble_y - 6, 12, 12}, 6, highlight);
    label("Maintiens une flèche pour pencher.", 508, 220, caption, muted);
    label("Tourner l’écran", 508, 245, normal, text);
    fill({508, 325, 246, 1}, outline);
    label("Actions", 508, 350, normal, text);

    fill({508, 487, 246, 1}, outline);
    label("Besoins", 508, 508, normal, text);
    constexpr const char* needs[] = {"Faim", "Soif", "Envie de jouer", "Fatigue"};
    for (size_t i = 0; i < state.needs.size(); ++i) {
        const int x = 508 + static_cast<int>(i % 2) * 127;
        const int y = 536 + static_cast<int>(i / 2) * 40;
        label(needs[i], x, y, caption, muted);
        for (unsigned segment = 0; segment < max_need; ++segment) {
            const bool filled = segment < state.needs[i];
            round({x + static_cast<int>(segment) * 31, y + 11, 26, 7}, 3,
                  filled ? (asleep ? muted : shade) : outline);
        }
    }

    for (size_t i = 0; i < buttons.size(); ++i) {
        const auto action = static_cast<Action>(i);
        const auto& control = buttons[i];
        if (asleep && action == Action::phase) continue;
        const bool active = action == controls.held || action == controls.pulse ||
                            action == controls.hover || (asleep && action == Action::power) ||
                            (controls.face_down && action == Action::flip);
        round(control.bounds, 9, active ? highlight : outline);
        const auto& r = control.bounds;
        round({r.x + 1, r.y + 1, r.w - 2, r.h - 2}, 8, active ? highlight : button);
        const int x = r.x + r.w / 2;
        const int y = r.y + r.h / 2;
        if (control.label) {
            const char* name = control.label;
            if (asleep && action == Action::power) name = "Allumer";
            if (state.night && action == Action::phase) name = "Passer au jour";
            if (game.tucked() && action == Action::blanket) name = "Réveiller";
            if (controls.face_down && action == Action::flip) name = "Face en haut";
            label(name, x, y, normal, text, true);
        } else {
            const Point force = direction(action);
            const int dx = force.x / 80;
            const int dy = force.y / 80;
            SDL_SetRenderDrawColor(renderer_.get(), text.r, text.g, text.b, text.a);
            for (int i = 0; i < 2; ++i) {
                const int tip_x = x + 7 * dx + i * dy;
                const int tip_y = y + 7 * dy + i * dx;
                SDL_RenderDrawLine(renderer_.get(), tip_x, tip_y, tip_x - 14 * dx, tip_y - 14 * dy);
                SDL_RenderDrawLine(renderer_.get(), tip_x, tip_y, tip_x - 6 * dx - 5 * dy,
                                   tip_y - 6 * dy + 5 * dx);
                SDL_RenderDrawLine(renderer_.get(), tip_x, tip_y, tip_x - 6 * dx + 5 * dy,
                                   tip_y - 6 * dy - 5 * dx);
            }
        }
    }
}

} // namespace mousse::sim
