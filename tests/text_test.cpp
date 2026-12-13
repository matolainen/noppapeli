#include "game/match.hpp"
#include "terminal/text.hpp"

#include <gtest/gtest.h>

TEST(Text, ParsesDiceToKeep) {
  EXPECT_EQ(np::parse_die_indexes("1", 5), (std::vector<int>{0}));
  EXPECT_EQ(np::parse_die_indexes("1 3", 5), (std::vector<int>{0, 2}));
  EXPECT_EQ(np::parse_die_indexes("1, 3", 5), (std::vector<int>{0, 2}));
  EXPECT_FALSE(np::parse_die_indexes("1 1", 5));
  EXPECT_FALSE(np::parse_die_indexes("6", 5));
  EXPECT_FALSE(np::parse_die_indexes("", 5));
}

TEST(Text, ParsesKeepAndThrowAgain) {
  EXPECT_EQ(np::parse_choice("k"), np::Choice::Keep);
  EXPECT_EQ(np::parse_choice(" Keep "), np::Choice::Keep);
  EXPECT_EQ(np::parse_choice("T"), np::Choice::ThrowAgain);
  EXPECT_EQ(np::parse_choice("throw again"), np::Choice::ThrowAgain);
  EXPECT_FALSE(np::parse_choice("bank"));
}

TEST(Text, ParsesSetupValues) {
  EXPECT_EQ(np::parse_mode("1"), 1);
  EXPECT_EQ(np::parse_mode("2"), 2);
  EXPECT_FALSE(np::parse_mode("3"));
  EXPECT_EQ(np::parse_bounded_int(" 10 ", 5, 10), 10);
  EXPECT_FALSE(np::parse_bounded_int("4", 5, 10));
  EXPECT_FALSE(np::parse_bounded_int("5abc", 5, 10));
  EXPECT_EQ(np::parse_name(" Ada "), "Ada");
  EXPECT_FALSE(np::parse_name("   "));
}

TEST(Text, RendersTheChoiceAndASharedWin) {
  np::Match match = np::start_match(
      np::MatchConfig{5, 1, {np::Player{"Ada", 0, false}, np::Player{"Computer", 0, true}}});
  ASSERT_EQ(np::roll(match, {1, 5, 2, 3, 4}), np::ApplyResult::Ok);
  const std::string holding = np::render(match);
  EXPECT_NE(holding.find("1) 1"), std::string::npos);
  EXPECT_NE(holding.find("2) 5"), std::string::npos);
  EXPECT_NE(holding.find("Scoring dice are worth 150."), std::string::npos);
  EXPECT_NE(holding.find("Which dice do you keep?"), std::string::npos);
  EXPECT_EQ(holding.find("Keep (k)"), std::string::npos);

  ASSERT_EQ(np::hold(match, {0, 1}), np::ApplyResult::Ok);
  const std::string choosing = np::render(match);
  EXPECT_NE(choosing.find("Ada's turn"), std::string::npos);
  EXPECT_NE(choosing.find("Running total: 150"), std::string::npos);
  EXPECT_NE(choosing.find("Kept: 1 5 (150)"), std::string::npos);
  EXPECT_NE(choosing.find("Set aside: 1 5"), std::string::npos);
  EXPECT_NE(choosing.find("Next roll: 3 dice"), std::string::npos);
  EXPECT_NE(choosing.find("Keep (k) or throw again (t)?"), std::string::npos);

  ASSERT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  ASSERT_EQ(np::roll(match, {1, 5, 2, 3, 6}), np::ApplyResult::Ok);
  ASSERT_EQ(np::hold(match, {0, 1}), np::ApplyResult::Ok);
  EXPECT_EQ(np::render(match).find("Keep (k)"), std::string::npos);
  ASSERT_EQ(np::choose(match, np::Choice::Keep), np::ApplyResult::Ok);
  const std::string done = np::render(match);
  EXPECT_NE(done.find("Ada and Computer share the win with 150."), std::string::npos);
}
