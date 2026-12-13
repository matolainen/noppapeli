#pragma once

#include "game/match.hpp"

#include <functional>
#include <iosfwd>
#include <optional>
#include <vector>

namespace np {

using Roller = std::function<std::vector<int>(int count)>;

// Asks for the mode, names, dice count, and rounds. Returns nullopt on end of input.
std::optional<Match> configure_match(std::istream& in, std::ostream& out);

// Plays until the match finishes or input ends during a human choice.
void run_match(Match& match, std::istream& in, std::ostream& out, const Roller& roller);

}  // namespace np
