#include "game/scoring.hpp"

#include <gtest/gtest.h>

#include <array>

namespace {

const std::array<std::array<int, 10>, 6> kTable{{
    {100, 200, 1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000},
    {0, 0, 200, 400, 600, 800, 1000, 1200, 1400, 1600},
    {0, 0, 300, 600, 900, 1200, 1500, 1800, 2100, 2400},
    {0, 0, 400, 800, 1200, 1600, 2000, 2400, 2800, 3200},
    {50, 100, 500, 1000, 1500, 2000, 2500, 3000, 3500, 4000},
    {0, 0, 600, 1200, 1800, 2400, 3000, 3600, 4200, 4800},
}};

}  // namespace

TEST(Scoring, FullTableMatchesTheRules) {
  for (int face = 1; face <= 6; ++face) {
    for (int count = 1; count <= 10; ++count) {
      EXPECT_EQ(np::points_for_group(face, count), kTable[face - 1][count - 1])
          << "face " << face << " count " << count;

      const std::vector<int> dice(static_cast<std::size_t>(count), face);
      const np::RollScore scored = np::score_roll(dice);
      EXPECT_EQ(scored.points, kTable[face - 1][count - 1]);
      if (scored.points > 0) {
        EXPECT_EQ(scored.scoring, dice);
        EXPECT_TRUE(scored.non_scoring.empty());
      } else {
        EXPECT_TRUE(scored.scoring.empty());
        EXPECT_EQ(scored.non_scoring, dice);
      }
    }
  }
}

TEST(Scoring, SeveralGroupsOnOneRoll) {
  const np::RollScore scored = np::score_roll({1, 1, 1, 5, 2});
  EXPECT_EQ(scored.points, 1050);
  EXPECT_EQ(scored.scoring, (std::vector<int>{1, 1, 1, 5}));
  EXPECT_EQ(scored.non_scoring, (std::vector<int>{2}));
}

TEST(Scoring, IndexesPointAtDiceInScoringGroups) {
  EXPECT_EQ(np::scoring_die_indexes({1, 1, 5, 3, 6}), (std::vector<int>{0, 1, 2}));
  EXPECT_EQ(np::scoring_die_indexes({2, 2, 2, 3, 4}), (std::vector<int>{0, 1, 2}));
  EXPECT_TRUE(np::scoring_die_indexes({2, 3, 4, 4, 6}).empty());
}

TEST(Scoring, RejectsAFaceOutsideOneToSix) {
  EXPECT_THROW(np::score_roll({0}), std::invalid_argument);
  EXPECT_THROW(np::points_for_group(7, 3), std::invalid_argument);
}
