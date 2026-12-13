#pragma once

#include <string>
#include <vector>

namespace np {

enum class Phase { AwaitingRoll, AwaitingHold, AwaitingChoice, Finished };

enum class Choice { Keep, ThrowAgain };

enum class ApplyResult { Ok, WrongPhase, InvalidDice };

struct Player {
  std::string name;
  int score = 0;
  bool computer = false;
};

struct MatchConfig {
  int dice_count = 5;
  int round_count = 1;
  std::vector<Player> players;
};

struct Match {
  int dice_count = 5;
  int round_count = 1;
  int round = 1;
  std::size_t turn_index = 0;
  std::vector<Player> players;
  Phase phase = Phase::AwaitingRoll;
  int running_total = 0;
  int last_roll_points = 0;
  int held_points = 0;
  std::vector<int> last_roll;
  std::vector<int> held;
  std::vector<int> set_aside;
  int dice_to_roll = 5;
  bool next_roll_replaces_set_aside = false;
  std::string announcement;
};

Match start_match(MatchConfig config);

// Scores the dice. A zero ends the turn. A scoring roll waits for the player to choose dice.
ApplyResult roll(Match& match, const std::vector<int>& dice);

// Sets aside the chosen dice from the latest roll. Indexes are positions in that roll.
// The selection must score on its own, and every chosen die must be part of that score.
ApplyResult hold(Match& match, const std::vector<int>& indexes);

// Keep banks the running total. Throw again leaves the next roll waiting.
ApplyResult choose(Match& match, Choice choice);

// Indexes of every player who holds the highest score. Empty when the match is not finished.
std::vector<std::size_t> winner_indexes(const Match& match);

}  // namespace np
