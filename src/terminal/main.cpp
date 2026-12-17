#include "game/dice.hpp"
#include "terminal/session.hpp"

#include <iostream>
#include <random>

int main() {
  auto match = np::configure_match(std::cin, std::cout);
  if (!match) {
    return 1;
  }
  std::mt19937 rng{std::random_device{}()};
  np::run_match(*match, std::cin, std::cout, [&](int count) { return np::roll_dice(rng, count); },
                "highscores.txt");
  return 0;
}
