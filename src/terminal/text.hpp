#pragma once

#include "game/match.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace np {

std::string render(const Match& match);

std::optional<Choice> parse_choice(std::string_view line);
std::optional<std::vector<int>> parse_die_indexes(std::string_view line, int count);
std::optional<int> parse_mode(std::string_view line);
std::optional<int> parse_bounded_int(std::string_view line, int lo, int hi);
std::optional<std::string> parse_name(std::string_view line);

}  // namespace np
