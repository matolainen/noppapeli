#include "game/match.hpp"
#include "game/scoring.hpp"

#include <gtest/gtest.h>

namespace {

np::Match solo(int rounds = 1, int dice = 5) {
  return np::start_match(np::MatchConfig{dice, rounds, {np::Player{"Ada", 0, false}}});
}

void keep_all(np::Match& match) {
  ASSERT_EQ(np::hold(match, np::scoring_die_indexes(match.last_roll)), np::ApplyResult::Ok);
}

np::Match pair_match(int rounds = 1) {
  return np::start_match(
      np::MatchConfig{5, rounds, {np::Player{"Ada", 0, false}, np::Player{"Bea", 0, false}}});
}

}  // namespace

TEST(Match, WorkedExampleFollowUpScoresOnItsOwn) {
  np::Match match = solo(1);
  ASSERT_EQ(np::roll(match, {1, 1, 1, 5, 2}), np::ApplyResult::Ok);
  keep_all(match);
  EXPECT_EQ(match.running_total, 1050);
  EXPECT_EQ(match.set_aside, (std::vector<int>{1, 1, 1, 5}));
  EXPECT_EQ(match.dice_to_roll, 1);
  EXPECT_EQ(match.phase, np::Phase::AwaitingChoice);

  ASSERT_EQ(np::choose(match, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {1}), np::ApplyResult::Ok);
  keep_all(match);
  EXPECT_EQ(match.last_roll_points, 100);
  EXPECT_EQ(match.running_total, 1150);
  EXPECT_EQ(match.set_aside, (std::vector<int>{1, 1, 1, 5, 1}));
}

