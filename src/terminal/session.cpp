#include "terminal/session.hpp"

#include "computer/policy.hpp"
#include "terminal/scores.hpp"
#include "terminal/text.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace np {
namespace {

template <typename Parse>
auto ask(std::istream& in, std::ostream& out, const std::string& prompt, const std::string& error,
         Parse parse) -> decltype(parse(std::string_view{})) {
  while (true) {
    out << prompt;
    std::string line;
    if (!std::getline(in, line)) {
      return {};
    }
    if (auto value = parse(line)) {
      return value;
    }
    out << error << "\n";
  }
}

}  // namespace

std::optional<Match> configure_match(std::istream& in, std::ostream& out) {
  const auto mode = ask(in, out,
                         "Select a game:\n"
                         "1) One player against the computer\n"
                         "2) Several players at this keyboard\n"
                         "> ",
                         "Enter 1 or 2.", parse_mode);
  if (!mode) {
    return std::nullopt;
  }

  std::vector<Player> players;
  if (*mode == 1) {
    const auto name = ask(in, out, "Your name:\n> ", "Enter a name.", parse_name);
    if (!name) {
      return std::nullopt;
    }
    players.push_back(Player{*name, 0, false});
    players.push_back(Player{"Computer", 0, true});
  } else {
    const auto count =
        ask(in, out, "How many players?\n> ", "Enter a whole number from 2 to 20.",
            [](std::string_view line) { return parse_bounded_int(line, 2, 20); });
    if (!count) {
      return std::nullopt;
    }
    for (int i = 1; i <= *count; ++i) {
      const auto name = ask(in, out, "Player " + std::to_string(i) + " name:\n> ", "Enter a name.",
                            parse_name);
      if (!name) {
        return std::nullopt;
      }
      players.push_back(Player{*name, 0, false});
    }
  }

  const auto dice = ask(in, out, "Dice (5-10):\n> ", "Enter a whole number from 5 to 10.",
                        [](std::string_view line) { return parse_bounded_int(line, 5, 10); });
  if (!dice) {
    return std::nullopt;
  }
  const auto rounds = ask(in, out, "Rounds:\n> ", "Enter a whole number from 1 to 1000.",
                          [](std::string_view line) { return parse_bounded_int(line, 1, 1000); });
  if (!rounds) {
    return std::nullopt;
  }

  return start_match(MatchConfig{*dice, *rounds, std::move(players)});
}

void run_match(Match& match, std::istream& in, std::ostream& out, const Roller& roller,
               const std::filesystem::path& high_scores) {
  ScoreList scores = load_scores(high_scores);
  while (match.phase != Phase::Finished) {
    if (match.phase == Phase::AwaitingRoll) {
      const std::vector<int> dice = roller(match.dice_to_roll);
      if (roll(match, dice) != ApplyResult::Ok) {
        throw std::logic_error("roll was rejected");
      }
      if (match.phase == Phase::AwaitingHold && match.players[match.turn_index].computer) {
        if (hold(match, computer_hold(match.last_roll)) != ApplyResult::Ok) {
          throw std::logic_error("computer hold was rejected");
        }
      }
      out << render(match);
      continue;
    }

    if (match.phase == Phase::AwaitingHold) {
      std::string line;
      if (!std::getline(in, line)) {
        return;
      }
      const auto indexes = parse_die_indexes(line, static_cast<int>(match.last_roll.size()));
      if (!indexes) {
        out << "Enter the numbers of the dice to keep, such as 1 or 1 3.\n";
        continue;
      }
      if (hold(match, *indexes) != ApplyResult::Ok) {
        out << "Every die you keep has to be part of the score.\n";
        continue;
      }
      out << render(match);
      continue;
    }

    if (match.players[match.turn_index].computer) {
      if (choose(match, computer_choose(match.dice_to_roll)) != ApplyResult::Ok) {
        throw std::logic_error("computer choice was rejected");
      }
      out << render(match);
      continue;
    }

    std::string line;
    if (!std::getline(in, line)) {
      return;
    }
    const auto decision = parse_choice(line);
    if (!decision) {
      out << "Enter k to keep or t to throw again.\n";
      continue;
    }
    const bool keeping = *decision == Choice::Keep;
    const std::string name = match.players[match.turn_index].name;
    const int kept = match.running_total;
    const int dice_count = match.dice_count;
    if (choose(match, *decision) != ApplyResult::Ok) {
      throw std::logic_error("choice was rejected");
    }
    if (keeping && consider_keep(scores, name, kept, dice_count)) {
      save_scores(scores, high_scores);
    }
    out << render(match);
  }
  out << render_scores(scores);
}

}  // namespace np
