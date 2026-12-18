#include "server/protocol.hpp"
#include "server/room.hpp"

#include <nlohmann/json.hpp>

#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

namespace {

struct Script {
  std::vector<std::vector<int>> rolls;
  int calls = 0;

  std::vector<int> operator()(int count) {
    if (calls >= static_cast<int>(rolls.size())) {
      ADD_FAILURE() << "unexpected roll";
      throw std::runtime_error("unexpected roll");
    }
    EXPECT_EQ(static_cast<int>(rolls[static_cast<std::size_t>(calls)].size()), count);
    return rolls[static_cast<std::size_t>(calls++)];
  }
};

struct Table {
  Script script;
  np::Rooms rooms;

  explicit Table(std::vector<std::vector<int>> rolls)
      : script{std::move(rolls)}, rooms([this](int count) { return script(count); }) {}
};

struct Pair {
  np::Outcome host;
  np::Outcome guest;
};

Pair seat_two(Table& table, int dice = 5, int rounds = 1) {
  Pair pair;
  pair.host = table.rooms.create("Ada", 2, dice, rounds);
  EXPECT_TRUE(pair.host.ok);
  pair.guest = table.rooms.join(pair.host.code, "Bea");
  EXPECT_TRUE(pair.guest.ok);
  return pair;
}

}  // namespace

TEST(Room, CreateAndJoinFollowJoinOrder) {
  Table table{{}};
  const Pair pair = seat_two(table);
  const auto host = table.rooms.snapshot_for(pair.host.token);
  const auto guest = table.rooms.snapshot_for(pair.guest.token);
  ASSERT_TRUE(host);
  ASSERT_TRUE(guest);
  EXPECT_EQ(host->seat, 0u);
  EXPECT_EQ(guest->seat, 1u);
  EXPECT_TRUE(host->host);
  EXPECT_FALSE(guest->host);
  ASSERT_EQ(host->players.size(), 2u);
  EXPECT_EQ(host->players[0].name, "Ada");
  EXPECT_EQ(host->players[1].name, "Bea");
  EXPECT_EQ(host->phase, "lobby");
  EXPECT_TRUE(host->can_start);
  EXPECT_FALSE(table.rooms.join(pair.host.code, "Ada").ok);
  EXPECT_FALSE(table.rooms.create(" ", 2, 5, 1).ok);
  EXPECT_FALSE(table.rooms.create("Ada", 1, 5, 1).ok);
  EXPECT_FALSE(table.rooms.create("Ada", 2, 4, 1).ok);
  EXPECT_FALSE(table.rooms.create("Ada", 2, 5, 0).ok);
}

TEST(Room, StartOnlyWhenTheRoomIsFull) {
  Table table{{{1, 1, 1, 5, 2}}};
  const auto host = table.rooms.create("Ada", 3, 5, 1);
  ASSERT_TRUE(host.ok);
  EXPECT_FALSE(table.rooms.start(host.token).ok);
  EXPECT_EQ(table.script.calls, 0);
  ASSERT_TRUE(table.rooms.join(host.code, "Bea").ok);
  EXPECT_FALSE(table.rooms.start(host.token).ok);
  const auto cam = table.rooms.join(host.code, "Cam");
  ASSERT_TRUE(cam.ok);
  EXPECT_FALSE(table.rooms.start(cam.token).ok);
  EXPECT_TRUE(table.rooms.start(host.token).ok);
  EXPECT_EQ(table.script.calls, 1);
  EXPECT_FALSE(table.rooms.join(host.code, "Dee").ok);
}