TEST(Match, FollowUpBustFloorsAtZeroAndSubtractsTheRunningTotal) {
  np::Match poor = solo(2);
  ASSERT_EQ(np::roll(poor, {2, 2, 2, 2, 3}), np::ApplyResult::Ok);
  keep_all(poor);
  ASSERT_EQ(np::choose(poor, np::Choice::Keep), np::ApplyResult::Ok);
  EXPECT_EQ(poor.players[0].score, 400);

  ASSERT_EQ(np::roll(poor, {1, 1, 1, 5, 2}), np::ApplyResult::Ok);
  keep_all(poor);
  ASSERT_EQ(np::choose(poor, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(poor, {3}), np::ApplyResult::Ok);
  EXPECT_EQ(poor.players[0].score, 0);
  EXPECT_EQ(poor.phase, np::Phase::Finished);

  np::Match rich = solo(2);
  ASSERT_EQ(np::roll(rich, {1, 1, 1, 1, 2}), np::ApplyResult::Ok);
  keep_all(rich);
  ASSERT_EQ(np::choose(rich, np::Choice::Keep), np::ApplyResult::Ok);
  EXPECT_EQ(rich.players[0].score, 2000);
  ASSERT_EQ(np::roll(rich, {1, 1, 1, 5, 2}), np::ApplyResult::Ok);
  keep_all(rich);
  ASSERT_EQ(np::choose(rich, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(rich, {3}), np::ApplyResult::Ok);
  EXPECT_EQ(rich.players[0].score, 950);
}

TEST(Match, OpeningBustSubtractsNothing) {
  np::Match match = pair_match();
  ASSERT_EQ(np::roll(match, {2, 3, 4, 4, 6}), np::ApplyResult::Ok);
  EXPECT_EQ(match.players[0].score, 0);
  EXPECT_EQ(match.turn_index, 1u);
  EXPECT_EQ(match.phase, np::Phase::AwaitingRoll);
  EXPECT_NE(match.announcement.find("score stays 0"), std::string::npos);
}

TEST(Match, SavedDiceDoNotMergeWithTheNextRoll) {
  np::Match match = solo();
  ASSERT_EQ(np::roll(match, {1, 1, 2, 3, 4}), np::ApplyResult::Ok);
  keep_all(match);
  EXPECT_EQ(match.running_total, 200);
  ASSERT_EQ(np::choose(match, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {1, 2, 3}), np::ApplyResult::Ok);
  keep_all(match);
  EXPECT_EQ(match.last_roll_points, 100);
  EXPECT_EQ(match.running_total, 300);
}

TEST(Match, EveryDieScoredOpensAFreshRollAndDoesNotKeepOldDice) {
  np::Match match = solo(1, 6);
  ASSERT_EQ(np::roll(match, {1, 1, 1, 1, 1, 1}), np::ApplyResult::Ok);
  keep_all(match);
  EXPECT_EQ(match.running_total, 4000);
  EXPECT_EQ(match.dice_to_roll, 6);
  EXPECT_TRUE(match.next_roll_replaces_set_aside);

  ASSERT_EQ(np::choose(match, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {5, 5, 5, 5, 5, 2}), np::ApplyResult::Ok);
  keep_all(match);
  EXPECT_EQ(match.running_total, 5500);
  EXPECT_EQ(match.set_aside, (std::vector<int>{5, 5, 5, 5, 5}));
  EXPECT_EQ(match.dice_to_roll, 1);
}

TEST(Match, FreshRollBustSubtractsTheWholeRunningTotal) {
  np::Match match = solo();
  ASSERT_EQ(np::roll(match, {1, 1, 1, 1, 1}), np::ApplyResult::Ok);
  keep_all(match);
  ASSERT_EQ(np::choose(match, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {5, 5, 5, 5, 5}), np::ApplyResult::Ok);
  keep_all(match);
  EXPECT_EQ(match.running_total, 4500);
  ASSERT_EQ(np::choose(match, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {2, 2, 3, 3, 4}), np::ApplyResult::Ok);
  EXPECT_EQ(match.players[0].score, 0);
}

TEST(Match, KeepEndsTheTurnAndTheNextPlayerPlays) {
  np::Match match = pair_match();
  ASSERT_EQ(np::roll(match, {1, 1, 1, 5, 2}), np::ApplyResult::Ok);
  keep_all(match);
  ASSERT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  EXPECT_EQ(match.players[0].score, 1050);
  EXPECT_EQ(match.running_total, 0);
  EXPECT_EQ(match.turn_index, 1u);
  EXPECT_EQ(match.round, 1);
  EXPECT_EQ(match.phase, np::Phase::AwaitingRoll);
}

TEST(Match, EachPlayerTakesTheSameNumberOfTurnsThenHighestScoreWins) {
  np::Match match = pair_match(2);
  ASSERT_EQ(np::roll(match, {1, 5, 2, 3, 4}), np::ApplyResult::Ok);
  keep_all(match);
  ASSERT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {2, 2, 2, 3, 4}), np::ApplyResult::Ok);
  keep_all(match);
  ASSERT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  EXPECT_EQ(match.round, 2);
  EXPECT_EQ(match.turn_index, 0u);

  ASSERT_EQ(np::roll(match, {2, 3, 4, 4, 6}), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {1, 1, 2, 3, 4}), np::ApplyResult::Ok);
  keep_all(match);
  ASSERT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  EXPECT_EQ(match.phase, np::Phase::Finished);
  EXPECT_EQ(match.players[0].score, 150);
  EXPECT_EQ(match.players[1].score, 400);
  EXPECT_EQ(np::winner_indexes(match), (std::vector<std::size_t>{1}));
}

TEST(Match, ATieIsASharedWin) {
  np::Match match = pair_match();
  ASSERT_EQ(np::roll(match, {1, 5, 2, 3, 4}), np::ApplyResult::Ok);
  keep_all(match);
  ASSERT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {1, 5, 2, 3, 6}), np::ApplyResult::Ok);
  keep_all(match);
  ASSERT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  EXPECT_EQ(match.phase, np::Phase::Finished);
  EXPECT_EQ(np::winner_indexes(match), (std::vector<std::size_t>{0, 1}));
}

