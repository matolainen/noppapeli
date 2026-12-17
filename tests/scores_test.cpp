#include "terminal/scores.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace {

class ScoreFiles {
 public:
  ScoreFiles() {
    directory_ = std::filesystem::current_path() / "score-tests" / std::to_string(++count_);
    std::filesystem::create_directories(directory_);
  }

  ~ScoreFiles() {
    std::error_code error;
    std::filesystem::remove_all(directory_, error);
  }

  std::filesystem::path high() const { return directory_ / "highscores.txt"; }

  void write(const std::filesystem::path& path, const std::string& text) const {
    std::ofstream out(path);
    ASSERT_TRUE(out) << path;
    out << text;
  }

 private:
  std::filesystem::path directory_;
  static int count_;
};

int ScoreFiles::count_ = 0;

std::string read_file(const std::filesystem::path& path) {
  std::ifstream in(path);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

}  // namespace

TEST(Scores, KeepsTheTenHighest) {
  np::ScoreList scores;
  for (int score = 1; score <= 11; ++score) {
    EXPECT_TRUE(np::consider_keep(scores, "P" + std::to_string(score), score, 5));
  }

  ASSERT_EQ(scores.size(), 10u);
  EXPECT_EQ(scores.front(), (np::ScoreEntry{"P11", 11, 5}));
  EXPECT_EQ(scores.back(), (np::ScoreEntry{"P2", 2, 5}));
  EXPECT_EQ(std::find_if(scores.begin(), scores.end(),
                         [](const np::ScoreEntry& entry) { return entry.score == 1; }),
            scores.end());
}

TEST(Scores, LeavesAnEqualEdgeScoreInPlace) {
  np::ScoreList scores;
  for (int i = 0; i < 10; ++i) {
    EXPECT_TRUE(np::consider_keep(scores, "P" + std::to_string(i), 100, 5));
  }
  const np::ScoreList full = scores;

  EXPECT_FALSE(np::consider_keep(scores, "Later", 100, 5));
  EXPECT_EQ(scores, full);

  EXPECT_TRUE(np::consider_keep(scores, "Higher", 101, 6));
  EXPECT_EQ(scores.front(), (np::ScoreEntry{"Higher", 101, 6}));
  EXPECT_EQ(scores.size(), 10u);
  EXPECT_EQ(std::find_if(scores.begin(), scores.end(),
                         [](const np::ScoreEntry& entry) { return entry.name == "P0"; }),
            scores.end());

  const np::ScoreList with_higher = scores;
  EXPECT_FALSE(np::consider_keep(scores, "Lower", 99, 10));
  EXPECT_EQ(scores, with_higher);
}

TEST(Scores, AllowsOneNameOnSeveralLines) {
  np::ScoreList scores;
  EXPECT_FALSE(np::consider_keep(scores, "Ada", 100, 4));
  EXPECT_FALSE(np::consider_keep(scores, "Ada", 100, 11));
  EXPECT_TRUE(np::consider_keep(scores, "Ada", 100, 5));
  EXPECT_TRUE(np::consider_keep(scores, "Ada", 400, 8));

  EXPECT_EQ(scores, (std::vector<np::ScoreEntry>{{"Ada", 400, 8}, {"Ada", 100, 5}}));
}

TEST(Scores, SavesAndLoadsNamesWithSpaces) {
  ScoreFiles files;
  np::ScoreList scores;
  EXPECT_TRUE(np::consider_keep(scores, "Min Max", 250, 5));
  EXPECT_TRUE(np::consider_keep(scores, "Ada", 100, 10));
  np::save_scores(scores, files.high());

  EXPECT_EQ(read_file(files.high()), "Min Max 250 5\nAda 100 10\n");
  EXPECT_EQ(np::load_scores(files.high()), scores);
  EXPECT_EQ(np::render_scores(scores), "High scores\nMin Max 250 (5 dice)\nAda 100 (10 dice)\n");
}

TEST(Scores, SkipsInvalidLinesAndCapsExtraLinesInFileOrder) {
  ScoreFiles files;
  const std::string name40(40, 'A');
  const std::string name41(41, 'B');
  files.write(files.high(), "not-a-score\n"
                             "\n"
                             "   50\n"
                             "Ada 0 5\n"
                             "Ada -3 5\n"
                             "Ada 100\n"
                             "Ada 100 4\n"
                             "Ada 100 11\n"
                             "Bea 150 junk\n"
                             "+20\n" +
                                 name41 + " 10 5\n" + name40 +
                                 " 80 6\n"
                                 "Min Max 250 5\n");
  EXPECT_EQ(np::load_scores(files.high()),
            (std::vector<np::ScoreEntry>{{"Min Max", 250, 5}, {name40, 80, 6}}));

  std::string extra;
  for (int score = 1; score <= 11; ++score) {
    extra += "N" + std::to_string(score) + " " + std::to_string(score) + " 7\n";
  }
  files.write(files.high(), extra);

  const np::ScoreList scores = np::load_scores(files.high());
  ASSERT_EQ(scores.size(), 10u);
  EXPECT_EQ(scores.front(), (np::ScoreEntry{"N11", 11, 7}));
  EXPECT_EQ(scores.back(), (np::ScoreEntry{"N2", 2, 7}));
}

TEST(Scores, MissingFileIsEmpty) {
  ScoreFiles files;
  const np::ScoreList scores = np::load_scores(files.high());
  EXPECT_TRUE(scores.empty());
  EXPECT_EQ(np::render_scores(scores), "High scores\n");
}