TEST(Room, ServerRollsAndOnlyTheCurrentSeatActs) {
  Table table{{{1, 1, 5, 3, 6}, {5, 5, 2, 3}}};
  const Pair pair = seat_two(table);
  ASSERT_TRUE(table.rooms.start(pair.host.token).ok);

  const auto rolled = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(rolled);
  EXPECT_EQ(rolled->phase, "awaiting_hold");
  EXPECT_EQ(rolled->last_roll, (std::vector<int>{1, 1, 5, 3, 6}));
  EXPECT_EQ(rolled->scoring_indexes, (std::vector<int>{0, 1, 2}));
  EXPECT_EQ(rolled->last_roll_points, 250);
  EXPECT_TRUE(rolled->you_may_act);
  EXPECT_FALSE(table.rooms.snapshot_for(pair.guest.token)->you_may_act);

  EXPECT_FALSE(table.rooms.hold(pair.guest.token, {0}).ok);
  EXPECT_FALSE(table.rooms.hold("someone-else", {0}).ok);
  EXPECT_EQ(table.rooms.snapshot_for(pair.host.token)->running_total, 0);
  EXPECT_EQ(table.rooms.snapshot_for(pair.host.token)->phase, "awaiting_hold");

  ASSERT_TRUE(table.rooms.hold(pair.host.token, {0}).ok);
  const auto held = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(held);
  EXPECT_EQ(held->phase, "awaiting_choice");
  EXPECT_EQ(held->running_total, 100);
  EXPECT_EQ(held->held, (std::vector<int>{1}));
  EXPECT_EQ(held->held_points, 100);
  EXPECT_EQ(held->dice_to_roll, 4);
  EXPECT_FALSE(table.rooms.choose(pair.guest.token, np::Choice::Keep).ok);
  EXPECT_EQ(table.rooms.snapshot_for(pair.host.token)->running_total, 100);

  ASSERT_TRUE(table.rooms.choose(pair.host.token, np::Choice::ThrowAgain).ok);
  const auto follow = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(follow);
  EXPECT_EQ(follow->last_roll, (std::vector<int>{5, 5, 2, 3}));
  EXPECT_EQ(follow->dice_to_roll, 4);
  EXPECT_EQ(table.script.calls, 2);
}

TEST(Room, IllegalHoldLeavesTheRollInPlace) {
  Table table{{{1, 1, 5, 3, 6}}};
  const Pair pair = seat_two(table);
  ASSERT_TRUE(table.rooms.start(pair.host.token).ok);
  EXPECT_FALSE(table.rooms.hold(pair.host.token, {3}).ok);
  EXPECT_FALSE(table.rooms.choose(pair.host.token, np::Choice::Keep).ok);
  const auto snap = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(snap);
  EXPECT_EQ(snap->phase, "awaiting_hold");
  EXPECT_EQ(snap->running_total, 0);
  EXPECT_EQ(snap->last_roll, (std::vector<int>{1, 1, 5, 3, 6}));
}

TEST(Room, KeepBanksAndRollsForTheNextSeat) {
  Table table{{{1, 1, 5, 3, 6}, {1, 5, 2, 3, 4}}};
  const Pair pair = seat_two(table);
  ASSERT_TRUE(table.rooms.start(pair.host.token).ok);
  ASSERT_TRUE(table.rooms.hold(pair.host.token, {0, 1, 2}).ok);
  ASSERT_TRUE(table.rooms.choose(pair.host.token, np::Choice::Keep).ok);
  const auto host = table.rooms.snapshot_for(pair.host.token);
  const auto guest = table.rooms.snapshot_for(pair.guest.token);
  ASSERT_TRUE(host);
  ASSERT_TRUE(guest);
  EXPECT_EQ(host->players[0].score, 250);
  EXPECT_EQ(host->turn_index, 1u);
  EXPECT_EQ(host->phase, "awaiting_hold");
  EXPECT_EQ(host->last_roll, (std::vector<int>{1, 5, 2, 3, 4}));
  EXPECT_FALSE(host->you_may_act);
  EXPECT_TRUE(guest->you_may_act);
  EXPECT_EQ(table.script.calls, 2);
}