TEST(Match, RejectsARollInTheWrongPhaseOrOfTheWrongSize) {
  np::Match match = solo();
  EXPECT_EQ(np::roll(match, {1, 1, 1}), np::ApplyResult::InvalidDice);
  ASSERT_EQ(np::roll(match, {1, 1, 1, 5, 2}), np::ApplyResult::Ok);
  EXPECT_EQ(np::roll(match, {1}), np::ApplyResult::WrongPhase);
  EXPECT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::WrongPhase);
  keep_all(match);
  EXPECT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  EXPECT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::WrongPhase);
}

TEST(Match, PlayerCanKeepOneScoringDieAndRethrowTheRest) {
  np::Match match = solo();
  ASSERT_EQ(np::roll(match, {1, 1, 5, 3, 6}), np::ApplyResult::Ok);
  EXPECT_EQ(match.phase, np::Phase::AwaitingHold);
  EXPECT_EQ(match.running_total, 0);
  EXPECT_EQ(match.last_roll_points, 250);

  ASSERT_EQ(np::hold(match, {0}), np::ApplyResult::Ok);
  EXPECT_EQ(match.held, (std::vector<int>{1}));
  EXPECT_EQ(match.held_points, 100);
  EXPECT_EQ(match.running_total, 100);
  EXPECT_EQ(match.set_aside, (std::vector<int>{1}));
  EXPECT_EQ(match.dice_to_roll, 4);
  EXPECT_FALSE(match.next_roll_replaces_set_aside);
  EXPECT_EQ(match.phase, np::Phase::AwaitingChoice);

  ASSERT_EQ(np::choose(match, np::Choice::ThrowAgain), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {2, 2, 2, 4}), np::ApplyResult::Ok);
  ASSERT_EQ(np::hold(match, {0, 1, 2}), np::ApplyResult::Ok);
  EXPECT_EQ(match.running_total, 300);
  EXPECT_EQ(match.dice_to_roll, 1);
}

TEST(Match, AKeptSelectionMustScoreOnItsOwn) {
  np::Match match = solo();
  ASSERT_EQ(np::roll(match, {1, 1, 5, 3, 6}), np::ApplyResult::Ok);
  EXPECT_EQ(np::hold(match, {3}), np::ApplyResult::InvalidDice);
  EXPECT_EQ(np::hold(match, {0, 3}), np::ApplyResult::InvalidDice);
  EXPECT_EQ(np::hold(match, {}), np::ApplyResult::InvalidDice);
  EXPECT_EQ(np::hold(match, {0, 0}), np::ApplyResult::InvalidDice);
  EXPECT_EQ(match.phase, np::Phase::AwaitingHold);
  EXPECT_EQ(match.running_total, 0);

  ASSERT_EQ(np::hold(match, {0, 2}), np::ApplyResult::Ok);
  EXPECT_EQ(match.held_points, 150);
  EXPECT_EQ(match.dice_to_roll, 3);

  np::Match triples = solo();
  ASSERT_EQ(np::roll(triples, {2, 2, 2, 3, 4}), np::ApplyResult::Ok);
  EXPECT_EQ(np::hold(triples, {0}), np::ApplyResult::InvalidDice);
  EXPECT_EQ(np::hold(triples, {0, 1}), np::ApplyResult::InvalidDice);
  ASSERT_EQ(np::hold(triples, {0, 1, 2}), np::ApplyResult::Ok);
  EXPECT_EQ(triples.held_points, 200);
  EXPECT_EQ(triples.dice_to_roll, 2);
}

TEST(Match, RejectsAnIllegalSetup) {
  EXPECT_THROW(np::start_match(np::MatchConfig{4, 1, {np::Player{"Ada", 0, false}}}),
               std::invalid_argument);
  EXPECT_THROW(np::start_match(np::MatchConfig{5, 0, {np::Player{"Ada", 0, false}}}),
               std::invalid_argument);
  EXPECT_THROW(np::start_match(np::MatchConfig{5, 1, {}}), std::invalid_argument);
}
