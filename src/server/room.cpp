#include "server/room.hpp"

#include "computer/policy.hpp"
#include "game/scoring.hpp"

#include <algorithm>
#include <cctype>
#include <random>
#include <stdexcept>
#include <string_view>

namespace np {
namespace {

std::string trim_copy(std::string_view text) {
  const auto begin = text.find_first_not_of(" \t\r\n");
  if (begin == std::string_view::npos) {
    return {};
  }
  const auto end = text.find_last_not_of(" \t\r\n");
  return std::string(text.substr(begin, end - begin + 1));
}

std::string upper_copy(std::string text) {
  for (char& ch : text) {
    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  }
  return text;
}

std::optional<std::string> clean_name(std::string_view text) {
  std::string name = trim_copy(text);
  if (name.empty() || name.size() > 40) {
    return std::nullopt;
  }
  return name;
}

std::string phase_name(Phase phase) {
  switch (phase) {
    case Phase::AwaitingRoll:
      return "awaiting_roll";
    case Phase::AwaitingHold:
      return "awaiting_hold";
    case Phase::AwaitingChoice:
      return "awaiting_choice";
    case Phase::Finished:
      return "finished";
  }
  return "finished";
}

}  // namespace

Rooms::Rooms(Roller roller) : roller_(std::move(roller)) {
  if (!roller_) {
    throw std::invalid_argument("roller");
  }
}

Outcome Rooms::fail(std::string error) const {
  Outcome outcome;
  outcome.error = std::move(error);
  return outcome;
}

std::string Rooms::make_code() {
  static constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  std::random_device device;
  std::mt19937 rng(device());
  std::uniform_int_distribution<int> pick(0, static_cast<int>(sizeof(alphabet) - 2));
  for (int attempt = 0; attempt < 32; ++attempt) {
    std::string code;
    code.reserve(4);
    for (int i = 0; i < 4; ++i) {
      code.push_back(alphabet[pick(rng)]);
    }
    if (find_code(code) == nullptr) {
      return code;
    }
  }
  return {};
}

std::string Rooms::make_token() {
  static constexpr char hex[] = "0123456789abcdef";
  std::random_device device;
  std::mt19937 rng(device());
  std::uniform_int_distribution<int> pick(0, 15);
  std::string token;
  token.reserve(32);
  for (int i = 0; i < 32; ++i) {
    token.push_back(hex[pick(rng)]);
  }
  return token;
}

Rooms::Found Rooms::find_token(const std::string& token) {
  if (token.empty()) {
    return {};
  }
  for (Room& room : rooms_) {
    for (std::size_t i = 0; i < room.seats.size(); ++i) {
      if (room.seats[i].token == token) {
        return Found{&room, i};
      }
    }
  }
  return {};
}

Rooms::Found Rooms::find_token(const std::string& token) const {
  if (token.empty()) {
    return {};
  }
  for (const Room& room : rooms_) {
    for (std::size_t i = 0; i < room.seats.size(); ++i) {
      if (room.seats[i].token == token) {
        return Found{const_cast<Room*>(&room), i};
      }
    }
  }
  return {};
}

Rooms::Room* Rooms::find_code(const std::string& code) {
  const auto found = std::find_if(rooms_.begin(), rooms_.end(),
                                  [&](const Room& room) { return room.code == code; });
  if (found == rooms_.end()) {
    return nullptr;
  }
  return &*found;
}

const Rooms::Room* Rooms::find_code(const std::string& code) const {
  const auto found = std::find_if(rooms_.begin(), rooms_.end(),
                                  [&](const Room& room) { return room.code == code; });
  if (found == rooms_.end()) {
    return nullptr;
  }
  return &*found;
}

bool Rooms::computer_turn(const Room& room) const {
  if (!room.started || room.match.phase == Phase::Finished) {
    return false;
  }
  const std::size_t turn = room.match.turn_index;
  return turn < room.match.players.size() && room.match.players[turn].computer;
}

void Rooms::roll_ready(Room& room) {
  while (room.match.phase == Phase::AwaitingRoll) {
    if (computer_turn(room)) {
      return;
    }
    if (room.match.turn_index >= room.seats.size() || !room.seats[room.match.turn_index].connected) {
      return;
    }
    const std::vector<int> dice = roller_(room.match.dice_to_roll);
    if (roll(room.match, dice) != ApplyResult::Ok) {
      throw std::logic_error("roll was rejected");
    }
  }
}

Outcome Rooms::seat_error(const Found& found, Phase required) const {
  if (found.room == nullptr) {
    return fail("That seat is not in the room.");
  }
  if (!found.room->started) {
    return fail("The game has not started.");
  }
  if (found.index < found.room->match.players.size() && found.room->match.players[found.index].computer) {
    return fail("The computer plays this turn.");
  }
  if (found.index != found.room->match.turn_index) {
    return fail("It is not your turn.");
  }
  if (!found.room->seats[found.index].connected) {
    return fail("You cannot do that now.");
  }
  if (found.room->match.phase != required) {
    return fail("You cannot do that now.");
  }
  return Outcome{};
}

Snapshot Rooms::snapshot_of(const Room& room, std::size_t index) const {
  Snapshot snap;
  snap.room_code = room.code;
  snap.seat = index;
  snap.host = room.seats[index].token == room.host_token;
  snap.player_count = room.player_count;
  snap.seated = static_cast<int>(room.seats.size());
  snap.can_start = !room.started && snap.seated == room.player_count;
  snap.started = room.started;
  snap.dice_count = room.dice_count;
  snap.round_count = room.round_count;
  snap.phase = "lobby";
  if (!room.started) {
    snap.players.reserve(room.seats.size());
    for (const Seat& seat : room.seats) {
      snap.players.push_back(SeatView{seat.name, 0, seat.connected});
    }
    return snap;
  }

  const Match& match = room.match;
  snap.phase = phase_name(match.phase);
  snap.round = match.round;
  snap.round_count = match.round_count;
  snap.dice_count = match.dice_count;
  snap.turn_index = match.turn_index;
  snap.running_total = match.running_total;
  snap.last_roll = match.last_roll;
  snap.last_roll_points = match.last_roll_points;
  snap.held = match.held;
  snap.held_points = match.held_points;
  snap.set_aside = match.set_aside;
  snap.dice_to_roll = match.dice_to_roll;
  snap.next_roll_is_fresh = match.next_roll_replaces_set_aside;
  snap.announcement = match.announcement;
  if (match.phase == Phase::AwaitingHold) {
    snap.scoring_indexes = scoring_die_indexes(match.last_roll);
  }
  if (match.phase == Phase::Finished) {
    snap.winners = winner_indexes(match);
  }
  const bool your_turn = index == match.turn_index && index < room.seats.size() &&
                         room.seats[index].connected;
  snap.you_may_act = your_turn && (match.phase == Phase::AwaitingHold || match.phase == Phase::AwaitingChoice);
  snap.players.reserve(match.players.size());
  for (std::size_t i = 0; i < match.players.size(); ++i) {
    const bool connected = i < room.seats.size() && room.seats[i].connected;
    snap.players.push_back(SeatView{match.players[i].name, match.players[i].score, connected});
  }
  return snap;
}

Outcome Rooms::checked_setup(const std::string& name, int dice_count, int round_count,
                             std::string& cleaned) const {
  const auto parsed = clean_name(name);
  if (!parsed) {
    return fail("Enter a name.");
  }
  if (dice_count < 5 || dice_count > 10) {
    return fail("Enter a whole number of dice from 5 to 10.");
  }
  if (round_count < 1 || round_count > 1000) {
    return fail("Enter a whole number of rounds from 1 to 1000.");
  }
  cleaned = *parsed;
  Outcome outcome;
  outcome.ok = true;
  return outcome;
}

Outcome Rooms::create(const std::string& name, int player_count, int dice_count, int round_count) {
  std::string cleaned;
  if (const Outcome setup = checked_setup(name, dice_count, round_count, cleaned); !setup.ok) {
    return setup;
  }
  if (player_count < 2 || player_count > 20) {
    return fail("Enter a whole number of players from 2 to 20.");
  }

  const std::string code = make_code();
  if (code.empty()) {
    return fail("Could not create a room.");
  }

  Room room;
  room.code = code;
  room.player_count = player_count;
  room.dice_count = dice_count;
  room.round_count = round_count;
  Seat host;
  host.name = cleaned;
  host.token = make_token();
  room.host_token = host.token;
  room.seats.push_back(std::move(host));
  const std::string token = room.seats.front().token;
  rooms_.push_back(std::move(room));

  Outcome outcome;
  outcome.ok = true;
  outcome.token = token;
  outcome.code = code;
  return outcome;
}

Outcome Rooms::solo(const std::string& name, int dice_count, int round_count) {
  std::string cleaned;
  if (const Outcome setup = checked_setup(name, dice_count, round_count, cleaned); !setup.ok) {
    return setup;
  }
  const std::string code = make_code();
  if (code.empty()) {
    return fail("Could not create a room.");
  }

  Room room;
  room.code = code;
  room.player_count = 2;
  room.dice_count = dice_count;
  room.round_count = round_count;
  Seat human;
  human.name = cleaned;
  human.token = make_token();
  Seat computer_seat;
  computer_seat.name = "Computer";
  computer_seat.token = make_token();
  room.host_token = human.token;
  const std::string token = human.token;
  room.seats.push_back(std::move(human));
  room.seats.push_back(std::move(computer_seat));
  room.match = start_match(MatchConfig{
      dice_count, round_count, {Player{cleaned, 0, false}, Player{"Computer", 0, true}}});
  room.started = true;
  roll_ready(room);
  rooms_.push_back(std::move(room));

  Outcome outcome;
  outcome.ok = true;
  outcome.token = token;
  outcome.code = code;
  return outcome;
}

Outcome Rooms::join(const std::string& code, const std::string& name) {
  const auto cleaned = clean_name(name);
  if (!cleaned) {
    return fail("Enter a name.");
  }
  Room* room = find_code(upper_copy(trim_copy(code)));
  if (room == nullptr) {
    return fail("No room with that code.");
  }
  if (room->started) {
    return fail("The game has already started.");
  }
  if (static_cast<int>(room->seats.size()) >= room->player_count) {
    return fail("The room is full.");
  }
  if (std::any_of(room->seats.begin(), room->seats.end(),
                  [&](const Seat& seat) { return seat.name == *cleaned; })) {
    return fail("That name is already in the room.");
  }

  Seat seat;
  seat.name = *cleaned;
  seat.token = make_token();
  room->seats.push_back(std::move(seat));

  Outcome outcome;
  outcome.ok = true;
  outcome.token = room->seats.back().token;
  outcome.code = room->code;
  return outcome;
}

Outcome Rooms::reconnect(const std::string& code, const std::string& token) {
  const Found found = find_token(token);
  if (found.room == nullptr || found.room->code != upper_copy(trim_copy(code))) {
    return fail("That seat is not in the room.");
  }
  found.room->seats[found.index].connected = true;
  if (found.room->started && found.index == found.room->match.turn_index &&
      found.room->match.phase == Phase::AwaitingRoll) {
    roll_ready(*found.room);
  }
  Outcome outcome;
  outcome.ok = true;
  outcome.token = token;
  outcome.code = found.room->code;
  return outcome;
}

Outcome Rooms::disconnect(const std::string& token) {
  const Found found = find_token(token);
  if (found.room == nullptr) {
    return fail("That seat is not in the room.");
  }
  if (!found.room->started) {
    const std::string code = found.room->code;
    const bool was_host = found.room->seats[found.index].token == found.room->host_token;
    found.room->seats.erase(found.room->seats.begin() + static_cast<std::ptrdiff_t>(found.index));
    if (found.room->seats.empty()) {
      rooms_.erase(std::remove_if(rooms_.begin(), rooms_.end(),
                                  [&](const Room& room) { return room.code == code; }),
                   rooms_.end());
    } else if (was_host) {
      found.room->host_token = found.room->seats.front().token;
    }
    Outcome outcome;
    outcome.ok = true;
    outcome.code = code;
    return outcome;
  }

  found.room->seats[found.index].connected = false;
  Outcome outcome;
  outcome.ok = true;
  outcome.code = found.room->code;
  return outcome;
}

Outcome Rooms::start(const std::string& token) {
  const Found found = find_token(token);
  if (found.room == nullptr) {
    return fail("That seat is not in the room.");
  }
  if (found.room->host_token != token) {
    return fail("Only the host can start.");
  }
  if (found.room->started) {
    return fail("The game has already started.");
  }
  if (static_cast<int>(found.room->seats.size()) != found.room->player_count) {
    return fail("The room is not full.");
  }

  std::vector<Player> players;
  players.reserve(found.room->seats.size());
  for (const Seat& seat : found.room->seats) {
    players.push_back(Player{seat.name, 0, false});
  }
  found.room->match =
      start_match(MatchConfig{found.room->dice_count, found.room->round_count, std::move(players)});
  found.room->started = true;
  roll_ready(*found.room);

  Outcome outcome;
  outcome.ok = true;
  outcome.code = found.room->code;
  return outcome;
}

Outcome Rooms::hold(const std::string& token, const std::vector<int>& indexes) {
  const Found found = find_token(token);
  if (const Outcome error = seat_error(found, Phase::AwaitingHold); !error.error.empty()) {
    return error;
  }
  if (np::hold(found.room->match, indexes) != ApplyResult::Ok) {
    return fail("Every die you keep has to be part of the score.");
  }
  Outcome outcome;
  outcome.ok = true;
  outcome.code = found.room->code;
  return outcome;
}

Outcome Rooms::choose(const std::string& token, Choice choice) {
  const Found found = find_token(token);
  if (const Outcome error = seat_error(found, Phase::AwaitingChoice); !error.error.empty()) {
    return error;
  }
  if (np::choose(found.room->match, choice) != ApplyResult::Ok) {
    return fail("You cannot do that now.");
  }
  roll_ready(*found.room);
  Outcome outcome;
  outcome.ok = true;
  outcome.code = found.room->code;
  return outcome;
}

bool Rooms::computer_pending(const std::string& code) const {
  const Room* room = find_code(code);
  return room != nullptr && computer_turn(*room);
}

bool Rooms::human_roll_waiting(const std::string& code) const {
  const Room* room = find_code(code);
  if (room == nullptr || !room->started || room->match.phase != Phase::AwaitingRoll ||
      computer_turn(*room)) {
    return false;
  }
  const std::size_t turn = room->match.turn_index;
  return turn < room->seats.size() && room->seats[turn].connected;
}

Outcome Rooms::advance_computer(const std::string& code) {
  Room* room = find_code(upper_copy(code));
  if (room == nullptr || !computer_turn(*room)) {
    return fail("The computer is not playing.");
  }

  if (room->match.phase == Phase::AwaitingRoll) {
    const std::vector<int> dice = roller_(room->match.dice_to_roll);
    if (roll(room->match, dice) != ApplyResult::Ok) {
      throw std::logic_error("computer roll was rejected");
    }
  } else if (room->match.phase == Phase::AwaitingHold) {
    if (np::hold(room->match, computer_hold(room->match.last_roll)) != ApplyResult::Ok) {
      throw std::logic_error("computer hold was rejected");
    }
  } else if (room->match.phase == Phase::AwaitingChoice) {
    if (np::choose(room->match, computer_choose(room->match.dice_to_roll)) != ApplyResult::Ok) {
      throw std::logic_error("computer choice was rejected");
    }
  } else {
    return fail("The computer is not playing.");
  }

  Outcome outcome;
  outcome.ok = true;
  outcome.code = room->code;
  return outcome;
}

Outcome Rooms::roll_humans(const std::string& code) {
  Room* room = find_code(upper_copy(code));
  if (room == nullptr || !room->started) {
    return fail("No room with that code.");
  }
  roll_ready(*room);
  Outcome outcome;
  outcome.ok = true;
  outcome.code = room->code;
  return outcome;
}

std::optional<Snapshot> Rooms::snapshot_for(const std::string& token) const {
  const Found found = find_token(token);
  if (found.room == nullptr) {
    return std::nullopt;
  }
  return snapshot_of(*found.room, found.index);
}

std::vector<AddressedSnapshot> Rooms::snapshots_for(const std::string& code) const {
  const Room* room = find_code(upper_copy(code));
  if (room == nullptr) {
    return {};
  }
  std::vector<AddressedSnapshot> snapshots;
  snapshots.reserve(room->seats.size());
  for (std::size_t i = 0; i < room->seats.size(); ++i) {
    snapshots.push_back(AddressedSnapshot{room->seats[i].token, snapshot_of(*room, i)});
  }
  return snapshots;
}

}  // namespace np
