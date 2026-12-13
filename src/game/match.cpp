#include "game/match.hpp"

#include "game/scoring.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace np {
namespace {

std::string join_dice(const std::vector<int>& dice) {
  std::string text;
  for (std::size_t i = 0; i < dice.size(); ++i) {
    if (i != 0) {
      text += ' ';
    }
    text += std::to_string(dice[i]);
  }
  return text;
}

void finish_turn(Match& match, std::string announcement) {
  match.announcement = std::move(announcement);
  match.running_total = 0;
  match.last_roll.clear();
  match.last_roll_points = 0;
  match.held.clear();
  match.held_points = 0;
  match.set_aside.clear();
  match.dice_to_roll = match.dice_count;
  match.next_roll_replaces_set_aside = false;

  ++match.turn_index;
  if (match.turn_index >= match.players.size()) {
    match.turn_index = 0;
    ++match.round;
  }
  match.phase = match.round > match.round_count ? Phase::Finished : Phase::AwaitingRoll;
}

}  // namespace

Match start_match(MatchConfig config) {
  if (config.dice_count < 5 || config.dice_count > 10) {
    throw std::invalid_argument("dice count");
  }
  if (config.round_count < 1) {
    throw std::invalid_argument("rounds");
  }
  if (config.players.empty()) {
    throw std::invalid_argument("players");
  }

  Match match;
  match.dice_count = config.dice_count;
  match.round_count = config.round_count;
  match.dice_to_roll = config.dice_count;
  match.players = std::move(config.players);
  match.phase = Phase::AwaitingRoll;
  match.round = 1;
  match.turn_index = 0;
  return match;
}

ApplyResult roll(Match& match, const std::vector<int>& dice) {
  if (match.phase != Phase::AwaitingRoll) {
    return ApplyResult::WrongPhase;
  }
  if (static_cast<int>(dice.size()) != match.dice_to_roll) {
    return ApplyResult::InvalidDice;
  }
  for (const int face : dice) {
    if (face < 1 || face > 6) {
      return ApplyResult::InvalidDice;
    }
  }

  match.announcement.clear();
  match.held.clear();
  match.held_points = 0;
  if (match.next_roll_replaces_set_aside) {
    match.set_aside.clear();
    match.next_roll_replaces_set_aside = false;
  }

  const RollScore scored = score_roll(dice);
  match.last_roll = dice;
  match.last_roll_points = scored.points;

  const std::string& name = match.players[match.turn_index].name;
  if (scored.points == 0) {
    const int subtracted = match.running_total;
    Player& player = match.players[match.turn_index];
    player.score = std::max(0, player.score - subtracted);
    std::string announcement = name + " rolled " + join_dice(dice) + " for 0. ";
    if (subtracted == 0) {
      announcement += "The score stays " + std::to_string(player.score) + ".";
    } else {
      announcement += std::to_string(subtracted) + " is subtracted. " + name + "'s score is " +
                      std::to_string(player.score) + ".";
    }
    finish_turn(match, std::move(announcement));
    return ApplyResult::Ok;
  }

  match.phase = Phase::AwaitingHold;
  return ApplyResult::Ok;
}

ApplyResult hold(Match& match, const std::vector<int>& indexes) {
  if (match.phase != Phase::AwaitingHold) {
    return ApplyResult::WrongPhase;
  }
  if (indexes.empty()) {
    return ApplyResult::InvalidDice;
  }

  std::vector<bool> chosen(match.last_roll.size(), false);
  std::vector<int> kept;
  kept.reserve(indexes.size());
  for (const int index : indexes) {
    if (index < 0 || static_cast<std::size_t>(index) >= match.last_roll.size() ||
        chosen[static_cast<std::size_t>(index)]) {
      return ApplyResult::InvalidDice;
    }
    chosen[static_cast<std::size_t>(index)] = true;
    kept.push_back(match.last_roll[static_cast<std::size_t>(index)]);
  }

  const RollScore scored = score_roll(kept);
  if (scored.points <= 0 || !scored.non_scoring.empty()) {
    return ApplyResult::InvalidDice;
  }

  std::vector<int> in_roll_order;
  for (std::size_t index = 0; index < match.last_roll.size(); ++index) {
    if (chosen[index]) {
      in_roll_order.push_back(match.last_roll[index]);
    }
  }

  match.held = in_roll_order;
  match.held_points = scored.points;
  match.running_total += scored.points;
  match.set_aside.insert(match.set_aside.end(), in_roll_order.begin(), in_roll_order.end());

  const int remaining = static_cast<int>(match.last_roll.size() - in_roll_order.size());
  if (remaining == 0) {
    match.dice_to_roll = match.dice_count;
    match.next_roll_replaces_set_aside = true;
  } else {
    match.dice_to_roll = remaining;
    match.next_roll_replaces_set_aside = false;
  }
  match.phase = Phase::AwaitingChoice;
  return ApplyResult::Ok;
}

ApplyResult choose(Match& match, Choice choice) {
  if (match.phase != Phase::AwaitingChoice) {
    return ApplyResult::WrongPhase;
  }

  const std::string name = match.players[match.turn_index].name;
  if (choice == Choice::ThrowAgain) {
    match.announcement = name + " throws again (" + std::to_string(match.dice_to_roll) +
                         (match.dice_to_roll == 1 ? " die)." : " dice).");
    match.phase = Phase::AwaitingRoll;
    return ApplyResult::Ok;
  }

  Player& player = match.players[match.turn_index];
  player.score += match.running_total;
  const int kept = match.running_total;
  finish_turn(match, name + " keeps " + std::to_string(kept) + ". " + name + "'s score is " +
                         std::to_string(player.score) + ".");
  return ApplyResult::Ok;
}

std::vector<std::size_t> winner_indexes(const Match& match) {
  std::vector<std::size_t> winners;
  if (match.phase != Phase::Finished || match.players.empty()) {
    return winners;
  }
  int best = match.players.front().score;
  for (const Player& player : match.players) {
    best = std::max(best, player.score);
  }
  for (std::size_t i = 0; i < match.players.size(); ++i) {
    if (match.players[i].score == best) {
      winners.push_back(i);
    }
  }
  return winners;
}

}  // namespace np
