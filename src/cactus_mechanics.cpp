#include "cactus_mechanics.hpp"

#include <algorithm>
#include <iterator>
#include <limits>

namespace mousse::cactus {
namespace {

constexpr Seconds hour = 3600;
constexpr Seconds day = 24 * hour;
constexpr Seconds quiet_period = 6 * hour;
constexpr Seconds growth_ages[] = {14 * day, 42 * day, 90 * day};
constexpr Seconds max_game_clock = std::numeric_limits<Seconds>::max() - day * 2;
constexpr Seconds max_elapsed = 365 * day;

struct NeedRule {
    Condition need;
    Seconds interval;
};

constexpr NeedRule needs[] = {{Condition::hungry, 24 * hour},
                              {Condition::thirsty, 18 * hour},
                              {Condition::tired, 30 * hour}};

} // namespace

std::optional<Season> season_of_month(unsigned month) {
    if (month < 1 || month > 12) return {};
    return static_cast<Season>((month % 12) / 3);
}

Weather seasonal_weather(unsigned period, std::optional<Season> season) {
    if (season == Season::winter && period % 16 == 6) return Weather::snow;
    const unsigned rain_interval = season == Season::summer ? 8 : season == Season::autumn ? 3 : 4;
    if (period % rain_interval == 2) return Weather::rain;
    if (season == Season::summer && period % 4 == 1) return Weather::partly_cloudy;
    return Weather::clear;
}

Mechanics::Mechanics(Seconds now, std::optional<CactusProgress> saved) {
    if (saved && valid(*saved)) {
        progress_ = *saved;
        advance(now);
        return;
    }
    progress_.last_system_at = std::max(now, Seconds{0});
    progress_.born_at = progress_.observed_at = std::min(progress_.last_system_at, max_game_clock);
    for (size_t i = 0; i < progress_.needs_at.size(); ++i) {
        progress_.needs_at[i] = progress_.observed_at + needs[i].interval;
    }
}

bool Mechanics::valid(const CactusProgress& saved) {
    if (saved.born_at < 0 || saved.observed_at < saved.born_at || saved.observed_at > max_game_clock ||
        saved.last_system_at < 0 ||
        saved.quiet_until < 0 || saved.quiet_until > saved.observed_at + quiet_period ||
        (saved.asleep && saved.request == Condition::tired)) return false;
    if (saved.request != Condition::well &&
        std::none_of(std::begin(needs), std::end(needs),
                     [&](const NeedRule& rule) { return rule.need == saved.request; })) return false;
    for (size_t i = 0; i < saved.needs_at.size(); ++i) {
        if (saved.needs_at[i] < saved.born_at || saved.needs_at[i] > saved.observed_at + needs[i].interval) {
            return false;
        }
    }
    return std::all_of(saved.refill_at.begin(), saved.refill_at.end(), [&](Seconds refill) {
        return refill >= 0 && refill <= saved.observed_at + day;
    }) && (!saved.wearing_hat || saved.observed_at - saved.born_at >= growth_ages[0]);
}

void Mechanics::advance(Seconds now) {
    auto& observed_at = progress_.observed_at;
    if (now >= 0) {
        const auto elapsed = now - progress_.last_system_at;
        progress_.last_system_at = now;
        if (elapsed < 0 || elapsed > max_elapsed) {
            ++revision_;
        } else {
            observed_at += std::min(elapsed, max_game_clock - observed_at);
        }
    }
    if (progress_.asleep || progress_.request != Condition::well || observed_at < progress_.quiet_until) return;
    const auto earliest = std::min_element(progress_.needs_at.begin(), progress_.needs_at.end());
    if (*earliest <= observed_at) {
        progress_.request = needs[earliest - progress_.needs_at.begin()].need;
        ++revision_;
    }
}

void Mechanics::satisfy(Condition need) {
    const auto rule = std::find_if(std::begin(needs), std::end(needs),
                                   [need](const NeedRule& option) { return option.need == need; });
    if (rule == std::end(needs)) return;
    auto& deadline = progress_.needs_at[rule - std::begin(needs)];
    const auto next_deadline = progress_.observed_at + rule->interval;
    if (deadline != next_deadline) {
        deadline = next_deadline;
        ++revision_;
    }
    if (progress_.request == need) {
        progress_.request = Condition::well;
        progress_.quiet_until = progress_.observed_at + quiet_period;
        ++revision_;
    }
}

void Mechanics::set_asleep(bool asleep) {
    if (progress_.asleep == asleep) return;
    progress_.asleep = asleep;
    satisfy(Condition::tired);
    ++revision_;
}

bool Mechanics::available(Consumable item) const {
    return progress_.refill_at[static_cast<size_t>(item)] <= progress_.observed_at;
}

bool Mechanics::consume(Consumable item) {
    if (!available(item)) return false;
    progress_.refill_at[static_cast<size_t>(item)] = progress_.observed_at + day;
    ++revision_;
    return true;
}

void Mechanics::toggle_hat() {
    if (growth() == Growth::sprout) return;
    progress_.wearing_hat = !progress_.wearing_hat;
    ++revision_;
}

Growth Mechanics::growth() const {
    const auto age = progress_.observed_at - progress_.born_at;
    return static_cast<Growth>(std::upper_bound(std::begin(growth_ages), std::end(growth_ages), age)
                               - std::begin(growth_ages));
}

CactusProgress Mechanics::snapshot() const {
    return progress_;
}

} // namespace mousse::cactus
