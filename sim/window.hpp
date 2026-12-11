#pragma once

#include "game.hpp"
#include <SDL.h>
#include <SDL_ttf.h>

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace mousse::sim {

enum class Action {
    up, left, down, right, counterclockwise, clockwise, flat,
    blow, shake, blanket, power, phase, flip, count, none
};

struct Controls {
    int turns = 0;
    bool face_down = false;
    Action held = Action::none;
    Action pulse = Action::none;
    Action hover = Action::none;
    uint32_t pulse_at = 0;
    Point previous_tilt{0, 0};

    void press(Point cursor, uint32_t now, Input& input);
    void activate(Action action, uint32_t now, Input& input);
    void motion(Point cursor);
    void release() { held = Action::none; }
    void tilt(uint32_t now, Point keys, Input& input);
};

class Screen {
public:
    explicit Screen(bool hidden);
    void draw(const Game& game, const Controls& controls = {}, bool asleep = false);
    void capture(const Game& game, const Controls& controls, bool asleep, const char* path);

private:
    struct Label {
        std::string text;
        int font;
        SDL_Color color;
        std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture;
        int width;
        int height;
    };

    void compose(const Game& game, const Controls& controls, bool asleep);
    void fill(SDL_Rect rect, SDL_Color color);
    void round(SDL_Rect rect, int radius, SDL_Color color);
    void label(const char* text, int x, int y, int font, SDL_Color color, bool centered = false);

    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window_;
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer_;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture_;
    std::array<std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)>, 3> fonts_;
    std::vector<Label> labels_;
    Frame frame_{};
};

} // namespace mousse::sim
