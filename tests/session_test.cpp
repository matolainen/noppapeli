#include "terminal/session.hpp"

#include <gtest/gtest.h>

#include <sstream>
#include <stdexcept>

namespace {

class ScriptedRolls {
 public:
  explicit ScriptedRolls(std::vector<std::vector<int>> rolls) : rolls_(std::move(rolls)) {}

  std::vector<int> operator()(int count) const {
    if (index_ >= rolls_.size()) {
      throw std::runtime_error("missing scripted roll");
    }
    std::vector<int> dice = rolls_[index_++];
    if (static_cast<int>(dice.size()) != count) {
      throw std::runtime_error("scripted roll has the wrong size");
    }
    return dice;
  }

 private:
  std::vector<std::vector<int>> rolls_;
  mutable std::size_t index_ = 0;
};

}  // namespace

TEST(Session, ConfiguresAHumanAgainstTheComputer) {
  std::istringstream in("1\nAda\n6\n3\n");
  std::ostringstream out;
  const auto match = np::configure_match(in, out);
  ASSERT_TRUE(match);
  EXPECT_EQ(match->dice_count, 6);
  EXPECT_EQ(match->round_count, 3);
  ASSERT_EQ(match->players.size(), 2u);
  EXPECT_EQ(match->players[0].name, "Ada");
  EXPECT_FALSE(match->players[0].computer);
  EXPECT_EQ(match->players[1].name, "Computer");
  EXPECT_TRUE(match->players[1].computer);
  EXPECT_NE(out.str().find("against the computer"), std::string::npos);
}

TEST(Session, ConfiguresSeveralHumansAndRejectsABadCount) {
  std::istringstream in("2\n1\n2\nBea\nCal\n5\n1\n");
  std::ostringstream out;
  const auto match = np::configure_match(in, out);
  ASSERT_TRUE(match);
  ASSERT_EQ(match->players.size(), 2u);
  EXPECT_EQ(match->players[0].name, "Bea");
  EXPECT_EQ(match->players[1].name, "Cal");
  EXPECT_FALSE(match->players[0].computer);
  EXPECT_FALSE(match->players[1].computer);
  EXPECT_NE(out.str().find("Enter a whole number from 2 to 20."), std::string::npos);
}

TEST(Session, HumanKeepsAndTheComputerKeepsWhenOneDieRemains) {
  np::Match match = np::start_match(np::MatchConfig{
      5, 1, {np::Player{"Ada", 0, false}, np::Player{"Computer", 0, true}}});
  std::istringstream in("1 2 3 4\nk\n");
  std::ostringstream out;
  ScriptedRolls rolls({{1, 1, 1, 5, 2}, {1, 1, 1, 1, 2}});
  np::run_match(match, in, out, rolls);

  EXPECT_EQ(match.phase, np::Phase::Finished);
  EXPECT_EQ(match.players[0].score, 1050);
  EXPECT_EQ(match.players[1].score, 2000);
  EXPECT_NE(out.str().find("Computer wins with 2000."), std::string::npos) << out.str();
}

TEST(Session, ComputerThrowsAgainAfterAHotRollThenBusts) {
  np::Match match = np::start_match(np::MatchConfig{
      5, 1, {np::Player{"Ada", 0, false}, np::Player{"Computer", 0, true}}});
  std::istringstream in;
  std::ostringstream out;
  ScriptedRolls rolls(
      {{2, 3, 4, 4, 6}, {1, 1, 1, 1, 1}, {5, 5, 5, 5, 5}, {2, 2, 3, 3, 4}});
  np::run_match(match, in, out, rolls);

  EXPECT_EQ(match.phase, np::Phase::Finished);
  EXPECT_EQ(match.players[0].score, 0);
  EXPECT_EQ(match.players[1].score, 0);
  EXPECT_NE(out.str().find("throws again (5 dice)"), std::string::npos) << out.str();
  EXPECT_NE(out.str().find("4500 is subtracted"), std::string::npos) << out.str();
  EXPECT_NE(out.str().find("share the win with 0."), std::string::npos) << out.str();
}

TEST(Session, HotSeatPlayersAlternateOnOneKeyboard) {
  np::Match match = np::start_match(
      np::MatchConfig{5, 1, {np::Player{"Ada", 0, false}, np::Player{"Bea", 0, false}}});
  std::istringstream in("nope\n1 2 3 4\nbad\nk\n1 2\nt\n1\nk\n");
  std::ostringstream out;
  ScriptedRolls rolls({{1, 1, 1, 5, 2}, {1, 1, 2, 3, 4}, {1, 2, 3}});
  np::run_match(match, in, out, rolls);

  EXPECT_EQ(match.phase, np::Phase::Finished);
  EXPECT_EQ(match.players[0].score, 1050);
  EXPECT_EQ(match.players[1].score, 300);
  EXPECT_NE(out.str().find("Enter the numbers of the dice to keep, such as 1 or 1 3."),
            std::string::npos);
  EXPECT_NE(out.str().find("Enter k to keep or t to throw again."), std::string::npos);
  EXPECT_NE(out.str().find("Ada wins with 1050."), std::string::npos) << out.str();
}

TEST(Session, PlayerKeepsOneDieAndRerollsTheOtherFour) {
  np::Match match = np::start_match(np::MatchConfig{5, 1, {np::Player{"Ada", 0, false}}});
  std::istringstream in("1\nt\n1 2 3\nk\n");
  std::ostringstream out;
  ScriptedRolls rolls({{1, 1, 5, 3, 6}, {2, 2, 2, 4}});
  np::run_match(match, in, out, rolls);

  EXPECT_EQ(match.phase, np::Phase::Finished);
  EXPECT_EQ(match.players[0].score, 300);
  EXPECT_NE(out.str().find("Next roll: 4 dice"), std::string::npos) << out.str();
  EXPECT_NE(out.str().find("Ada wins with 300."), std::string::npos) << out.str();
}

TEST(Session, ConfigureStopsAtEndOfInput) {
  std::istringstream in("1\n");
  std::ostringstream out;
  EXPECT_FALSE(np::configure_match(in, out));
}
