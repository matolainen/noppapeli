#pragma once

#include <random>
#include <stdexcept>
#include <vector>

namespace np {

inline std::vector<int> roll_dice(std::mt19937& rng, int count) {
  if (count <= 0) {
    throw std::invalid_argument("dice count");
  }
  std::uniform_int_distribution<int> face(1, 6);
  std::vector<int> dice;
  dice.reserve(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i) {
    dice.push_back(face(rng));
  }
  return dice;
}

}  // namespace np
