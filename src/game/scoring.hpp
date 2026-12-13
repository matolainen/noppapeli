#pragma once

#include <vector>

namespace np {

struct RollScore {
  int points = 0;
  std::vector<int> scoring;
  std::vector<int> non_scoring;
};

// Points for n dice showing the same face. n is 1..10 in a legal game.
int points_for_group(int face, int count);

// Groups the dice by face. Each group is scored once. Faces outside 1..6 throw.
RollScore score_roll(const std::vector<int>& dice);

// Indexes of dice that belong to a group worth points. Faces outside 1..6 throw.
std::vector<int> scoring_die_indexes(const std::vector<int>& dice);

}  // namespace np
