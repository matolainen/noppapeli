#include "computer/policy.hpp"
#include "game/match.hpp"

#include <gtest/gtest.h>

TEST(ComputerPolicy, KeepsEveryScoringDie) {
  EXPECT_EQ(np::computer_hold({1, 1, 5, 3, 6}), (std::vector<int>{0, 1, 2}));
  EXPECT_EQ(np::computer_hold({2, 2, 2, 4, 4}), (std::vector<int>{0, 1, 2}));
}

TEST(ComputerPolicy, KeepsWhenFewerThanThreeDiceRemain) {
  EXPECT_EQ(np::computer_choose(1), np::Choice::Keep);
  EXPECT_EQ(np::computer_choose(2), np::Choice::Keep);
}

TEST(ComputerPolicy, ThrowsAgainWhenThreeOrMoreDiceRemainIncludingAFreshRoll) {
  EXPECT_EQ(np::computer_choose(3), np::Choice::ThrowAgain);
  EXPECT_EQ(np::computer_choose(5), np::Choice::ThrowAgain);
  EXPECT_EQ(np::computer_choose(10), np::Choice::ThrowAgain);
}

TEST(ComputerPolicy, PlaysTheSameScoringRulesAndThrowsAgainAfterEveryDieScores) {
  np::Match match = np::start_match(
      np::MatchConfig{6, 1, {np::Player{"Computer", 0, true}}});
  ASSERT_EQ(np::roll(match, {1, 1, 1, 1, 1, 1}), np::ApplyResult::Ok);
  EXPECT_EQ(np::computer_hold(match.last_roll), (std::vector<int>{0, 1, 2, 3, 4, 5}));
  ASSERT_EQ(np::hold(match, np::computer_hold(match.last_roll)), np::ApplyResult::Ok);
  EXPECT_EQ(np::computer_choose(match.dice_to_roll), np::Choice::ThrowAgain);

  ASSERT_EQ(np::choose(match, np::computer_choose(match.dice_to_roll)), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {1, 2, 3, 4, 6, 6}), np::ApplyResult::Ok);
  EXPECT_EQ(match.last_roll_points, 100);
  EXPECT_EQ(np::computer_hold(match.last_roll), (std::vector<int>{0}));
  ASSERT_EQ(np::hold(match, np::computer_hold(match.last_roll)), np::ApplyResult::Ok);
  EXPECT_EQ(match.dice_to_roll, 5);
  EXPECT_EQ(np::computer_choose(match.dice_to_roll), np::Choice::ThrowAgain);

  ASSERT_EQ(np::choose(match, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {2, 3, 4, 6, 6}), np::ApplyResult::Ok);
  EXPECT_EQ(match.players[0].score, 0);
  EXPECT_EQ(match.phase, np::Phase::Finished);
}
