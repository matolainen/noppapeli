#include "terminal/text.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <sstream>

namespace np {
namespace {

std::string trim_copy(std::string_view text) {
  const auto begin = text.find_first_not_of(" \t\r\n");
  if (begin == std::string_view::npos) {
    return {};
  }
  const auto end = text.find_last_not_of(" \t\r\n");
  return std::string(text.substr(begin, end - begin + 1));
}

std::string lower_copy(std::string text) {
  for (char& ch : text) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  return text;
}

std::string join_dice(const std::vector<int>& dice) {
  std::ostringstream out;
  for (std::size_t i = 0; i < dice.size(); ++i) {
    if (i != 0) {
      out << ' ';
    }
    out << dice[i];
  }
  return out.str();
}

std::string winners_text(const Match& match) {
  const std::vector<std::size_t> winners = winner_indexes(match);
  if (winners.empty()) {
    return {};
  }
  const int score = match.players[winners.front()].score;
  if (winners.size() == 1) {
    return match.players[winners.front()].name + " wins with " + std::to_string(score) + ".";
  }

  std::string names;
  for (std::size_t i = 0; i < winners.size(); ++i) {
    if (i > 0 && i + 1 == winners.size()) {
      names += " and ";
    } else if (i > 0) {
      names += ", ";
    }
    names += match.players[winners[i]].name;
  }
  return names + " share the win with " + std::to_string(score) + ".";
}

}  // namespace

std::string render(const Match& match) {
  std::ostringstream out;
  if (!match.announcement.empty()) {
    out << match.announcement << "\n\n";
  }
  const int shown_round = std::min(match.round, match.round_count);
  out << "Round " << shown_round << " of " << match.round_count << ". Dice: " << match.dice_count
      << "\n";
  for (const Player& player : match.players) {
    out << player.name << ": " << player.score << "\n";
  }
  if (match.phase == Phase::Finished) {
    out << "\n" << winners_text(match) << "\n\n";
    return out.str();
  }

  const Player& player = match.players[match.turn_index];
  out << "\n" << player.name << "'s turn. Running total: " << match.running_total << "\n";
  if (match.phase == Phase::AwaitingHold) {
    out << "Last roll:\n";
    for (std::size_t index = 0; index < match.last_roll.size(); ++index) {
      out << (index + 1) << ") " << match.last_roll[index] << "\n";
    }
    out << "Scoring dice are worth " << match.last_roll_points << ".\n";
    if (!player.computer) {
      out << "Which dice do you keep?\n";
    }
  } else if (match.phase == Phase::AwaitingChoice) {
    out << "Kept: " << join_dice(match.held) << " (" << match.held_points << ")\n";
    out << "Set aside: " << (match.set_aside.empty() ? "none" : join_dice(match.set_aside))
        << "\n";
    out << "Next roll: " << match.dice_to_roll << (match.dice_to_roll == 1 ? " die" : " dice")
        << "\n";
    if (!player.computer) {
      out << "Keep (k) or throw again (t)?\n";
    }
  }
  out << "\n";
  return out.str();
}

std::optional<Choice> parse_choice(std::string_view line) {
  const std::string text = lower_copy(trim_copy(line));
  if (text == "k" || text == "keep") {
    return Choice::Keep;
  }
  if (text == "t" || text == "throw" || text == "throw again") {
    return Choice::ThrowAgain;
  }
  return std::nullopt;
}

std::optional<std::vector<int>> parse_die_indexes(std::string_view line, int count) {
  const std::string text = trim_copy(line);
  if (text.empty() || count <= 0) {
    return std::nullopt;
  }

  std::vector<int> indexes;
  std::string token;
  auto flush = [&]() -> bool {
    if (token.empty()) {
      return true;
    }
    const auto number = parse_bounded_int(token, 1, count);
    token.clear();
    if (!number) {
      return false;
    }
    indexes.push_back(*number - 1);
    return true;
  };

  for (const char ch : text) {
    if (ch == ' ' || ch == '\t' || ch == ',') {
      if (!flush()) {
        return std::nullopt;
      }
    } else {
      token.push_back(ch);
    }
  }
  if (!flush() || indexes.empty()) {
    return std::nullopt;
  }

  std::vector<bool> seen(static_cast<std::size_t>(count), false);
  for (const int index : indexes) {
    if (seen[static_cast<std::size_t>(index)]) {
      return std::nullopt;
    }
    seen[static_cast<std::size_t>(index)] = true;
  }
  return indexes;
}

std::optional<int> parse_mode(std::string_view line) {
  return parse_bounded_int(line, 1, 2);
}

std::optional<int> parse_bounded_int(std::string_view line, int lo, int hi) {
  const std::string text = trim_copy(line);
  if (text.empty()) {
    return std::nullopt;
  }
  int value = 0;
  const char* const first = text.data();
  const char* const last = text.data() + text.size();
  const auto [ptr, ec] = std::from_chars(first, last, value);
  if (ec != std::errc{} || ptr != last || value < lo || value > hi) {
    return std::nullopt;
  }
  return value;
}

std::optional<std::string> parse_name(std::string_view line) {
  std::string name = trim_copy(line);
  if (name.empty() || name.size() > 40) {
    return std::nullopt;
  }
  return name;
}

}  // namespace np
