#pragma once

#include "server/room.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace np {

enum class CommandType { Create, Solo, Join, Reconnect, Start, Hold, Choose };

struct Command {
  CommandType type = CommandType::Create;
  std::string name;
  std::string code;
  std::string token;
  int player_count = 0;
  int dice_count = 0;
  int round_count = 0;
  std::vector<int> indexes;
  Choice choice = Choice::Keep;
};

std::optional<Command> parse_command(std::string_view text);

std::string outcome_json(const Outcome& outcome, const std::optional<Snapshot>& snapshot);

}  // namespace np