TEST(Room, BustSubtractsTheRunningTotalDownToZero) {
  Table table{{{2, 2, 2, 2, 3}, {1, 5, 2, 3, 4}, {1, 1, 1, 5, 2}, {3}}};
  const Pair pair = seat_two(table, 5, 2);
  ASSERT_TRUE(table.rooms.start(pair.host.token).ok);
  ASSERT_TRUE(table.rooms.hold(pair.host.token, {0, 1, 2, 3}).ok);
  ASSERT_TRUE(table.rooms.choose(pair.host.token, np::Choice::Keep).ok);
  EXPECT_EQ(table.rooms.snapshot_for(pair.host.token)->players[0].score, 400);

  ASSERT_TRUE(table.rooms.hold(pair.guest.token, {0, 1}).ok);
  ASSERT_TRUE(table.rooms.choose(pair.guest.token, np::Choice::Keep).ok);
  EXPECT_EQ(table.rooms.snapshot_for(pair.guest.token)->players[1].score, 150);

  ASSERT_TRUE(table.rooms.hold(pair.host.token, {0, 1, 2, 3}).ok);
  EXPECT_EQ(table.rooms.snapshot_for(pair.host.token)->running_total, 1050);
  ASSERT_TRUE(table.rooms.disconnect(pair.guest.token).ok);
  ASSERT_TRUE(table.rooms.choose(pair.host.token, np::Choice::ThrowAgain).ok);
  const auto busted = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(busted);
  EXPECT_EQ(busted->players[0].score, 0);
  EXPECT_EQ(busted->players[1].score, 150);
  EXPECT_EQ(busted->turn_index, 1u);
  EXPECT_EQ(busted->phase, "awaiting_roll");
  EXPECT_EQ(table.script.calls, 4);
  EXPECT_NE(busted->announcement.find("1050 is subtracted"), std::string::npos);
}

TEST(Room, OpeningBustSubtractsNothing) {
  Table table{{{2, 3, 4, 4, 6}, {1, 2, 3, 4, 5}}};
  const Pair pair = seat_two(table);
  ASSERT_TRUE(table.rooms.start(pair.host.token).ok);
  const auto snap = table.rooms.snapshot_for(pair.guest.token);
  ASSERT_TRUE(snap);
  EXPECT_EQ(snap->players[0].score, 0);
  EXPECT_EQ(snap->turn_index, 1u);
  EXPECT_EQ(snap->phase, "awaiting_hold");
  EXPECT_EQ(snap->last_roll, (std::vector<int>{1, 2, 3, 4, 5}));
  EXPECT_EQ(table.script.calls, 2);
}

TEST(Room, FreshRollUsesEveryDieAgain) {
  Table table{{{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}}};
  const Pair pair = seat_two(table, 6);
  ASSERT_TRUE(table.rooms.start(pair.host.token).ok);
  ASSERT_TRUE(table.rooms.hold(pair.host.token, {0, 1, 2, 3, 4, 5}).ok);
  const auto ready = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(ready);
  EXPECT_TRUE(ready->next_roll_is_fresh);
  EXPECT_EQ(ready->dice_to_roll, 6);
  EXPECT_EQ(ready->running_total, 4000);
  ASSERT_TRUE(table.rooms.choose(pair.host.token, np::Choice::ThrowAgain).ok);
  const auto fresh = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(fresh);
  EXPECT_EQ(fresh->last_roll, (std::vector<int>{2, 2, 2, 2, 2, 2}));
  EXPECT_EQ(fresh->running_total, 4000);
  EXPECT_TRUE(fresh->set_aside.empty());
  EXPECT_EQ(table.script.calls, 2);
}

TEST(Room, ReconnectDuringHoldDoesNotRoll) {
  Table table{{{1, 1, 1, 5, 2}}};
  const Pair pair = seat_two(table);
  ASSERT_TRUE(table.rooms.start(pair.host.token).ok);
  EXPECT_EQ(table.script.calls, 1);
  ASSERT_TRUE(table.rooms.disconnect(pair.host.token).ok);
  const auto away = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(away);
  EXPECT_FALSE(away->players[0].connected);
  EXPECT_FALSE(away->you_may_act);
  ASSERT_TRUE(table.rooms.reconnect(pair.host.code, pair.host.token).ok);
  EXPECT_EQ(table.script.calls, 1);
  const auto back = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(back);
  EXPECT_EQ(back->phase, "awaiting_hold");
  EXPECT_EQ(back->last_roll, (std::vector<int>{1, 1, 1, 5, 2}));
  EXPECT_TRUE(back->players[0].connected);
  EXPECT_TRUE(back->you_may_act);
}

