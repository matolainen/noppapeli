#include "cli.hpp"
#include "game/dice.hpp"
#include "terminal/session.hpp"

#include <iostream>
#include <random>

int main(int argc, char** argv) {
  if (np::wants_help(argc, argv)) {
    np::print_help();
    return 0;
  }
  if (argc > 1) {
    std::cerr << "Unknown argument. Use --help for build, run, and test instructions.\n";
    return 1;
  }

  auto match = np::configure_match(std::cin, std::cout);
  if (!match) {
    return 1;
  }
  std::mt19937 rng{std::random_device{}()};
  np::run_match(*match, std::cin, std::cout, [&](int count) { return np::roll_dice(rng, count); },
                "highscores.txt");
  return 0;
}
