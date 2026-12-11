#include "window.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unistd.h>

namespace {

using mousse::Game;
using mousse::Input;
using mousse::Snapshot;
namespace fs = std::filesystem;

using mousse::sim::Action;
using mousse::sim::Controls;
using mousse::sim::Screen;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

Snapshot load(const fs::path& path) {
    Snapshot saved{};
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto length = file.tellg();
    if (length != static_cast<std::streamoff>(saved.size()) &&
        length != mousse::legacy_save_size) return {};
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(saved.data()), static_cast<std::streamsize>(length))) return {};
    if (length == mousse::legacy_save_size && saved[0] != 1) return {};
    return saved;
}

bool save(const fs::path& path, const Snapshot& saved) {
    auto temporary = path;
    temporary += ".tmp";
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(saved.data()), saved.size());
    file.close();
    if (!file) return false;

    std::error_code error;
    fs::rename(temporary, path, error);
    return !error;
}

int play(Screen& screen) {
    char* directory = SDL_GetPrefPath("Mousse", "Mousse");
    require(directory != nullptr, SDL_GetError());
    const fs::path path = fs::path(directory) / "pond.bin";
    SDL_free(directory);

    Game game;
    game.wake(SDL_GetTicks(), load(path));
    Controls controls;
    bool asleep = false;
    bool running = true;
    bool dirty = false;
    uint32_t last_write = 0;
    while (running) {
        Input input;
        const Controls previous = controls;
        const uint32_t previous_flip_second = game.face_down_ms() / 1'000;
        const uint32_t now = SDL_GetTicks();
        bool redraw = false;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_WINDOWEVENT:
                    if (event.window.event == SDL_WINDOWEVENT_EXPOSED) redraw = true;
                    if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST ||
                        event.window.event == SDL_WINDOWEVENT_LEAVE) {
                        controls.release();
                        controls.motion({-1, -1});
                    }
                    break;
                case SDL_MOUSEMOTION:
                    controls.motion({event.motion.x, event.motion.y});
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (event.button.button == SDL_BUTTON_LEFT) {
                        controls.press({event.button.x, event.button.y}, now, input);
                    }
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (event.button.button == SDL_BUTTON_LEFT) controls.release();
                    break;
                case SDL_KEYDOWN:
                    if (event.key.repeat) break;
                    switch (event.key.keysym.sym) {
                        case SDLK_ESCAPE: running = false; break;
                        case SDLK_SPACE: controls.activate(Action::blanket, now, input); break;
                        case SDLK_p: controls.activate(Action::power, now, input); break;
                        case SDLK_f: controls.activate(Action::blow, now, input); break;
                        case SDLK_s: controls.activate(Action::shake, now, input); break;
                        case SDLK_n: controls.activate(Action::phase, now, input); break;
                        case SDLK_r: controls.activate(Action::flip, now, input); break;
                        case SDLK_q: controls.activate(Action::counterclockwise, now, input); break;
                        case SDLK_e: controls.activate(Action::clockwise, now, input); break;
                        default: break;
                    }
                    break;
                default:
                    break;
            }
        }

        const Uint8* keys = SDL_GetKeyboardState(nullptr);
        controls.tilt(now, {80 * (keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT]),
                            80 * (keys[SDL_SCANCODE_DOWN] - keys[SDL_SCANCODE_UP])}, input);
        if (running && asleep && input.power) {
            game.wake(now, game.snapshot());
            asleep = false;
            input = {};
        }
        if (!asleep) {
            if (!running) input.power = true;
            const auto effects = game.update(now, input);
            redraw |= effects.redraw || effects.sleep;
            dirty |= effects.save;
            asleep = effects.sleep;
        }

        if (redraw || controls.turns != previous.turns || controls.hover != previous.hover ||
            controls.face_down != previous.face_down ||
            game.face_down_ms() / 1'000 != previous_flip_second ||
            controls.held != previous.held || controls.pulse != previous.pulse ||
            controls.previous_tilt.x != previous.previous_tilt.x ||
            controls.previous_tilt.y != previous.previous_tilt.y) {
            screen.draw(game, controls, asleep);
        }

        if (dirty && (now - last_write >= 1'000 || !running || (asleep && redraw))) {
            if (save(path, game.snapshot())) {
                dirty = false;
            } else {
                std::fprintf(stderr, "Impossible de sauvegarder %s\n", path.c_str());
            }
            last_write = now;
        }
        SDL_Delay(10);
    }
    return dirty ? 1 : 0;
}

