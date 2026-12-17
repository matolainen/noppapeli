#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace np {

struct ScoreEntry {
  std::string name;
  int score = 0;
  int dice_count = 0;
};

using ScoreList = std::vector<ScoreEntry>;

bool operator==(const ScoreEntry& left, const ScoreEntry& right);

// A missing file is an empty list. A line that is not a name, a positive score, and a dice
// count from 5 to 10 is skipped. More than 10 lines are reduced with the same rules as a new
// keep, in file order.
ScoreList load_scores(const std::filesystem::path& path);

// Offers one kept total to the high-score list. Returns true when the list changes.
bool consider_keep(ScoreList& scores, std::string name, int score, int dice_count);

void save_scores(const ScoreList& scores, const std::filesystem::path& path);

std::string render_scores(const ScoreList& scores);

}  // namespace np
