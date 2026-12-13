#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace mousse::cactus {

using Seconds = int64_t;
constexpr Seconds hour = 3600;
constexpr Seconds day = 24 * hour;
constexpr Seconds max_game_clock = INT64_MAX - 2 * day;

// Rebase on every valid system reading, even when its delta is rejected.
bool advance_clock(Seconds now, Seconds& system, Seconds& game);

enum class Growth { sprout, branch, blossom, bouquet, fruit };
constexpr size_t growth_stages = static_cast<size_t>(Growth::fruit) + 1;
enum class Condition { well, hungry, thirsty, tired, sick, count };
enum class Season { winter, spring, summer, autumn };
enum class Weather { clear, partly_cloudy, rain, snow };
enum class Consumable { cake, soda, bubbles };

std::optional<Season> season_of_month(unsigned month);
Weather seasonal_weather(unsigned period, std::optional<Season> season);

struct CactusProgress {
    Seconds born_at = 0;
    Seconds observed_at = 0;
    Seconds last_system_at = 0;
    std::array<Seconds, 3> needs_at{};
    Seconds quiet_until = 0;
    Condition request = Condition::well;
    bool asleep = false;
    std::array<Seconds, static_cast<size_t>(Consumable::bubbles) + 1> refill_at{};
    bool wearing_hat = false;
};

class Mechanics {
public:
    explicit Mechanics(Seconds now = 0, std::optional<CactusProgress> saved = {});

    static bool valid(const CactusProgress& saved);
    void advance(Seconds now);
    void satisfy(Condition need);
    void set_asleep(bool asleep);
    bool available(Consumable item) const;
    bool consume(Consumable item);
    void toggle_hat();

    Growth growth() const;
    Condition condition() const { return progress_.request; }
    bool asleep() const { return progress_.asleep; }
    bool wearing_hat() const { return progress_.wearing_hat; }
    unsigned revision() const { return revision_; }
    CactusProgress snapshot() const;

private:
    CactusProgress progress_;
    unsigned revision_ = 0;
};

} // namespace mousse::cactus
