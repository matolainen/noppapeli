#pragma once

#include "game/match.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace np {

using Roller = std::function<std::vector<int>(int count)>;

struct SeatView {
  std::string name;
  int score = 0;
  bool connected = true;
};

struct Snapshot {
  std::string room_code;
  std::size_t seat = 0;
  bool host = false;
  int player_count = 0;
  int seated = 0;
  bool can_start = false;
  bool started = false;
  std::string phase;
  int round = 1;
  int round_count = 1;
  int dice_count = 5;
  std::size_t turn_index = 0;
  int running_total = 0;
  int last_roll_points = 0;
  int held_points = 0;
  int dice_to_roll = 0;
  bool next_roll_is_fresh = false;
  std::string announcement;
  bool you_may_act = false;
  std::vector<int> last_roll;
  std::vector<int> scoring_indexes;
  std::vector<int> set_aside;
  std::vector<int> held;
  std::vector<SeatView> players;
  std::vector<std::size_t> winners;
};

struct Outcome {
  bool ok = false;
  std::string error;
  std::string token;
  std::string code;
};

struct AddressedSnapshot {
  std::string token;
  Snapshot snapshot;
};

class Rooms {
 public:
  explicit Rooms(Roller roller);

  Outcome create(const std::string& name, int player_count, int dice_count, int round_count);
  Outcome solo(const std::string& name, int dice_count, int round_count);
  Outcome join(const std::string& code, const std::string& name);
  Outcome reconnect(const std::string& code, const std::string& token);
  Outcome disconnect(const std::string& token);
  Outcome start(const std::string& token);
  Outcome hold(const std::string& token, const std::vector<int>& indexes);
  Outcome choose(const std::string& token, Choice choice);
  bool computer_pending(const std::string& code) const;
  bool human_roll_waiting(const std::string& code) const;
  Outcome advance_computer(const std::string& code);
  Outcome roll_humans(const std::string& code);

  std::optional<Snapshot> snapshot_for(const std::string& token) const;
  std::vector<AddressedSnapshot> snapshots_for(const std::string& code) const;

 private:
  struct Seat {
    std::string name;
    std::string token;
    bool connected = true;
  };

  struct Room {
    std::string code;
    int player_count = 2;
    int dice_count = 5;
    int round_count = 1;
    std::string host_token;
    std::vector<Seat> seats;
    bool started = false;
    Match match;
  };

  struct Found {
    Room* room = nullptr;
    std::size_t index = 0;
  };

  Roller roller_;
  std::vector<Room> rooms_;

  Found find_token(const std::string& token);
  Found find_token(const std::string& token) const;
  Room* find_code(const std::string& code);
  const Room* find_code(const std::string& code) const;
  Snapshot snapshot_of(const Room& room, std::size_t index) const;
  Outcome fail(std::string error) const;
  std::string make_code();
  std::string make_token();
  bool computer_turn(const Room& room) const;
  void roll_ready(Room& room);
  Outcome seat_error(const Found& found, Phase required) const;
  Outcome checked_setup(const std::string& name, int dice_count, int round_count, std::string& cleaned) const;
};

}  // namespace np