TEST(Room, ReconnectRollsOnlyWhenThatTurnIsWaiting) {
  Table table{{{1, 1, 5, 3, 6}, {5, 5, 2, 3, 4}}};
  const Pair pair = seat_two(table);
  ASSERT_TRUE(table.rooms.start(pair.host.token).ok);
  ASSERT_TRUE(table.rooms.disconnect(pair.guest.token).ok);
  ASSERT_TRUE(table.rooms.hold(pair.host.token, {0, 1, 2}).ok);
  ASSERT_TRUE(table.rooms.choose(pair.host.token, np::Choice::Keep).ok);
  EXPECT_EQ(table.script.calls, 1);
  const auto waiting = table.rooms.snapshot_for(pair.guest.token);
  ASSERT_TRUE(waiting);
  EXPECT_EQ(waiting->phase, "awaiting_roll");
  EXPECT_EQ(waiting->turn_index, 1u);
  EXPECT_FALSE(waiting->you_may_act);

  ASSERT_TRUE(table.rooms.reconnect(pair.host.code, pair.guest.token).ok);
  EXPECT_EQ(table.script.calls, 2);
  const auto back = table.rooms.snapshot_for(pair.guest.token);
  ASSERT_TRUE(back);
  EXPECT_EQ(back->phase, "awaiting_hold");
  EXPECT_EQ(back->last_roll, (std::vector<int>{5, 5, 2, 3, 4}));
}

TEST(Room, DisconnectBeforeStartFreesTheSeat) {
  Table table{{}};
  const Pair pair = seat_two(table);
  ASSERT_TRUE(table.rooms.disconnect(pair.guest.token).ok);
  const auto host = table.rooms.snapshot_for(pair.host.token);
  ASSERT_TRUE(host);
  EXPECT_EQ(host->seated, 1);
  EXPECT_FALSE(host->can_start);
  EXPECT_FALSE(table.rooms.reconnect(pair.host.code, pair.guest.token).ok);
  const auto again = table.rooms.join(pair.host.code, "Bea");
  EXPECT_TRUE(again.ok);
  EXPECT_TRUE(table.rooms.snapshot_for(pair.host.token)->can_start);
}

TEST(Room, SoloComputerKeepsWhenOneDieRemains) {
  Table table{{{1, 1, 5, 3, 6}, {1, 1, 1, 5, 2}}};
  const np::Outcome human = table.rooms.solo("Ada", 5, 1);
  ASSERT_TRUE(human.ok);
  const auto opened = table.rooms.snapshot_for(human.token);
  ASSERT_TRUE(opened);
  EXPECT_TRUE(opened->started);
  ASSERT_EQ(opened->players.size(), 2u);
  EXPECT_EQ(opened->players[1].name, "Computer");
  EXPECT_EQ(opened->phase, "awaiting_hold");
  EXPECT_TRUE(opened->you_may_act);

  ASSERT_TRUE(table.rooms.hold(human.token, {0, 1, 2}).ok);
  ASSERT_TRUE(table.rooms.choose(human.token, np::Choice::Keep).ok);
  EXPECT_EQ(table.script.calls, 1);
  const auto handed = table.rooms.snapshot_for(human.token);
  ASSERT_TRUE(handed);
  EXPECT_EQ(handed->players[0].score, 250);
  EXPECT_EQ(handed->turn_index, 1u);
  EXPECT_EQ(handed->phase, "awaiting_roll");
  EXPECT_FALSE(handed->you_may_act);
  EXPECT_TRUE(table.rooms.computer_pending(human.code));

  for (int step = 0; step < 6 && table.rooms.computer_pending(human.code); ++step) {
    ASSERT_TRUE(table.rooms.advance_computer(human.code).ok);
  }
  EXPECT_FALSE(table.rooms.computer_pending(human.code));
  const auto done = table.rooms.snapshot_for(human.token);
  ASSERT_TRUE(done);
  EXPECT_EQ(done->phase, "finished");
  EXPECT_EQ(done->players[0].score, 250);
  EXPECT_EQ(done->players[1].score, 1050);
  EXPECT_EQ(done->winners, (std::vector<std::size_t>{1}));
  EXPECT_EQ(table.script.calls, 2);
}

