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
    EXPECT_TRUE(np::consider_keep(scores, "P" + std::to_string(score), score));
  }

  ASSERT_EQ(scores.size(), 10u);
  EXPECT_EQ(scores.front(), (np::ScoreEntry{"P11", 11}));
  EXPECT_EQ(scores.back(), (np::ScoreEntry{"P2", 2}));
  EXPECT_EQ(std::find_if(scores.begin(), scores.end(),
                         [](const np::ScoreEntry& entry) { return entry.score == 1; }),
            scores.end());
}

TEST(Scores, LeavesAnEqualEdgeScoreInPlace) {
  np::ScoreList scores;
  for (int i = 0; i < 10; ++i) {
    EXPECT_TRUE(np::consider_keep(scores, "P" + std::to_string(i), 100));
  }
  const np::ScoreList full = scores;

  EXPECT_FALSE(np::consider_keep(scores, "Later", 100));
  EXPECT_EQ(scores, full);

  EXPECT_TRUE(np::consider_keep(scores, "Higher", 101));
  EXPECT_EQ(scores.front(), (np::ScoreEntry{"Higher", 101}));
  EXPECT_EQ(scores.size(), 10u);
  EXPECT_EQ(std::find_if(scores.begin(), scores.end(),
                         [](const np::ScoreEntry& entry) { return entry.name == "P0"; }),
            scores.end());

  const np::ScoreList with_higher = scores;
  EXPECT_FALSE(np::consider_keep(scores, "Lower", 99));
  EXPECT_EQ(scores, with_higher);
}

TEST(Scores, AllowsOneNameOnSeveralLines) {
  np::ScoreList scores;
  EXPECT_TRUE(np::consider_keep(scores, "Ada", 100));
  EXPECT_TRUE(np::consider_keep(scores, "Ada", 400));

  EXPECT_EQ(scores, (std::vector<np::ScoreEntry>{{"Ada", 400}, {"Ada", 100}}));
}

TEST(Scores, SavesAndLoadsNamesWithSpaces) {
  ScoreFiles files;
  np::ScoreList scores;
  EXPECT_TRUE(np::consider_keep(scores, "Min Max", 250));
  EXPECT_TRUE(np::consider_keep(scores, "Ada", 100));
  np::save_scores(scores, files.high());

  EXPECT_EQ(read_file(files.high()), "Min Max 250\nAda 100\n");
  EXPECT_EQ(np::load_scores(files.high()), scores);
  EXPECT_EQ(np::render_scores(scores), "High scores\nMin Max 250\nAda 100\n");
}

TEST(Scores, SkipsInvalidLinesAndCapsExtraLinesInFileOrder) {
  ScoreFiles files;
  const std::string name40(40, 'A');
  const std::string name41(41, 'B');
  files.write(files.high(), "not-a-score\n"
                             "\n"
                             "   50\n"
                             "Ada 0\n"
                             "Ada -3\n"
                             "Bea 150 junk\n"
                             "+20\n" +
                                 name41 + " 10\n" + name40 +
                                 " 80\n"
                                 "Min Max 250\n");
  EXPECT_EQ(np::load_scores(files.high()),
            (std::vector<np::ScoreEntry>{{"Min Max", 250}, {name40, 80}}));

  std::string extra;
  for (int score = 1; score <= 11; ++score) {
    extra += "N" + std::to_string(score) + " " + std::to_string(score) + "\n";
  }
  files.write(files.high(), extra);

  const np::ScoreList scores = np::load_scores(files.high());
  ASSERT_EQ(scores.size(), 10u);
  EXPECT_EQ(scores.front(), (np::ScoreEntry{"N11", 11}));
  EXPECT_EQ(scores.back(), (np::ScoreEntry{"N2", 2}));
}

TEST(Scores, MissingFileIsEmpty) {
  ScoreFiles files;
  const np::ScoreList scores = np::load_scores(files.high());
  EXPECT_TRUE(scores.empty());
  EXPECT_EQ(np::render_scores(scores), "High scores\n");
}
