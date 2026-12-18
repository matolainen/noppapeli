#include "server/protocol.hpp"

#include <nlohmann/json.hpp>

namespace np {
namespace {

std::optional<std::string> take_string(const nlohmann::json& body, const char* key) {
  if (!body.contains(key) || !body.at(key).is_string()) {
    return std::nullopt;
  }
  return body.at(key).get<std::string>();
}

std::optional<int> take_int(const nlohmann::json& body, const char* key) {
  if (!body.contains(key) || !body.at(key).is_number_integer()) {
    return std::nullopt;
  }
  const auto value = body.at(key).get<long long>();
  if (value < 0 || value > 100000) {
    return std::nullopt;
  }
  return static_cast<int>(value);
}

nlohmann::json snapshot_body(const Snapshot& snap) {
  nlohmann::json players = nlohmann::json::array();
  for (const SeatView& seat : snap.players) {
    players.push_back({
        {"name", seat.name},
        {"score", seat.score},
        {"connected", seat.connected},
    });
  }
  return {
      {"roomCode", snap.room_code},
      {"seat", snap.seat},
      {"host", snap.host},
      {"playerCount", snap.player_count},
      {"seated", snap.seated},
      {"canStart", snap.can_start},
      {"started", snap.started},
      {"phase", snap.phase},
      {"round", snap.round},
      {"roundCount", snap.round_count},
      {"diceCount", snap.dice_count},
      {"turnIndex", snap.turn_index},
      {"runningTotal", snap.running_total},
      {"lastRollPoints", snap.last_roll_points},
      {"heldPoints", snap.held_points},
      {"diceToRoll", snap.dice_to_roll},
      {"nextRollIsFresh", snap.next_roll_is_fresh},
      {"announcement", snap.announcement},
      {"youMayAct", snap.you_may_act},
      {"lastRoll", snap.last_roll},
      {"scoringIndexes", snap.scoring_indexes},
      {"setAside", snap.set_aside},
      {"held", snap.held},
      {"players", std::move(players)},
      {"winners", snap.winners},
  };
}

}  // namespace

std::optional<Command> parse_command(std::string_view text) {
  nlohmann::json body;
  try {
    body = nlohmann::json::parse(text.begin(), text.end());
  } catch (const nlohmann::json::exception&) {
    return std::nullopt;
  }
  if (!body.is_object()) {
    return std::nullopt;
  }
  const auto type = take_string(body, "type");
  if (!type) {
    return std::nullopt;
  }

  Command command;
  if (*type == "create") {
    command.type = CommandType::Create;
    const auto name = take_string(body, "name");
    const auto players = take_int(body, "players");
    const auto dice = take_int(body, "dice");
    const auto rounds = take_int(body, "rounds");
    if (!name || !players || !dice || !rounds) {
      return std::nullopt;
    }
    command.name = *name;
    command.player_count = *players;
    command.dice_count = *dice;
    command.round_count = *rounds;
    return command;
  }
  if (*type == "solo") {
    command.type = CommandType::Solo;
    const auto name = take_string(body, "name");
    const auto dice = take_int(body, "dice");
    const auto rounds = take_int(body, "rounds");
    if (!name || !dice || !rounds) {
      return std::nullopt;
    }
    command.name = *name;
    command.dice_count = *dice;
    command.round_count = *rounds;
    return command;
  }
  if (*type == "join") {
    command.type = CommandType::Join;
    const auto name = take_string(body, "name");
    const auto code = take_string(body, "code");
    if (!name || !code) {
      return std::nullopt;
    }
    command.name = *name;
    command.code = *code;
    return command;
  }
  if (*type == "reconnect") {
    command.type = CommandType::Reconnect;
    const auto code = take_string(body, "code");
    const auto token = take_string(body, "token");
    if (!code || !token) {
      return std::nullopt;
    }
    command.code = *code;
    command.token = *token;
    return command;
  }
  if (*type == "start") {
    command.type = CommandType::Start;
    const auto token = take_string(body, "token");
    if (!token) {
      return std::nullopt;
    }
    command.token = *token;
    return command;
  }
  if (*type == "hold") {
    command.type = CommandType::Hold;
    const auto token = take_string(body, "token");
    if (!token || !body.contains("indexes") || !body.at("indexes").is_array()) {
      return std::nullopt;
    }
    command.token = *token;
    for (const auto& index : body.at("indexes")) {
      if (!index.is_number_integer()) {
        return std::nullopt;
      }
      const auto value = index.get<long long>();
      if (value < 0 || value > 100) {
        return std::nullopt;
      }
      command.indexes.push_back(static_cast<int>(value));
    }
    return command;
  }
  if (*type == "choose") {
    command.type = CommandType::Choose;
    const auto token = take_string(body, "token");
    const auto choice = take_string(body, "choice");
    if (!token || !choice) {
      return std::nullopt;
    }
    command.token = *token;
    if (*choice == "keep") {
      command.choice = Choice::Keep;
    } else if (*choice == "throw") {
      command.choice = Choice::ThrowAgain;
    } else {
      return std::nullopt;
    }
    return command;
  }
  return std::nullopt;
}

std::string outcome_json(const Outcome& outcome, const std::optional<Snapshot>& snapshot) {
  nlohmann::json body;
  body["ok"] = outcome.ok;
  if (!outcome.ok) {
    body["error"] = outcome.error;
  }
  if (!outcome.token.empty()) {
    body["token"] = outcome.token;
  }
  if (!outcome.code.empty()) {
    body["code"] = outcome.code;
  }
  if (snapshot) {
    body["state"] = snapshot_body(*snapshot);
  }
  return body.dump();
}

}  // namespace np
