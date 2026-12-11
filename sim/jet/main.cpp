#include "cactus.hpp"
#include "demo.hpp"
#include <SDL.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

using mousse::Frame;
using mousse::Point;
using mousse::size;
using mousse::panda::backdrop;
using mousse::panda::Clip;
using mousse::panda::demo_frames;
using mousse::panda::demo_pose;
using mousse::panda::frame_ms;
using mousse::panda::Panda;
using mousse::cactus::CactusProgress;
using mousse::cactus::Condition;
using mousse::cactus::Mechanics;
using mousse::cactus::Seconds;
constexpr Seconds hour = 3600;
constexpr Seconds day = 24 * hour;

struct FrameRequest {
    Clip clip;
    unsigned index;
};

class Playback {
public:
    explicit Playback(uint32_t now) : started_(now) {}

    void key(SDL_Keycode key, uint32_t now) {
        switch (key) {
            case SDLK_s: toggle(Clip::sleepy, now); break;
            case SDLK_r: toggle(Clip::grumpy, now); break;
            case SDLK_SPACE: play(Clip::dance, now); break;
            default: break;
        }
    }

    void play(Clip clip, uint32_t now) {
        active_ = clip;
        started_ = now;
    }

    FrameRequest frame(uint32_t now) {
        if ((active_ == Clip::eat || active_ == Clip::dance) && now - started_ >= 1'500) {
            play(mood_, now);
        }
        return {active_, (now - started_) / frame_ms};
    }

private:
    void toggle(Clip requested, uint32_t now) {
        mood_ = mood_ == requested ? Clip::idle : requested;
        play(mood_, now);
    }

    Clip mood_ = Clip::idle;
    Clip active_ = Clip::idle;
    uint32_t started_;
};

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void capture(const char* name, const Frame& frame) {
    const std::string path = std::string("build/jet-") + name + ".ppm";
    std::ofstream out(path, std::ios::binary);
    constexpr int scale = 3;
    out << "P6\n" << size * scale << ' ' << size * scale << "\n255\n";
    for (int y = 0; y < size * scale; ++y) {
        for (int x = 0; x < size * scale; ++x) {
            const uint16_t color = frame[y / scale * size + x / scale];
            const unsigned char rgb[] = {
                static_cast<unsigned char>((color >> 11) * 255 / 31),
                static_cast<unsigned char>(((color >> 5) & 63) * 255 / 63),
                static_cast<unsigned char>((color & 31) * 255 / 31),
            };
            out.write(reinterpret_cast<const char*>(rgb), sizeof(rgb));
        }
    }
    require(out.good(), "Cannot write panda preview");
}