TEST(Room, SoloComputerThrowsAgainUntilItBusts) {
  Table table{{{1, 1, 5, 3, 6}, {1, 5, 2, 3, 4}, {2, 2, 2}, {2, 3, 4, 6, 6}}};
  const np::Outcome human = table.rooms.solo("Ada", 5, 1);
  ASSERT_TRUE(human.ok);
  ASSERT_TRUE(table.rooms.hold(human.token, {0, 1, 2}).ok);
  ASSERT_TRUE(table.rooms.choose(human.token, np::Choice::Keep).ok);

  for (int step = 0; step < 12 && table.rooms.computer_pending(human.code); ++step) {
    ASSERT_TRUE(table.rooms.advance_computer(human.code).ok);
  }
  const auto done = table.rooms.snapshot_for(human.token);
  ASSERT_TRUE(done);
  EXPECT_EQ(done->phase, "finished");
  EXPECT_EQ(done->players[0].score, 250);
  EXPECT_EQ(done->players[1].score, 0);
  EXPECT_NE(done->announcement.find("350 is subtracted"), std::string::npos);
  EXPECT_EQ(table.script.calls, 4);
}

TEST(Protocol, ReadsCommandsAndWritesThePublicSnapshot) {
  const auto hold = np::parse_command(R"({"type":"hold","token":"abc","indexes":[0,2]})");
  ASSERT_TRUE(hold);
  EXPECT_EQ(hold->type, np::CommandType::Hold);
  EXPECT_EQ(hold->token, "abc");
  EXPECT_EQ(hold->indexes, (std::vector<int>{0, 2}));

  const auto choose = np::parse_command(R"({"type":"choose","token":"abc","choice":"throw"})");
  ASSERT_TRUE(choose);
  EXPECT_EQ(choose->choice, np::Choice::ThrowAgain);
  EXPECT_FALSE(np::parse_command("{"));
  EXPECT_FALSE(np::parse_command(R"({"type":"choose","token":"abc","choice":"maybe"})"));

  const auto solo = np::parse_command(R"({"type":"solo","name":"Ada","dice":6,"rounds":3})");
  ASSERT_TRUE(solo);
  EXPECT_EQ(solo->type, np::CommandType::Solo);
  EXPECT_EQ(solo->dice_count, 6);

  const auto created = np::parse_command(R"({"type":"create","name":"Ada","players":2,"dice":6,"rounds":3})");
  ASSERT_TRUE(created);
  EXPECT_EQ(created->player_count, 2);
  EXPECT_EQ(created->dice_count, 6);
  EXPECT_EQ(created->round_count, 3);

  np::Snapshot snap;
  snap.started = true;
  snap.phase = "awaiting_hold";
  snap.you_may_act = true;
  snap.scoring_indexes = {0, 1};
  snap.running_total = 100;
  snap.winners = {0, 1};
  const auto text = np::outcome_json(np::Outcome{true, "", "abc", "ROOM"}, snap);
  const auto body = nlohmann::json::parse(text);
  EXPECT_TRUE(body["ok"].get<bool>());
  EXPECT_EQ(body["token"], "abc");
  EXPECT_TRUE(body["state"]["youMayAct"].get<bool>());
  EXPECT_EQ(body["state"]["phase"], "awaiting_hold");
  EXPECT_EQ(body["state"]["scoringIndexes"], std::vector<int>({0, 1}));
  EXPECT_EQ(body["state"]["runningTotal"], 100);
  EXPECT_EQ(body["state"]["winners"], std::vector<std::size_t>({0, 1}));
}
