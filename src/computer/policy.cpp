#include "computer/policy.hpp"

#include "game/scoring.hpp"

namespace np {

std::vector<int> computer_hold(const std::vector<int>& roll) {
  return scoring_die_indexes(roll);
}

Choice computer_choose(int dice_for_next_roll) {
  if (dice_for_next_roll >= 3) {
    return Choice::ThrowAgain;
  }
  return Choice::Keep;
}

}  // namespace np
