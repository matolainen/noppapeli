#include "game/scoring.hpp"

#include <stdexcept>

namespace np {

int points_for_group(int face, int count) {
  if (face < 1 || face > 6) {
    throw std::invalid_argument("die face");
  }
  if (count <= 0) {
    return 0;
  }
  if (face == 1) {
    if (count == 1) {
      return 100;
    }
    if (count == 2) {
      return 200;
    }
    return (count - 2) * 1000;
  }
  if (face == 5) {
    if (count == 1) {
      return 50;
    }
    if (count == 2) {
      return 100;
    }
    return 5 * (count - 2) * 100;
  }
  if (count < 3) {
    return 0;
  }
  return face * (count - 2) * 100;
}

RollScore score_roll(const std::vector<int>& dice) {
  int counts[7] = {};
  for (const int face : dice) {
    if (face < 1 || face > 6) {
      throw std::invalid_argument("die face");
    }
    ++counts[face];
  }

  RollScore scored;
  for (int face = 1; face <= 6; ++face) {
    const int count = counts[face];
    if (count == 0) {
      continue;
    }
    const int points = points_for_group(face, count);
    auto& bucket = points > 0 ? scored.scoring : scored.non_scoring;
    bucket.insert(bucket.end(), static_cast<std::size_t>(count), face);
    scored.points += points;
  }
  return scored;
}

std::vector<int> scoring_die_indexes(const std::vector<int>& dice) {
  int counts[7] = {};
  for (const int face : dice) {
    if (face < 1 || face > 6) {
      throw std::invalid_argument("die face");
    }
    ++counts[face];
  }

  std::vector<int> indexes;
  for (int index = 0; index < static_cast<int>(dice.size()); ++index) {
    const int face = dice[static_cast<std::size_t>(index)];
    if (points_for_group(face, counts[face]) > 0) {
      indexes.push_back(index);
    }
  }
  return indexes;
}

}  // namespace np
