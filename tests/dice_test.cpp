#include "game/dice.hpp"

#include <gtest/gtest.h>

TEST(Dice, RollUsesTheRequestedCountAndLegalFaces) {
  std::mt19937 rng{12345};
  const std::vector<int> dice = np::roll_dice(rng, 10);
  ASSERT_EQ(dice.size(), 10u);
  for (const int face : dice) {
    EXPECT_GE(face, 1);
    EXPECT_LE(face, 6);
  }
  EXPECT_THROW(np::roll_dice(rng, 0), std::invalid_argument);
}