void check(Panda& panda) {
    Playback playback(0);
    require(playback.frame(0).clip == Clip::idle, "Panda should start in idle");
    playback.key(SDLK_s, 10);
    require(playback.frame(3'000).clip == Clip::sleepy, "S did not keep the sleepy mood active");
    playback.play(Clip::eat, 3'001);
    require(playback.frame(3'002).clip == Clip::eat && playback.frame(4'501).clip == Clip::sleepy,
            "Eating did not return to the selected mood");
    playback.key(SDLK_r, 4'510);
    require(playback.frame(6'000).clip == Clip::grumpy, "R did not switch to the grumpy mood");
    playback.key(SDLK_r, 6'001);
    require(playback.frame(6'002).clip == Clip::idle, "R did not toggle off the grumpy mood");
    playback.key(SDLK_s, 6'003);
    playback.key(SDLK_s, 6'004);
    require(playback.frame(6'005).clip == Clip::idle, "S did not toggle off the sleepy mood");

    const auto idle = panda.draw(Clip::idle, 0, {0, 0});
    const auto eat = panda.draw(Clip::eat, 3, {0, 0});
    const auto tilted = panda.draw(Clip::eat, 3, {80, -45});
    const auto tilted_other_pose = panda.draw(Clip::eat, 0, {80, -45});
    const auto dance = panda.draw(Clip::dance, 3, {0, 0});
    const auto sleepy = panda.draw(Clip::sleepy, 12, {0, 0});
    const auto grumpy = panda.draw(Clip::grumpy, 9, {0, 0});
    require(std::count(idle.begin(), idle.end(), backdrop) < 5'800, "Panda is missing");
    require(idle != eat && eat != tilted && tilted != tilted_other_pose && dance != idle,
            "The animation or live tilt did not change the rendered panda");
    require(sleepy != idle && grumpy != idle && sleepy != grumpy &&
            sleepy != panda.draw(Clip::sleepy, 0, {0, 0}) && grumpy != panda.draw(Clip::grumpy, 5, {0, 0}) &&
            sleepy != panda.draw(Clip::sleepy, 12, {80, 0}) && grumpy != panda.draw(Clip::grumpy, 9, {80, 0}),
            "A mood is missing its appearance, animation or tilt");
    for (const Clip clip : {Clip::idle, Clip::eat, Clip::dance, Clip::sleepy, Clip::grumpy}) {
        for (const int x : {-80, 0, 80}) {
            for (const int y : {-80, 0, 80}) {
                for (unsigned index = 0; index < std::size(asset::sleepy); ++index) {
                    const auto& frame = panda.draw(clip, index, {x, y});
                    for (int i = 0; i < size; ++i) {
                        require(frame[i] == backdrop && frame[(size - 1) * size + i] == backdrop &&
                                frame[i * size] == backdrop && frame[i * size + size - 1] == backdrop,
                                "The panda is clipped at the edge of the screen");
                    }
                }
            }
        }
    }
    capture("idle", idle);
    capture("eat", eat);
    capture("tilt", tilted);
    capture("dance", dance);
    capture("sleepy", sleepy);
    capture("grumpy", grumpy);

    using Clock = std::chrono::steady_clock;
    constexpr int frames = 2'000;
    const auto start = Clock::now();
    for (int i = 0; i < frames; ++i) {
        panda.draw(Clip::eat, i, {i % 161 - 80, 0});
    }
    const auto elapsed = std::chrono::duration<double, std::milli>(Clock::now() - start);
    std::printf("%zu triangles, %zu bytes of model data, %zu bytes per RGB565 frame\n",
                std::size(asset::triangles),
                sizeof(asset::vertices) + sizeof(asset::triangles) + sizeof(asset::pixels) +
                    sizeof(asset::idle) + sizeof(asset::eat) + sizeof(asset::dance) +
                    sizeof(asset::sleepy) + sizeof(asset::grumpy),
                sizeof(Frame));
    std::printf("%d rendered %dx%d frames on Mac: %.3f ms/frame (render only)\n",
                frames, size, size, elapsed.count() / frames);
}

void write_frame(const Frame& frame) {
    require(std::fwrite(frame.data(), sizeof(Frame::value_type), frame.size(), stdout) == frame.size(),
            "Cannot write demo frame");
}

void export_demo(Panda& panda) {
    for (unsigned index = 0; index < demo_frames; ++index) {
        const auto pose = demo_pose(index);
        write_frame(panda.draw(pose.clip, pose.index, pose.tilt));
    }
}

void export_cactus(mousse::cactus::Cactus& cactus) {
    using mousse::cactus::Action;
    struct Cue { unsigned at; Action action; };
    constexpr Cue cues[] = {
        {46, Action::stroke}, {49, Action::stroke}, {52, Action::stroke}, {55, Action::stroke},
        {67, Action::night}, {68, Action::sleep}, {87, Action::stroke}, {91, Action::stroke},
        {102, Action::rain}, {107, Action::shake}, {120, Action::grow},
        {135, Action::rain}, {135, Action::night}, {138, Action::grow},
        {150, Action::bruise},
    };
    mousse::cactus::Playback playback;
    auto next = std::begin(cues);
    for (unsigned index = 0; index < 184; ++index) {
        if (index == 5 || index == 22 || index == 156) playback.toggle_bag(index);
        if (index == 27 || index == 160 || index == 164 || index == 166) {
            playback.bag_gesture({40, 58}, {40, 41}, index);
        }
        if (index == 13 || index == 33 || index == 168) {
            playback.bag_gesture({40, 32}, {40, 32}, index);
        }
        while (next != std::end(cues) && next->at == index) playback.act((next++)->action, index);
        write_frame(playback.draw(cactus, index));
    }
}

void export_cactus_bag(mousse::cactus::Cactus& cactus) {
    mousse::cactus::Playback playback;
    playback.advance(14 * day);
    constexpr unsigned item_duration = 80;
    playback.toggle_bag(0);
    for (unsigned index = 0; index < mousse::cactus::bag_item_count * item_duration; ++index) {
        if (index > 0 && index % item_duration == 0) playback.bag_gesture({40, 48}, {40, 25}, index);
        write_frame(playback.draw(cactus, index));
    }
}

void export_cactus_reactions(mousse::cactus::Cactus& cactus) {
    using mousse::cactus::Action;
    struct Cue { unsigned at; Action action; };
    constexpr Cue cues[] = {
        {0, Action::grow}, {0, Action::next_condition},
        {41, Action::next_condition}, {41, Action::next_condition},
        {83, Action::next_condition}, {83, Action::next_condition}, {83, Action::next_condition},
        {111, Action::sleep}, {128, Action::stroke}, {132, Action::stroke}, {148, Action::shake},
        {165, Action::shake}, {168, Action::shake}, {171, Action::shake}, {188, Action::blow},
        {210, Action::bruise},
    };
    mousse::cactus::Playback playback;
    auto next = std::begin(cues);
    for (unsigned index = 0; index < 261; ++index) {
        while (next != std::end(cues) && next->at == index) playback.act((next++)->action, index);
        if (index == 12 || index == 53 || index == 224) playback.toggle_bag(index);
        if (index == 57 || index == 228 || index == 232 || index == 236) playback.bag_gesture({40, 48}, {40, 25}, index);
        if (index == 20 || index == 63 || index == 240) playback.bag_gesture({40, 32}, {40, 32}, index);
        write_frame(playback.draw(cactus, index));
    }
}

void export_cactus_growth(mousse::cactus::Cactus& cactus) {
    mousse::cactus::Playback playback;
    for (const int age : {0, 14, 42, 90}) {
        playback.advance(age * day);
        auto view = playback.view(20);
        view.condition = Condition::well;
        write_frame(cactus.draw(view, 20));
    }
}

void export_cactus_weather(mousse::cactus::Cactus& cactus, mousse::cactus::Action weather) {
    using mousse::cactus::Action;
    mousse::cactus::Playback playback;
    playback.act(Action::grow, 0);
    playback.act(weather, 0);
    for (unsigned frame = 0; frame < 60; ++frame) {
        if (frame == 30) playback.act(Action::night, frame);
        write_frame(playback.draw(cactus, frame));
    }
}

void export_cactus_summer(mousse::cactus::Cactus& cactus) {
    using mousse::cactus::Action;
    mousse::cactus::Playback playback;
    playback.act(Action::grow, 0);
    playback.act(Action::summer, 0);
    for (unsigned frame = 0; frame < 88; ++frame) write_frame(playback.draw(cactus, frame));
}

template <typename OnEvent, typename Draw>
void play_window(const char* title, OnEvent on_event, Draw draw) {
    require(SDL_Init(SDL_INIT_VIDEO) == 0, SDL_GetError());
    struct SDLSession { ~SDLSession() { SDL_Quit(); } } session;
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow(title,
                         SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 480, 480,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI),
        SDL_DestroyWindow);
    require(window != nullptr, SDL_GetError());
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(), -1, 0), SDL_DestroyRenderer);
    require(renderer != nullptr, SDL_GetError());
    SDL_RenderSetLogicalSize(renderer.get(), size, size);
    SDL_RenderSetIntegerScale(renderer.get(), SDL_TRUE);
    SDL_SetWindowMinimumSize(window.get(), 240, 240);
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture(
        SDL_CreateTexture(renderer.get(), SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, size, size),
        SDL_DestroyTexture);
    require(texture != nullptr, SDL_GetError());

    const uint32_t opened = SDL_GetTicks();
    uint32_t last_frame = 0 - frame_ms;
    for (;;) {
        const uint32_t now = SDL_GetTicks() - opened;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
                return;
            }
            on_event(event, now);
        }
        if (now - last_frame >= frame_ms) {
            const auto& frame = draw(now);
            require(SDL_UpdateTexture(texture.get(), nullptr, frame.data(), size * sizeof(uint16_t)) == 0,
                    SDL_GetError());
            SDL_RenderClear(renderer.get());
            SDL_RenderCopy(renderer.get(), texture.get(), nullptr, nullptr);
            SDL_RenderPresent(renderer.get());
            last_frame = now - now % frame_ms;
        }
        SDL_Delay(5);
    }
}

void play(Panda& panda, bool demo) {
    Playback playback(0);
    play_window(demo ? "Panda Jet · Démo 10 i/s" : "Panda Jet · S Somnolent · R Ronchon",
        [&](const SDL_Event& event, uint32_t now) {
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                playback.play(Clip::eat, now);
            }
            if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                playback.key(event.key.keysym.sym, now);
            }
        },
        [&](uint32_t now) -> const Frame& {
            if (demo) {
                const auto pose = demo_pose(now / frame_ms);
                return panda.draw(pose.clip, pose.index, pose.tilt);
            }
            const auto* keys = SDL_GetKeyboardState(nullptr);
            const Point tilt{80 * (keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT]),
                             80 * (keys[SDL_SCANCODE_DOWN] - keys[SDL_SCANCODE_UP])};
            const auto pose = playback.frame(now);
            return panda.draw(pose.clip, pose.index, tilt);
        });
}

class VerticalStroke {
public:
    void begin(Point point) {
        end();
        if (point.x >= 14 && point.x <= 65 && point.y >= 10 && point.y <= 64) anchor_ = point.y;
    }

    void end() {
        anchor_.reset();
        direction_ = 0;
    }

    bool move(Point point) {
        if (!anchor_ || point.x < 14 || point.x > 65) return false;
        const int distance = point.y - *anchor_;
        if (distance == 0) return false;
        const int direction = distance > 0 ? 1 : -1;
        if (direction == direction_) {
            anchor_ = point.y;
            return false;
        }
        if (std::abs(distance) < 5) return false;
        direction_ = direction;
        anchor_ = point.y;
        return true;
    }

private:
    std::optional<int> anchor_;
    int direction_ = 0;
};

std::optional<CactusProgress> parse_cactus(std::istream& in) {
    CactusProgress saved{};
    std::string version;
    unsigned need = 0;
    unsigned asleep = 0;
    if (!(in >> version) || (version != "cactus-v1" && version != "cactus-v2" && version != "cactus-v3")) return {};
    if (!(in >> saved.born_at >> saved.observed_at
          >> saved.needs_at[0] >> saved.needs_at[1] >> saved.needs_at[2]
          >> saved.quiet_until >> need >> asleep) ||
        need >= static_cast<unsigned>(Condition::count) || asleep > 1) return {};
    if (version != "cactus-v1") {
        for (auto& refill : saved.refill_at) {
            if (!(in >> refill)) return {};
        }
        unsigned hat = 0;
        if (!(in >> hat) || hat > 1) return {};
        saved.wearing_hat = hat != 0;
    }
    saved.last_system_at = saved.observed_at;
    if (version == "cactus-v3" && !(in >> saved.last_system_at)) return {};
    if (!(in >> std::ws).eof()) return {};
    saved.request = static_cast<Condition>(need);
    saved.asleep = asleep != 0;
    if (!Mechanics::valid(saved)) return {};
    return saved;
}

std::optional<CactusProgress> load_cactus(const std::filesystem::path& path) {
    const auto read_error = [&](int error) {
        return std::system_error(error, std::generic_category(),
                                 "Impossible de lire la sauvegarde du cactus " + path.string());
    };
    struct SaveFile {
        int fd;
        ~SaveFile() { if (fd >= 0) close(fd); }
    } file{open(path.c_str(), O_RDONLY | O_NONBLOCK)};
    if (file.fd < 0) {
        const int error = errno;
        struct stat info;
        if (error == ENOENT && lstat(path.c_str(), &info) == -1 && errno == ENOENT) return {};
        throw read_error(error);
    }
    struct stat info;
    if (fstat(file.fd, &info) == -1) throw read_error(errno);
    if (!S_ISREG(info.st_mode)) throw read_error(EINVAL);

    std::string contents;
    char buffer[4096];
    for (;;) {
        const auto count = read(file.fd, buffer, sizeof(buffer));
        if (count == 0) break;
        if (count > 0) {
            contents.append(buffer, static_cast<size_t>(count));
        } else if (errno != EINTR) {
            throw read_error(errno);
        }
    }
    std::istringstream in(contents);
    if (auto saved = parse_cactus(in)) return saved;

    for (size_t copy = 1;; ++copy) {
        auto backup = path;
        backup += ".bak." + std::to_string(copy);
        if (renamex_np(path.c_str(), backup.c_str(), RENAME_EXCL) == 0) {
            std::fprintf(stderr, "Sauvegarde du cactus inutilisable. Copie conservée dans %s\n", backup.c_str());
            return {};
        }
        const int error = errno;
        if (error != EEXIST) {
            throw std::system_error(error, std::generic_category(),
                                    "Impossible de mettre de côté la sauvegarde du cactus " + path.string());
        }
    }
}

void save_cactus(const std::filesystem::path& path, const CactusProgress& saved) {
    auto temporary = path;
    temporary += ".tmp";
    std::ofstream out(temporary);
    out << "cactus-v3 " << saved.born_at << ' ' << saved.observed_at << ' '
        << saved.needs_at[0] << ' ' << saved.needs_at[1] << ' ' << saved.needs_at[2] << ' '
        << saved.quiet_until << ' ' << static_cast<unsigned>(saved.request) << ' ' << saved.asleep;
    for (const auto refill : saved.refill_at) out << ' ' << refill;
    out << ' ' << saved.wearing_hat << ' ' << saved.last_system_at << '\n';
    out.close();
    require(out.good(), "Impossible d’enregistrer la progression du cactus");
    std::filesystem::rename(temporary, path);
}

void check_cactus_time() {
    using namespace mousse::cactus;
    constexpr Seconds today = 1'800'000'000;
    constexpr Seconds future = today + 10 * 365 * day;
    Mechanics unsynced;
    unsynced.advance(today);
    require(unsynced.snapshot().observed_at == 0 && unsynced.snapshot().last_system_at == today &&
            unsynced.growth() == Growth::sprout && unsynced.revision() != 0,
            "The first clock sync changed the cactus age or did not persist the new clock");
    unsynced.advance(std::numeric_limits<Seconds>::min());
    require(unsynced.snapshot().last_system_at == today, "A negative time replaced the system clock");
    unsynced.advance(today + 18 * hour);
    require(unsynced.condition() == Condition::thirsty, "Needs did not start after clock sync");

    Mechanics corrected(today);
    require(corrected.consume(Consumable::soda), "Could not start the refill timer");
    const auto before_jump = corrected.revision();
    corrected.advance(future);
    require(corrected.snapshot().observed_at == today && corrected.snapshot().last_system_at == future &&
            corrected.revision() != before_jump, "A ten-year jump advanced game time or was not saved");
    const auto before_correction = corrected.revision();
    corrected.advance(today);
    require(corrected.snapshot().observed_at == today && corrected.snapshot().last_system_at == today &&
            corrected.revision() != before_correction, "Correcting a ten-year jump did not rebase the clock");
    corrected.advance(today + 18 * hour);
    require(corrected.condition() == Condition::thirsty && !corrected.available(Consumable::soda),
            "Needs or refills ran at the wrong time after clock correction");
    corrected.advance(today + 17 * hour);
    require(corrected.snapshot().observed_at == today + 18 * hour, "A backward clock change moved game time");
    corrected.advance(today + 23 * hour);
    require(corrected.available(Consumable::soda), "Refills stalled after the clock moved backward");
    corrected.advance(today + 14 * day - hour);
    require(corrected.growth() == Growth::branch, "Growth stalled after the clock moved backward");

    Mechanics threshold(today);
    threshold.advance(today + 365 * day);
    require(threshold.snapshot().observed_at == today + 365 * day, "A 365-day gap was rejected");
    threshold.advance(today + 730 * day + 1);
    require(threshold.snapshot().observed_at == today + 365 * day &&
            threshold.snapshot().last_system_at == today + 730 * day + 1,
            "A gap greater than 365 days advanced game time");
    constexpr auto latest = std::numeric_limits<Seconds>::max();
    Mechanics extreme(latest - 1);
    extreme.advance(latest);
    require(extreme.snapshot().last_system_at == latest, "The maximum system time was not preserved");
    extreme.advance(0);
    extreme.advance(365 * day);
    require(extreme.consume(Consumable::cake) &&
            Mechanics::valid(extreme.snapshot()), "The maximum system time overflowed game deadlines");

    Mechanics first(100);
    first.advance(100 + 18 * hour - 1);
    require(first.condition() == Condition::well, "The cactus asked for care too soon");
    first.advance(100 + 18 * hour);
    require(first.condition() == Condition::thirsty, "Thirst did not arrive at 18 hours");

    char folder[] = "/tmp/mousse-check.XXXXXX";
    require(mkdtemp(folder) != nullptr, "Cannot create a temporary cactus save directory");
    struct ScratchSave {
        std::filesystem::path directory;
        ~ScratchSave() { std::error_code error; std::filesystem::remove_all(directory, error); }
    } scratch{folder};
    const auto path = scratch.directory / "cactus.progress";
    {
        const auto initial = first.snapshot();
        std::ofstream legacy(path);
        legacy << "cactus-v1 " << initial.born_at << ' ' << initial.observed_at << ' '
               << initial.needs_at[0] << ' ' << initial.needs_at[1] << ' ' << initial.needs_at[2] << ' '
               << initial.quiet_until << ' ' << static_cast<unsigned>(initial.request) << " 0\n";
    }
    const auto saved = load_cactus(path);
    require(saved && saved->born_at == 100 && saved->last_system_at == saved->observed_at &&
            saved->request == Condition::thirsty,
            "The cactus lost its age or pending request on disk");
    const Seconds reopening = 100 + 7 * day;
    mousse::cactus::Playback resumed(reopening, saved);
    resumed.advance(reopening);
    require(resumed.view(0).condition == Condition::thirsty && resumed.view(0).growth == Growth::sprout,
            "Returning after a week added demands or skipped a stage");
    resumed.toggle_bag(1);
    resumed.bag_gesture({40, 32}, {40, 32}, 2);
    require(resumed.view(2).condition == Condition::thirsty, "A berry satisfied a thirst request");
    resumed.toggle_bag(3);
    resumed.bag_gesture({40, 58}, {40, 43}, 4);
    resumed.bag_gesture({40, 32}, {40, 32}, 6);
    require(resumed.view(6).condition == Condition::well && resumed.view(6).reaction &&
            resumed.view(6).reaction->action == Action::water, "The water in the bag did not satisfy thirst");
    resumed.advance(reopening + 6 * hour - 1);
    require(resumed.view(7).condition == Condition::well, "Another request interrupted the quiet period");
    resumed.advance(reopening + 6 * hour);
    require(resumed.view(8).condition == Condition::tired, "The next overdue need did not become visible");
    resumed.act(Action::sleep, 9);
    save_cactus(path, resumed.snapshot());
    mousse::cactus::Playback rested(100 + 13 * day, load_cactus(path));
    require(rested.view(0).rest == Rest::asleep && rested.view(0).condition == Condition::well,
            "The cactus did not stay asleep and quiet after restarting");
    rested.act(Action::stroke, 1);
    rested.act(Action::stroke, 4);
    require(rested.view(12).rest == Rest::awake && rested.snapshot().needs_at[2] == 100 + 13 * day + 30 * hour,
            "Waking did not start a fresh fatigue timer");

    for (const auto& [age, stage] : {std::pair{14 * day, Growth::branch},
                                     std::pair{42 * day, Growth::blossom},
                                     std::pair{90 * day, Growth::bouquet}}) {
        rested.advance(100 + age - 1);
        require(rested.view(12).growth != stage, "A growth stage unlocked early");
        rested.advance(100 + age);
        require(rested.view(12).growth == stage, "A growth stage did not unlock on schedule");
    }
    rested.act(Action::grow, 13);
    require(rested.view(13).growth == Growth::sprout, "G did not preview the next stage");
    rested.clear_preview();
    require(rested.view(13).growth == Growth::bouquet, "Preview changed the real growth stage");
    rested.act(Action::hat, 14);
    rested.act(Action::bubbles, 15);
    save_cactus(path, rested.snapshot());
    require(mousse::cactus::Playback(100 + day, load_cactus(path)).view(0).growth == Growth::bouquet,
            "Moving the system date backward rolled back growth");
    const auto inventory = load_cactus(path);
    require(inventory && inventory->wearing_hat && !Mechanics(100 + 90 * day, inventory).available(Consumable::bubbles) &&
            Mechanics(100 + 91 * day, inventory).available(Consumable::bubbles),
            "The outfit or the consumable refill did not survive a restart");

    {
        std::ofstream legacy(path);
        legacy << "cactus-v2 " << future - 13 * day << ' ' << future << ' '
               << future + day << ' ' << future + 18 * hour << ' ' << future + 30 * hour
               << " 0 0 0 " << future + day << " 0 0 0\n";
    }
    const auto old_future = load_cactus(path);
    require(old_future && old_future->last_system_at == future, "v2 did not migrate the saved clock");
    Mechanics migrated(today, old_future);
    require(migrated.snapshot().observed_at == future && migrated.snapshot().last_system_at == today &&
            migrated.growth() == Growth::sprout && migrated.revision() != 0,
            "A future v2 save did not rebase when reopened");
    save_cactus(path, migrated.snapshot());
    const auto read_file = [](const std::filesystem::path& file) {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    const auto reloaded = load_cactus(path);
    require(read_file(path).compare(0, 10, "cactus-v3 ") == 0 && reloaded &&
            reloaded->observed_at == future && reloaded->last_system_at == today,
            "v3 did not preserve the game and system clocks separately");
    auto invalid_clock = *reloaded;
    invalid_clock.last_system_at = -1;
    require(!Mechanics::valid(invalid_clock), "A negative persisted system clock was accepted");
    Mechanics after_restart(today + day, reloaded);
    require(after_restart.growth() == Growth::branch && after_restart.condition() == Condition::thirsty &&
            after_restart.available(Consumable::cake), "Timers remained stuck after migrating a future save");

    const auto damaged = scratch.directory / "damaged.progress";
    require(!load_cactus(damaged), "A missing save should start a new cactus");
    const auto write_fixture = [](const std::filesystem::path& file, const std::string& bytes) {
        std::ofstream out(file, std::ios::binary);
        out << bytes;
        out.close();
        require(out.good(), "Cannot write a cactus save fixture");
    };
    const char corrupt_bytes[] = "cactus-v3 42\0broken\xff\n";
    const std::string corrupt(corrupt_bytes, sizeof(corrupt_bytes) - 1);
    const std::string unknown = "cactus-v99 42 42 86442 64842 108042 0 0 0 0 0 0 0 42\n";
    const auto first_backup = scratch.directory / "damaged.progress.bak.1";
    const auto second_backup = scratch.directory / "damaged.progress.bak.2";
    write_fixture(damaged, corrupt);
    require(!load_cactus(damaged) && !std::filesystem::exists(damaged) && read_file(first_backup) == corrupt,
            "The corrupt save was not preserved byte for byte");
    write_fixture(damaged, unknown);
    require(!load_cactus(damaged) && !std::filesystem::exists(damaged) &&
            read_file(first_backup) == corrupt && read_file(second_backup) == unknown,
            "Setting aside an unknown version overwrote the first backup or lost bytes");

    std::filesystem::create_directory(damaged);
    bool read_failed = false;
    try {
        load_cactus(damaged);
    } catch (const std::system_error&) {
        read_failed = true;
    }
    require(read_failed && std::filesystem::is_directory(damaged), "A read error did not leave the original in place");

    const auto name_limit = pathconf(scratch.directory.c_str(), _PC_NAME_MAX);
    require(name_limit > 0, "Cannot find the filename length limit for the backup test");
    const auto long_path = scratch.directory / std::string(static_cast<size_t>(name_limit), 'x');
    write_fixture(long_path, corrupt);
    bool backup_failed = false;
    try {
        load_cactus(long_path);
    } catch (const std::system_error& error) {
        backup_failed = error.code() == std::errc::filename_too_long;
    }
    require(backup_failed && read_file(long_path) == corrupt, "A failed backup did not leave the original intact");
    std::puts("Temps réel, sauvegarde et croissance du cactus vérifiés.");
}

void check_cactus() {
    using namespace mousse::cactus;
    for (unsigned month = 0; month <= 13; ++month) {
        const auto season = season_of_month(month);
        unsigned snow_periods = 0;
        for (unsigned period = 0; period < 16; ++period) {
            if (seasonal_weather(period, season) == Weather::snow) ++snow_periods;
        }
        const bool winter = month == 12 || month == 1 || month == 2;
        require(snow_periods == (winter ? 1u : 0u), "Automatic snow escaped the winter months");
    }
    mousse::cactus::Playback weather;
    constexpr unsigned snow_frame = 6 * 180;
    weather.set_season(Season::winter);
    require(weather.view(snow_frame).weather == Weather::snow, "Playback ignored the synced winter season");
    weather.set_season(Season::spring);
    require(weather.view(snow_frame).weather == Weather::rain, "Playback did not react to a season change");
    weather.act(Action::snow, snow_frame);
    require(weather.view(snow_frame).weather == Weather::snow, "The snow preview did not start");
    weather.act(Action::rain, snow_frame);
    require(weather.view(snow_frame).weather == Weather::rain, "Rain did not replace the snow preview");
    weather.act(Action::rain, snow_frame);
    require(weather.view(snow_frame).weather == Weather::clear, "The rain preview did not switch off");
    weather.clear_preview();
    require(weather.view(snow_frame).weather == Weather::rain, "Reset did not resume seasonal weather");
    weather.act(Action::summer, 0);
    require(weather.view(0).summer && weather.view(0).weather == Weather::clear &&
            weather.view(25).weather == Weather::partly_cloudy && !weather.view(44).breeze &&
            weather.view(45).breeze && !weather.view(73).breeze,
            "The summer preview did not cycle through sun, clouds and a short breeze");
    weather.clear_preview();
    require(!weather.view(45).summer && !weather.view(45).breeze, "Summer preview survived reset");

    mousse::cactus::Playback playback;
    VerticalStroke swipe;
    swipe.begin({40, 35});
    require(!swipe.move({48, 36}) && swipe.move({48, 43}) && !swipe.move({48, 53}) &&
            swipe.move({48, 45}), "Cactus should count one stroke for each vertical pass");
    for (const auto time : {0, 3, 6, 9}) playback.act(Action::stroke, time);
    require(playback.view(9).heart_burst && !playback.view(21).heart_burst,
            "Cactus hearts did not burst and clear");
    playback.act(Action::sleep, 22);
    playback.act(Action::shake, 23);
    playback.act(Action::blow, 24);
    require(playback.view(30).rest == Rest::asleep && !playback.view(30).reaction,
            "The cactus reacts to shaking or blowing while asleep");
    playback.act(Action::stroke, 30);
    require(playback.view(33).rest == Rest::asleep, "One stroke woke the cactus");
    playback.act(Action::stroke, 33);
    require(playback.view(40).rest == Rest::waking && playback.view(41).rest == Rest::awake,
            "The cactus did not wake gently after two strokes");
    playback.toggle_bag(42);
    require(playback.view(42).bag_item == Action::berry, "Menu should open on the staple food");
    playback.bag_gesture({40, 58}, {40, 43}, 43);
    require(playback.view(43).bag_item == Action::water && !playback.view(43).reaction,
            "Swiping up should browse without offering the item");
    playback.bag_gesture({40, 43}, {40, 59}, 44);
    require(playback.view(44).bag_item == Action::berry, "Swiping down should browse in reverse");
    playback.toggle_bag(45);
    require(!playback.view(45).bag_item && !playback.view(45).reaction,
            "Menu should close without offering the item");
    playback.toggle_bag(46);
    playback.bag_gesture({7, 32}, {7, 32}, 46);
    require(playback.view(46).bag_item == Action::berry, "A tap outside the bag should do nothing");
    playback.bag_gesture({40, 32}, {40, 33}, 47);
    require(!playback.view(47).bag_item && playback.view(47).reaction &&
            playback.view(47).reaction->action == Action::berry,
            "A tap on the item should offer it and close the bag");
    Cactus cactus;
    mousse::cactus::Playback bag;
    bag.toggle_bag(0);
    const Point up{40, 52};
    const Point down{40, 20};
    const Point tap{40, 32};
    bag.bag_gesture(down, up, 1);
    require(bag.view(1).bag_item == Action::bubbles && bag.view(1).bag_stock == true,
            "A new sprout should have bubbles and the hat should still be locked");
    bag.bag_gesture(tap, tap, 2);
    require(!bag.bag_open() && bag.view(2).reaction && bag.view(2).reaction->action == Action::bubbles,
            "Giving bubbles did not play the scene");
    bag.toggle_bag(3);
    bag.bag_gesture(tap, tap, 4);
    require(bag.bag_open() && bag.view(4).bag_stock == false, "An empty bottle was offered twice");
    bag.advance(day);
    require(bag.view(5).bag_stock == true, "The bubble bottle did not refill");
    bag.act(Action::grow, 5);
    bag.bag_gesture(up, down, 6);
    require(bag.view(6).bag_item == Action::hat, "The party hat did not appear at the first branch");
    bag.bag_gesture(tap, tap, 7);
    require(bag.view(7).wearing_hat && !bag.snapshot().wearing_hat, "Preview must keep the actual outfit intact");
    bag.act(Action::blanket, 8);
    require(bag.view(8).rest == Rest::asleep, "A blanket did not tuck the cactus in");
    mousse::cactus::Playback gestures;
    for (const unsigned time : {0, 11, 22}) {
        gestures.act(Action::stroke, time);
        gestures.act(Action::shake, time);
        const auto view = gestures.view(time);
        require(!view.heart_burst && !view.star_burst, "Spaced gestures caused an explosion");
    }
    gestures.act(Action::stroke, 40);
    gestures.act(Action::shake, 40);
    gestures.act(Action::shake, 43);
    const auto rising = gestures.view(43);
    require(!rising.star_burst, "A caress also charged the stars");
    require(std::any_of(rising.stars.begin(), rising.stars.end(), [](const auto& age) { return age.has_value(); }),
            "Shaking did not spawn rising stars");
    gestures.act(Action::shake, 46);
    require(gestures.view(46).star_burst && !gestures.view(46).heart_burst && !gestures.view(58).star_burst,
            "Rapid shaking did not trigger a temporary burst of stars");
    const Frame idle = gestures.draw(cactus, 62);
    gestures.act(Action::blow, 60);
    require(gestures.view(62).reaction && gestures.view(62).reaction->action == Action::blow &&
            idle != gestures.draw(cactus, 62) && !gestures.view(78).reaction,
            "Blowing did not trigger a temporary wind reaction");
    for (const auto stage : {Growth::sprout, Growth::branch, Growth::blossom, Growth::bouquet}) {
        for (unsigned index = 7; index < 19; ++index) {
            View jumping;
            jumping.growth = stage;
            jumping.reaction = Reaction{Action::cake, index};
            const auto& frame = cactus.draw(jumping, index);
            require(std::all_of(frame.begin(), frame.begin() + 2 * size,
                                [&](uint16_t pixel) { return pixel == frame[0]; }),
                    "Growth framing cut off the cactus during a jump");
        }
    }
    playback.toggle_bag(48);
    const Frame bag_start = playback.draw(cactus, 48);
    const Frame bag_rotated = playback.draw(cactus, 68);
    require(bag_start[0] == bag_rotated[0] &&
            std::equal(bag_start.begin() + 57 * size, bag_start.end(), bag_rotated.begin() + 57 * size) &&
            bag_start != bag_rotated, "The item should rotate while the menu background and label stay fixed");
    mousse::cactus::Playback needs;
    needs.act(Action::next_condition, 0);
    require(needs.view(0).condition == Condition::hungry, "T should start on hunger");
    needs.act(Action::soda, 1);
    require(needs.view(1).condition == Condition::hungry, "Soda should not relieve hunger");
    needs.act(Action::berry, 2);
    require(needs.view(2).condition == Condition::well, "The staple food should relieve hunger");
    needs.act(Action::next_condition, 3);
    needs.act(Action::next_condition, 4);
    const Frame thirsty = needs.draw(cactus, 4);
    needs.act(Action::water, 5);
    require(needs.view(5).condition == Condition::well && thirsty != needs.draw(cactus, 5),
            "Water should relieve thirst and show its sprite");
    needs.act(Action::bruise, 6);
    needs.act(Action::heal, 7);
    require(needs.view(7).condition == Condition::well && needs.view(7).reaction &&
            needs.view(7).reaction->action == Action::heal, "The bandage should heal and play a reaction");
    std::puts("Cactus, sac, réactions, besoins et réveil vérifiés.");
}

void play_cactus(mousse::cactus::Cactus& cactus) {
    using mousse::cactus::Action;
    const std::unique_ptr<char, decltype(&SDL_free)> directory(SDL_GetPrefPath("Mousse", "Mousse"), SDL_free);
    require(directory != nullptr, SDL_GetError());
    const std::filesystem::path folder(directory.get());
    struct SaveLock {
        int fd;
        ~SaveLock() { if (fd >= 0) close(fd); }
    } lock{open((folder / "cactus.lock").c_str(), O_CREAT | O_RDWR, 0600)};
    require(lock.fd >= 0, "Impossible d’ouvrir la sauvegarde du cactus");
    require(flock(lock.fd, LOCK_EX | LOCK_NB) == 0, "Le cactus est déjà ouvert dans un simulateur");
    const auto path = folder / "cactus.progress";
    mousse::cactus::Playback playback(std::time(nullptr), load_cactus(path));
    const auto sync_clock = [&] {
        const auto now = std::time(nullptr);
        std::tm local{};
        playback.advance(now);
        playback.set_season(now >= 0 && localtime_r(&now, &local)
                                ? mousse::cactus::season_of_month(local.tm_mon + 1)
                                : std::nullopt);
    };
    sync_clock();
    auto saved_revision = playback.revision();
    save_cactus(path, playback.snapshot());
    VerticalStroke swipe;
    std::optional<Point> bag_start;
    Point bag_farthest{};
    const auto track_bag_drag = [&](Point point) {
        if (!bag_start) return;
        const auto distance = [&](Point position) {
            return std::max(std::abs(position.x - bag_start->x), std::abs(position.y - bag_start->y));
        };
        if (distance(point) >= distance(bag_farthest)) bag_farthest = point;
    };
    play_window("Cactus · M sac · S secousse · F souffle · P pluie · H neige · U été",
        [&](const SDL_Event& event, uint32_t now) {
            sync_clock();
            const auto frame = now / frame_ms;
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                const Point point{event.button.x, event.button.y};
                if (playback.bag_open()) {
                    bag_start = bag_farthest = point;
                } else {
                    swipe.begin(point);
                }
            }
            if (event.type == SDL_MOUSEMOTION && (event.motion.state & SDL_BUTTON_LMASK)) {
                const Point point{event.motion.x, event.motion.y};
                if (bag_start) track_bag_drag(point);
                else if (swipe.move(point)) playback.act(Action::stroke, frame);
            }
            if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                if (bag_start) {
                    track_bag_drag({event.button.x, event.button.y});
                    playback.bag_gesture(*bag_start, bag_farthest, frame);
                    bag_start.reset();
                }
                swipe.end();
            }
            if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                switch (event.key.keysym.sym) {
                    case SDLK_m: playback.toggle_bag(frame); bag_start.reset(); swipe.end(); break;
                    case SDLK_s: playback.act(Action::shake, frame); break;
                    case SDLK_f: playback.act(Action::blow, frame); break;
                    case SDLK_SPACE: playback.act(Action::sleep, frame); break;
                    case SDLK_n: playback.act(Action::night, frame); break;
                    case SDLK_p: playback.act(Action::rain, frame); break;
                    case SDLK_h: playback.act(Action::snow, frame); break;
                    case SDLK_u: playback.act(Action::summer, frame); break;
                    case SDLK_g: playback.act(Action::grow, frame); break;
                    case SDLK_b: playback.act(Action::bruise, frame); break;
                    case SDLK_t: playback.act(Action::next_condition, frame); break;
                    case SDLK_r: playback.clear_preview(); break;
                    default: break;
                }
            }
        },
        [&](uint32_t now) -> const Frame& {
            sync_clock();
            if (playback.revision() != saved_revision) {
                save_cactus(path, playback.snapshot());
                saved_revision = playback.revision();
            }
            return playback.draw(cactus, now / frame_ms);
        });
    save_cactus(path, playback.snapshot());
}

} // namespace

int main(int argc, char** argv) {
    try {
        const auto command = argc == 2 ? std::string_view(argv[1]) : std::string_view();
        if (command == "--cactus" || command == "--cactus-frames" || command == "--cactus-bag-frames" ||
            command == "--cactus-reactions-frames" || command == "--cactus-growth-frames" ||
            command == "--cactus-rain-frames" || command == "--cactus-snow-frames" ||
            command == "--cactus-summer-frames") {
            using mousse::cactus::Action;
            mousse::cactus::Cactus cactus;
            if (command == "--cactus-frames") export_cactus(cactus);
            else if (command == "--cactus-bag-frames") export_cactus_bag(cactus);
            else if (command == "--cactus-reactions-frames") export_cactus_reactions(cactus);
            else if (command == "--cactus-growth-frames") export_cactus_growth(cactus);
            else if (command == "--cactus-rain-frames") export_cactus_weather(cactus, Action::rain);
            else if (command == "--cactus-snow-frames") export_cactus_weather(cactus, Action::snow);
            else if (command == "--cactus-summer-frames") export_cactus_summer(cactus);
            else play_cactus(cactus);
            return 0;
        }
        Panda panda;
        if (command == "--check") {
            check(panda);
            check_cactus();
            check_cactus_time();
        } else if (command == "--demo-frames") {
            export_demo(panda);
        } else {
            play(panda, command == "--demo");
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