void check(Screen& screen) {
    Game game;
    game.wake(0);
    require(game.update(0).redraw, "Missing first frame");
    mousse::Frame first, happy, tucked;
    game.draw(first);
    screen.draw(game);

    Input input;
    input.tap = {41, 43};
    require(game.update(1, input).redraw, "Touch did not redraw");
    game.draw(happy);
    require(happy != first, "Touch did not animate the pet");
    require(!game.update(99).redraw, "Animation exceeded 10 frames per second");

    input.tap = {67, 68};
    game.update(100, input);
    input.tap = {-1, -1};
    input.tilt_x = 80;
    input.tilt_y = -15;
    bool ate = false;
    for (uint32_t t = 200; t < 2'000; t += 100) {
        ate |= game.update(t, input).save;
    }
    require(ate && game.snapshot()[1] == 1, "Tilt did not roll the berry to the pet");

    input = {};
    input.tap = {13, 65};
    require(game.update(1'950, input).save, "Sipping did not save");
    require(game.status().needs[static_cast<unsigned>(mousse::Need::thirst)] == 0,
            "The drop did not relieve thirst");
    require(game.status().stage == mousse::Stage::young, "Three care actions did not grow Mousse");

    input = {};
    input.blanket = true;
    require(game.update(2'000, input).save, "Blanket state did not save");
    game.draw(tucked);
    require(tucked != first && tucked != happy, "Blanket did not change the scene");
    require(!game.update(61'999).sleep && game.update(62'000).sleep, "Idle timeout failed");
    screen.draw(game, {}, true);
    const auto saved = game.snapshot();
    game.draw(tucked);
    require(!game.update(3'600'000, input).redraw && game.snapshot() == saved,
            "The state changed while switched off");

    char directory[] = "/tmp/mousse-check.XXXXXX";
    require(mkdtemp(directory) != nullptr, "Could not create temporary directory");
    const fs::path path = fs::path(directory) / "pond.bin";
    const bool saved_to_disk = save(path, saved);
    const auto from_disk = load(path);
    const std::array<uint8_t, mousse::legacy_save_size> legacy{1, 2, 1, 33};
    std::ofstream old_file(path, std::ios::binary | std::ios::trunc);
    old_file.write(reinterpret_cast<const char*>(legacy.data()), legacy.size());
    old_file.close();
    Game migrated;
    migrated.wake(0, load(path));
    fs::remove_all(directory);
    require(migrated.snapshot()[1] == 2 && migrated.tucked(), "Legacy save was lost");
    require(saved_to_disk && from_disk == saved, "Save did not survive reloading");
    Game restarted;
    restarted.wake(600'000, from_disk);
    mousse::Frame restored;
    restarted.draw(restored);
    require(restarted.snapshot() == saved && restored == tucked, "Wake lost the saved scene");
    screen.draw(restarted);

    auto invalid = saved;
    invalid[3] ^= 1;
    restarted.wake(UINT32_MAX - 100, invalid);
    require(restarted.snapshot()[1] == 0 && restarted.snapshot()[2] == 0, "Invalid save was accepted");
    require(restarted.update(59'899).sleep, "Idle timeout failed when the clock wrapped");
    Controls controls;
    Game gestures;
    gestures.wake(0);
    gestures.update(0);

    input = {};
    controls.press({568, 394}, 1, input);
    require(input.blow && gestures.update(1, input).redraw, "Blow button did not trigger a gust");
    mousse::Frame windy;
    gestures.draw(windy);
    require(windy != first && gestures.snapshot()[1] == 0, "Blow did not animate the scene");

    input = {};
    controls.press({694, 394}, 2, input);
    require(input.shake && gestures.update(2, input).redraw, "Shake button did not trigger ripples");
    mousse::Frame ripples;
    gestures.draw(ripples);
    require(ripples != windy && ripples != first, "Shake did not change the scene");

    gestures.wake(0);
    gestures.update(0);
    input = {};
    controls.press({628, 284}, 3, input);
    controls.tilt(3, {0, 0}, input);
    require(controls.turns == 1 && input.tilt_x == 95 && input.tilt_y == 0, "Turn did not rotate gravity");
    input = {};
    controls.press({40 + (79 - 43) * 5 + 2, 88 + 41 * 5 + 2}, 4, input);
    require(input.tap.x == 41 && input.tap.y == 43, "Turn did not rotate touch coordinates");
    input = {};
    controls.tilt(100, {0, 0}, input);
    require(gestures.update(100, input).redraw, "Tilt did not animate the pet");
    mousse::Frame tilted;
    gestures.draw(tilted);
    require(tilted != first, "Tilt frame did not change");
    screen.draw(gestures, controls);

    input = {};
    controls.press({713, 284}, 120, input);
    controls.press({674, 138}, 120, input);
    controls.release();
    controls.tilt(220, {0, 0}, input);
    require(controls.turns == 0 && input.tilt_y == -80, "Click did not hold tilt for one frame");
    controls.tilt(300, {0, 0}, input);
    require(input.tilt_x == 0 && input.tilt_y == 0, "Released tilt did not return to flat");

    gestures.wake(0);
    input = {};
    controls.press({694, 445}, 10, input);
    require(input.power && gestures.update(10, input).sleep, "Power click did not sleep");
    screen.draw(gestures, controls, true);
    Game cycle;
    cycle.wake(0);
    input = {};
    input.moved = true;
    cycle.update(45'000, input);
    require(!cycle.status().night &&
            cycle.status().needs[static_cast<unsigned>(mousse::Need::rest)] == 1,
            "Daytime did not increase fatigue");
    cycle.update(mousse::phase_ms - 1, input);
    require(!cycle.status().night, "Night began too early");
    require(cycle.update(mousse::phase_ms).redraw && cycle.status().night, "Night did not begin");
    mousse::Frame night_frame;
    cycle.draw(night_frame);
    require(night_frame[0] != first[0], "Night did not change the sky");

    input = {};
    input.blanket = true;
    cycle.update(91'000, input);
    const auto fatigue = cycle.status().needs[static_cast<unsigned>(mousse::Need::rest)];
    cycle.update(105'999);
    require(cycle.status().needs[static_cast<unsigned>(mousse::Need::rest)] == fatigue,
            "Fatigue fell before enough time was spent resting");
    cycle.update(106'000);
    require(cycle.status().needs[static_cast<unsigned>(mousse::Need::rest)] + 1 == fatigue,
            "Rest did not relieve fatigue");

    input = {};
    input.moved = true;
    cycle.update(150'000, input);
    cycle.update(2 * mousse::phase_ms);
    require(!cycle.status().night, "Dawn did not return");
    input = {};
    controls.press({108, 584}, 181'000, input);
    require(input.next_phase && cycle.update(181'000, input).save && cycle.status().night,
            "Phase button did not switch to night");
    screen.draw(cycle, controls);

    Game growth;
    growth.wake(0);
    input = {};
    input.moved = true;
    for (uint32_t t = 40'000; t <= 120'000; t += 40'000) growth.update(t, input);
    input = {};
    input.tap = {13, 65};
    for (uint32_t t = 120'100; t <= 120'300; t += 100) growth.update(t, input);
    require(growth.status().stage == mousse::Stage::young, "Drinking did not reach the young stage");
    input.tap = {41, 43};
    for (uint32_t t = 120'400; t <= 120'600; t += 100) growth.update(t, input);
    input = {};
    input.blanket = true;
    growth.update(121'000, input);
    growth.update(136'000);
    require(growth.status().stage == mousse::Stage::adult, "Care and rest did not reach the adult stage");

    Game in_flight;
    in_flight.wake(0);
    input = {};
    input.tap = {67, 68};
    in_flight.update(100, input);
    input = {};
    input.tilt_x = 80;
    in_flight.update(300, input);
    input = {};
    input.power = true;
    require(in_flight.update(301, input).save, "Power did not request a save");
    const auto paused = in_flight.snapshot();
    mousse::Frame before_off, after_off;
    in_flight.draw(before_off);
    in_flight.wake(1'000'000, paused);
    in_flight.draw(after_off);
    require(before_off == after_off && paused == in_flight.snapshot(),
            "Restart lost the berry or the scene");
    Game flipped;
    Controls flip_controls;
    flipped.wake(0);
    input = {};
    flip_controls.press({697, 245}, 100, input);
    flip_controls.tilt(100, {0, 0}, input);
    require(input.face_down, "Flip button did not simulate the orientation");
    flipped.update(100, input);
    require(!flipped.update(100 + mousse::face_down_dodo_ms - 1, input).sleep &&
            !flipped.tucked(), "Face down put Mousse to bed too soon");
    require(flipped.update(100 + mousse::face_down_dodo_ms, input).save &&
            flipped.tucked(), "Face down did not put Mousse to bed");
    screen.draw(flipped, flip_controls);

    const uint32_t almost_off = 100 + mousse::face_down_power_ms - 1;
    require(!flipped.update(almost_off, input).sleep, "Face down powered off too soon");
    input = {};
    flip_controls.press({697, 245}, almost_off, input);
    flip_controls.tilt(almost_off, {0, 0}, input);
    require(!input.face_down && !flipped.update(almost_off, input).sleep &&
            flipped.tucked(), "Returning face up did not cancel cutoff and keep Mousse tucked");
    input.tap = {41, 43};
    require(flipped.update(almost_off + 1, input).save && !flipped.tucked(),
            "Face up did not restore touch");

    flipped.wake(0);
    input = {};
    input.face_down = true;
    flipped.update(0, input);
    const auto face_cutoff = flipped.update(mousse::face_down_power_ms, input);
    require(face_cutoff.sleep && face_cutoff.save && flipped.tucked(),
            "A full minute face down did not request the usual power cutoff");
    flipped.wake(1'000'000, flipped.snapshot());
    require(flipped.tucked() && flipped.face_down_ms() == 0,
            "The post-cutoff save did not preserve the blanket");

    std::puts("Mousse : croissance, besoins, cycle, retournement et reprise après extinction vérifiés.");
}

} // namespace

int main(int argc, char** argv) {
    try {
        const bool verify = argc == 2 && std::string(argv[1]) == "--check";
        const bool capture = argc == 3 && std::string(argv[1]) == "--capture";
        require(argc == 1 || verify || capture, "Usage: mousse-sim [--check | --capture file.bmp]");
        require(SDL_Init(SDL_INIT_VIDEO) == 0, SDL_GetError());
        std::atexit(SDL_Quit);
        require(TTF_Init() == 0, TTF_GetError());
        std::atexit(TTF_Quit);
        Screen screen(verify || capture);
        if (verify) {
            check(screen);
        } else if (capture) {
            Game game;
            game.wake(0);
            screen.capture(game, {}, false, argv[2]);
        } else {
            return play(screen);
        }
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
