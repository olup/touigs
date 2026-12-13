#pragma once

#include "touig.hpp"

// Play daily visits until the next milestone, leaving the last care to the player.
touig::Save practice_visits(const touig::Save& initial, int64_t& local);
void touig_seasons();
void check_touig();
void touig_life();
void touig_scenes();
