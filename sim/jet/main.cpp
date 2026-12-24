#include "cactus.hpp"
#include "cactus_checks.hpp"
#include "touig_sound.hpp"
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
#include <limits>
#include <memory>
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
using mousse::cactus::hour;
using mousse::cactus::day;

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

template <typename OnEvent, typename Draw, typename Tick = void (*)(uint32_t)>
void play_window(const char* title, OnEvent on_event, Draw draw,
                 Tick tick = +[](uint32_t) {}, unsigned display_ms = frame_ms, const std::string* status = nullptr) {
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
    uint32_t last_frame = 0 - display_ms;
    std::string current_title = title;
    for (;;) {
        const uint32_t now = SDL_GetTicks() - opened;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)) {
                return;
            }
            on_event(event, now);
        }
        tick(now);
        if (status && !status->empty() && *status != current_title) {
            current_title = *status;
            SDL_SetWindowTitle(window.get(), current_title.c_str());
        }
        if (now - last_frame >= display_ms) {
            const auto& frame = draw(now);
            require(SDL_UpdateTexture(texture.get(), nullptr, frame.data(), size * sizeof(uint16_t)) == 0,
                    SDL_GetError());
            SDL_RenderClear(renderer.get());
            SDL_RenderCopy(renderer.get(), texture.get(), nullptr, nullptr);
            SDL_RenderPresent(renderer.get());
            last_frame = now - now % display_ms;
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

touig::Save load_cactus(const std::filesystem::path& path) {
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

    touig::Save contents;
    char buffer[4096];
    for (;;) {
        const auto count = read(file.fd, buffer, sizeof(buffer));
        if (count == 0) break;
        if (count > 0) {
            contents.insert(contents.end(), buffer, buffer + count);
        } else if (errno != EINTR) {
            throw read_error(errno);
        }
    }
    if (!contents.empty() && touig::World::readable(contents)) {
        if (contents[8] != '9') {
            // The next atomic rename replaces the directory entry, not this inode.
            for (size_t i = 1;; ++i) {
                const auto backup = path.string() + ".before-v9." + std::to_string(i);
                if (link(path.c_str(), backup.c_str()) == 0) break;
                if (errno != EEXIST) throw read_error(errno);
            }
        }
        return contents;
    }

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

void save_cactus(const std::filesystem::path& path, const touig::Save& bytes) {
    auto temporary = path;
    temporary += ".tmp";
    std::ofstream out(temporary, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    require(out.good(), "Impossible d’enregistrer la progression du cactus");
    std::ifstream verify(temporary, std::ios::binary);
    const touig::Save check(std::istreambuf_iterator<char>{verify}, {});
    require(check == bytes && touig::World::readable(check), "Sauvegarde temporaire non vérifiable");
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
    const auto read_file = [](const std::filesystem::path& file) {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    const auto original = touig::World({0, today}).save();
    save_cactus(path, original);
    require(load_cactus(path) == original, "Saving changed the bytes on disk");
    const auto damaged = scratch.directory / "damaged.progress";
    require(load_cactus(damaged).empty(), "A missing save should start a new cactus");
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
    const auto empty_backup = scratch.directory / "damaged.progress.bak.3";
    write_fixture(damaged, corrupt);
    require(load_cactus(damaged).empty() && !std::filesystem::exists(damaged) && read_file(first_backup) == corrupt,
            "The corrupt save was not preserved byte for byte");
    write_fixture(damaged, unknown);
    require(load_cactus(damaged).empty() && !std::filesystem::exists(damaged) &&
            read_file(first_backup) == corrupt && read_file(second_backup) == unknown,
            "Setting aside an unknown version overwrote the first backup or lost bytes");
    write_fixture(damaged, "");
    require(load_cactus(damaged).empty() && !std::filesystem::exists(damaged) &&
            std::filesystem::is_regular_file(empty_backup),
            "An on-disk empty save was not preserved");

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
    std::puts("Horloges et sauvegardes sur disque vérifiées.");
}

std::optional<Seconds> local_seconds() {
    const auto now = std::time(nullptr);
    std::tm local{};
    if (now < 0 || !localtime_r(&now, &local)) return {};
    return now + local.tm_gmtoff;
}

class CactusAudio {
public:
    ~CactusAudio() { close(); }

    void close() {
        if (device_ && SDL_WasInit(SDL_INIT_AUDIO)) SDL_CloseAudioDevice(device_);
        device_ = 0;
    }

    void clear() {
        if (device_) SDL_ClearQueuedAudio(device_);
    }

    void play(touig::Sound sound) {
        if (sound == touig::Sound::none) return;
        if (!tried_) {
            tried_ = true;
            if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;
            SDL_AudioSpec format{};
            format.freq = touig::sound_rate;
            format.format = AUDIO_S16SYS;
            format.channels = 1;
            format.samples = 512;
            device_ = SDL_OpenAudioDevice(nullptr, 0, &format, nullptr, 0);
            if (device_) SDL_PauseAudioDevice(device_, 0);
        }
        if (!device_) return;
        clear();
        std::array<int16_t, 512> samples{};
        const auto total = touig::sound_samples(sound);
        for (uint32_t offset = 0; offset < total;) {
            const auto count = std::min<uint32_t>(samples.size(), total - offset);
            for (uint32_t i = 0; i < count; ++i) samples[i] = touig::sound_sample(sound, offset + i);
            SDL_QueueAudio(device_, samples.data(), count * sizeof(int16_t));
            offset += count;
        }
    }

private:
    SDL_AudioDeviceID device_ = 0;
    bool tried_ = false;
};

class Preview {
public:
    void key(SDL_Keycode key, uint32_t now) {
        using namespace touig::detail;
        switch (key) {
            case SDLK_g:
                view_.growth = static_cast<Growth>((static_cast<unsigned>(view_.growth) + 1) % mousse::cactus::growth_stages);
                view_.ripeness = view_.growth == Growth::fruit ? 3 : 0;
                break;
            case SDLK_n: view_.light = static_cast<Light>((static_cast<unsigned>(view_.light) + 1) % 4); break;
            case SDLK_p: view_.weather = view_.weather == Weather::rain ? Weather::clear : Weather::rain; break;
            case SDLK_h: view_.weather = view_.weather == Weather::snow ? Weather::clear : Weather::snow; break;
            case SDLK_u: view_.weather = Weather::partly_cloudy; view_.light = Light::noon; break;
            case SDLK_l: low_battery_ = !low_battery_; return;
            case SDLK_t:
                thought_at_ = now;
                view_.moment = view_.moment == Moment::hunger ? Moment::thirst : Moment::hunger;
                break;
            case SDLK_r: cactus_.reset(); view_ = {}; return;
            default: return;
        }
        if (!cactus_) cactus_ = std::make_unique<mousse::cactus::Cactus>();
    }

    const Frame& draw(touig::World& world, uint32_t now) const {
        if (!cactus_) return world.draw(low_battery_);
        auto v = view_;
        if (has_thought(v)) {
            const auto age = now - thought_at_;
            if (age >= touig::detail::thought_duration) v.moment = touig::detail::Moment::free;
            else v.thought_opacity = touig::detail::thought_opacity(age);
        }
        return cactus_->draw(v, now / 50, low_battery_);
    }

    bool active() const { return bool(cactus_); }

private:
    std::unique_ptr<mousse::cactus::Cactus> cactus_;
    touig::detail::View view_;
    uint32_t thought_at_ = 0;
    bool low_battery_ = false;
};

std::unique_ptr<touig::World> practice_world(uint32_t now, unsigned stage) {
    using namespace touig::detail;
    const touig::Clock clock{now, local_seconds()};
    if (!stage) return std::make_unique<touig::World>(clock);
    auto sample = Session(clock, {}).state();
    sample.first_cuddle = false;
    sample.visit = sample.has_moment = 1;
    sample.growth = static_cast<Growth>(stage);
    // M immediately previews a toy from this stage, using normal bag controls.
    for (const auto& game : games) if (game.stage == sample.growth) {
        sample.last_item = game.toy;
        break;
    }
    const auto& goal = milestones[stage - 1];
    sample.visit_days = std::max(goal.days, 5u);
    sample.last_visit_day = goal.age / day;
    sample.clock.observed_at = sample.last_visit = sample.last_moment = goal.age;
    sample.clock.needs_at = {goal.age + 3 * day, goal.age + 4 * day, goal.age};
    sample.knows_balloon = sample.packed_balloon = true;
    if (sample.growth == Growth::fruit) sample.fruit_days = 3;
    sample.moment = Moment::free;
    sample.tick = 3'100; // Skip the greeting so the new gestures work immediately.
    sample.last_input = sample.tick;
    return std::make_unique<touig::World>(clock, encode(sample));
}

void play_cactus(bool practice) {
    struct SaveLock {
        int fd = -1;
        ~SaveLock() { if (fd >= 0) close(fd); }
    } lock;
    std::filesystem::path path;
    std::unique_ptr<touig::World> world;
    if (practice) {
        world = practice_world(0, 0);
    } else {
        const std::unique_ptr<char, decltype(&SDL_free)> directory(SDL_GetPrefPath("Mousse", "Mousse"), SDL_free);
        require(directory != nullptr, SDL_GetError());
        const std::filesystem::path folder(directory.get());
        lock.fd = open((folder / "cactus.lock").c_str(), O_CREAT | O_RDWR, 0600);
        require(lock.fd >= 0, "Impossible d’ouvrir la sauvegarde du cactus");
        require(flock(lock.fd, LOCK_EX | LOCK_NB) == 0, "Le cactus est déjà ouvert dans un simulateur");
        path = folder / "cactus.progress";
        world = std::make_unique<touig::World>(touig::Clock{0, local_seconds()}, load_cactus(path));
    }
    Preview preview;
    CactusAudio audio;
    touig::Senses s;
    std::optional<Point> pending_release;
    std::optional<uint32_t> shake, blow;
    std::optional<Seconds> placed;
    uint32_t placed_at = 0;
    constexpr uint32_t sample_every = 15;
    uint32_t last_update = 0 - sample_every;
    bool asleep = false;
    std::string status;
    const auto show_status = [&] {
        if (!practice) return;
        const auto record = touig::detail::decode(world->save()).value();
        constexpr const char* names[] = {"Pousse", "Branche", "Fleur", "Bouquet", "Fruit"};
        status = std::string("Essai · ") + names[static_cast<unsigned>(record.growth)] + " J+" +
            std::to_string((record.clock.observed_at - record.clock.born_at) / day) + " · " +
            std::to_string(record.visit_days) + " j de soin · V étape · D +1j · 🟢 M sac";
    };
    show_status();
    play_window(practice ? "Touigs · Essai · 1–5 âge · V étape · D jour · 🟢 M sac"
                         : "Touigs · 🔴 K son · 🔵 Espace veille · 🟢 M sac · S secousse · F souffle · C dodo",
        [&](const SDL_Event& event, uint32_t now) {
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                s.finger = Point{event.button.x, event.button.y};
                pending_release.reset();
            }
            if (event.type == SDL_MOUSEMOTION && (event.motion.state & SDL_BUTTON_LMASK)) {
                s.finger = Point{event.motion.x, event.motion.y};
            }
            if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                pending_release = Point{event.button.x, event.button.y};
            }
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) s.finger.reset();
            if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                const auto key = event.key.keysym.sym;
                const bool age_key = event.key.keysym.scancode >= SDL_SCANCODE_1 &&
                                     event.key.keysym.scancode <= SDL_SCANCODE_5;
                if (practice && (age_key || key == SDLK_j || key == SDLK_b || key == SDLK_d ||
                                 key == SDLK_w || key == SDLK_v)) {
                    preview.key(SDLK_r, now);
                    audio.clear();
                    s = {};
                    pending_release.reset();
                    shake.reset();
                    blow.reset();
                    asleep = false;
                    if (age_key) {
                        placed.reset();
                        world = practice_world(now, event.key.keysym.scancode - SDL_SCANCODE_1);
                    } else {
                        using namespace touig::detail;
                        auto saved = world->save();
                        auto next = decode(saved)->clock.last_system_at;
                        if (key == SDLK_v) {
                            saved = practice_visits(saved, next);
                        } else {
                            next += key == SDLK_w ? 7 * day : key == SDLK_d ? day : 4 * hour;
                        }
                        placed = next;
                        placed_at = now;
                        if (key == SDLK_b) {
                            auto sample = Session({now, next}, saved).state();
                            sample.clock.asleep = sample.blanket = 0;
                            sample.first_cuddle = false;
                            sample.visit = sample.has_moment = 1;
                            sample.ended = 0;
                            sample.activity = {};
                            sample.bag_item = Item::none;
                            sample.moment = Moment::rainwatch;
                            sample.weather = Weather::rain;
                            sample.has_date = 1;
                            sample.local_day = next / day;
                            sample.tick += 3100;
                            saved = encode(sample);
                        }
                        world = std::make_unique<touig::World>(touig::Clock{now, next}, saved);
                    }
                    show_status();
                    return;
                }
                preview.key(key, now);
                if (preview.active()) return;
                if (asleep && (key == SDLK_SPACE || key == SDLK_m)) {
                    const auto saved = world->save();
                    world.reset();
                    const auto local = placed ? std::optional{*placed + (now - placed_at) / 1'000} : local_seconds();
                    world = std::make_unique<touig::World>(touig::Clock{now, local}, saved);
                    asleep = false;
                    s = {};
                    return;
                }
                if (key == SDLK_s) shake = now;
                if (key == SDLK_f) blow = now;
                if (key == SDLK_m) s.bag = true;
                if (key == SDLK_k) s.mute = true;
                if (key == SDLK_SPACE) s.rest = true;
            }
        },
        [&](uint32_t now) -> const Frame& { return preview.draw(*world, now); },
        [&](uint32_t now) {
            if (now - last_update < sample_every) return;
            last_update = now;
            if (asleep) return;
            const auto* keys = SDL_GetKeyboardState(nullptr);
            s.tilt_x = 48 * (keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT]);
            s.tilt_y = 48 * (keys[SDL_SCANCODE_DOWN] - keys[SDL_SCANCODE_UP]);
            s.face_down = keys[SDL_SCANCODE_C];
            if (shake && now - *shake >= 380) shake.reset();
            if (blow && now - *blow >= 280) blow.reset();
            s.motion = shake || keys[SDL_SCANCODE_S] ? 83 : (s.tilt_x || s.tilt_y ? 24 : 0);
            s.breath = blow || keys[SDL_SCANCODE_F] ? 80 : 0;
            if (pending_release && s.finger) s.finger = *pending_release;
            const auto local = placed ? std::optional{*placed + (now - placed_at) / 1'000} : local_seconds();
            const auto result = world->update({now, local}, preview.active() ? touig::Senses{} : s);
            if (s.mute) audio.clear();
            audio.play(result.sound);
            if (result.set_clock) {
                placed = result.set_clock;
                placed_at = now;
            }
            if (result.save) {
                if (practice) show_status();
                else save_cactus(path, world->save());
            }
            if (pending_release) {
                s.finger.reset();
                pending_release.reset();
            }
            s.bag = s.mute = s.rest = false;
            asleep = result.sleep;
        }, 50, practice ? &status : nullptr);
    if (!practice) save_cactus(path, world->save());
}

} // namespace

int main(int argc, char** argv) {
    try {
        const auto command = argc == 2 ? std::string_view(argv[1]) : std::string_view();
        if (command == "--cactus" || command == "--playground") play_cactus(command == "--playground");
        else if (command == "--seasons") touig_seasons();
        else if (command == "--life") touig_life();
        else if (command == "--scenes-frames") touig_scenes();
        else if (command == "--check") {
            check_touig();
            check_cactus_time();
            Panda panda;
            check(panda);
        } else {
            Panda panda;
            if (command == "--demo-frames") export_demo(panda);
            else play(panda, command == "--demo");
        }
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
