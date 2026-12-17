#include "terminal/scores.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace np {
namespace {

constexpr int list_limit = 10;

std::optional<int> parse_whole_number(std::string_view text) {
  int value = 0;
  const char* const first = text.data();
  const char* const last = text.data() + text.size();
  const auto [ptr, ec] = std::from_chars(first, last, value);
  if (ec != std::errc{} || ptr != last) {
    return std::nullopt;
  }
  return value;
}

std::optional<ScoreEntry> parse_score_line(std::string_view line) {
  const auto begin = line.find_first_not_of(" \t\r\n");
  if (begin == std::string_view::npos) {
    return std::nullopt;
  }
  const auto end = line.find_last_not_of(" \t\r\n");
  const std::string text(line.substr(begin, end - begin + 1));
  const auto split = text.find_last_of(" \t");
  if (split == std::string::npos) {
    return std::nullopt;
  }

  const std::string dice_text = text.substr(split + 1);
  std::string rest = text.substr(0, split);
  const auto rest_end = rest.find_last_not_of(" \t");
  if (rest_end == std::string::npos) {
    return std::nullopt;
  }
  rest.resize(rest_end + 1);
  const auto score_split = rest.find_last_of(" \t");
  if (score_split == std::string::npos) {
    return std::nullopt;
  }
  const std::string score_text = rest.substr(score_split + 1);
  std::string name = rest.substr(0, score_split);
  const auto name_end = name.find_last_not_of(" \t");
  if (name_end == std::string::npos) {
    return std::nullopt;
  }
  name.resize(name_end + 1);
  if (name.empty() || name.size() > 40) {
    return std::nullopt;
  }

  const auto score = parse_whole_number(score_text);
  const auto dice_count = parse_whole_number(dice_text);
  if (!score || *score <= 0 || !dice_count || *dice_count < 5 || *dice_count > 10) {
    return std::nullopt;
  }
  return ScoreEntry{std::move(name), *score, *dice_count};
}

bool insert_ranked(ScoreList& scores, ScoreEntry entry) {
  const auto by_rank = [](const ScoreEntry& left, const ScoreEntry& right) {
    return left.score > right.score;
  };
  if (static_cast<int>(scores.size()) < list_limit) {
    scores.push_back(std::move(entry));
    std::stable_sort(scores.begin(), scores.end(), by_rank);
    return true;
  }

  const auto edge = std::min_element(scores.begin(), scores.end(),
                                      [](const ScoreEntry& left, const ScoreEntry& right) {
                                        return left.score < right.score;
                                      });
  if (entry.score <= edge->score) {
    return false;
  }
  scores.erase(edge);
  scores.push_back(std::move(entry));
  std::stable_sort(scores.begin(), scores.end(), by_rank);
  return true;
}

void save_list(const std::filesystem::path& path, const ScoreList& scores) {
  std::ofstream out(path, std::ios::trunc);
  if (!out) {
    throw std::runtime_error("could not write scores");
  }
  for (const ScoreEntry& entry : scores) {
    out << entry.name << ' ' << entry.score << ' ' << entry.dice_count << '\n';
  }
  if (!out) {
    throw std::runtime_error("could not write scores");
  }
}

}  // namespace

bool operator==(const ScoreEntry& left, const ScoreEntry& right) {
  return left.name == right.name && left.score == right.score &&
         left.dice_count == right.dice_count;
}

ScoreList load_scores(const std::filesystem::path& path) {
  if (!std::filesystem::exists(path)) {
    return {};
  }
  std::ifstream in(path);
  if (!in) {
    throw std::runtime_error("could not read scores");
  }

  ScoreList scores;
  std::string line;
  while (std::getline(in, line)) {
    if (auto entry = parse_score_line(line)) {
      insert_ranked(scores, std::move(*entry));
    }
  }
  return scores;
}

bool consider_keep(ScoreList& scores, std::string name, int score, int dice_count) {
  if (name.empty() || name.size() > 40 || score <= 0 || dice_count < 5 || dice_count > 10) {
    return false;
  }
  return insert_ranked(scores, ScoreEntry{std::move(name), score, dice_count});
}

void save_scores(const ScoreList& scores, const std::filesystem::path& path) {
  save_list(path, scores);
}

std::string render_scores(const ScoreList& scores) {
  std::ostringstream out;
  out << "High scores\n";
  for (const ScoreEntry& entry : scores) {
    out << entry.name << ' ' << entry.score << " (" << entry.dice_count << " dice)\n";
  }
  return out.str();
}

}  // namespace np
