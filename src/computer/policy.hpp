#pragma once

#include "game/match.hpp"

#include <vector>

namespace np {

// Every die that belongs to a scoring group. The computer does not leave points behind.
std::vector<int> computer_hold(const std::vector<int>& roll);

// Throw again when the next roll uses 3 or more dice. Keep on 1 or 2.
Choice computer_choose(int dice_for_next_roll);

}  // namespace np
