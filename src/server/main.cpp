#include "cli.hpp"
#include "game/dice.hpp"
#include "server/protocol.hpp"
#include "server/room.hpp"

#include <httplib.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Client {
  httplib::ws::WebSocket* socket = nullptr;
  std::string token;
};

std::filesystem::path web_root(int argc, char** argv) {
  if (argc >= 3) {
    return argv[2];
  }
  return std::filesystem::current_path() / "www";
}

int listen_port(int argc, char** argv) {
  if (argc < 2) {
    return 8080;
  }
  try {
    const int port = std::stoi(argv[1]);
    if (port > 0 && port <= 65535) {
      return port;
    }
  } catch (const std::exception&) {
  }
  return -1;
}

}  // namespace

int main(int argc, char** argv) {
  if (np::wants_help(argc, argv)) {
    np::print_help();
    return 0;
  }
  const int port = listen_port(argc, argv);
  if (port < 0) {
    std::cerr << "Usage: noppapeli_server [port] [www directory]\n";
    std::cerr << "Use --help for build, run, and test instructions.\n";
    return 1;
  }
  const std::filesystem::path www = web_root(argc, argv);
  if (!std::filesystem::is_regular_file(www / "index.html")) {
    std::cerr << "Missing " << (www / "index.html") << "\n";
    return 1;
  }

  std::mutex mu;
  std::mt19937 rng{std::random_device{}()};
  np::Rooms rooms([&rng](int count) { return np::roll_dice(rng, count); });
  std::vector<std::shared_ptr<Client>> clients;

  auto broadcast = [&](const std::string& code) {
    for (const np::AddressedSnapshot& addressed : rooms.snapshots_for(code)) {
      np::Outcome notice;
      notice.ok = true;
      notice.code = code;
      const std::string message = np::outcome_json(notice, addressed.snapshot);
      for (const std::shared_ptr<Client>& client : clients) {
        if (client->socket != nullptr && client->token == addressed.token) {
          client->socket->send(message);
        }
      }
    }
  };

  httplib::Server server;
  // SO_REUSEPORT would let a second server share this port and answer at random.
  server.set_socket_options([](socket_t sock) {
    httplib::set_socket_opt(sock, SOL_SOCKET, SO_REUSEADDR, 1);
  });
  if (!server.set_mount_point("/", www.string())) {
    std::cerr << "Could not serve " << www << "\n";
    return 1;
  }

  server.WebSocket("/ws", [&](const httplib::Request&, httplib::ws::WebSocket& ws) {
    auto client = std::make_shared<Client>();
    client->socket = &ws;
    {
      std::lock_guard<std::mutex> lock(mu);
      clients.push_back(client);
    }

    auto play_computer = [&](std::unique_lock<std::mutex>& lock, const std::string& code) {
      auto pause = [&] {
        lock.unlock();
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        lock.lock();
      };
      for (int step = 0; step < 40 && rooms.computer_pending(code); ++step) {
        pause();
        if (!rooms.computer_pending(code)) {
          break;
        }
        rooms.advance_computer(code);
        broadcast(code);
      }
      if (rooms.human_roll_waiting(code)) {
        pause();
        rooms.roll_humans(code);
        broadcast(code);
      }
    };

    std::string message;
    while (ws.read(message)) {
      std::unique_lock<std::mutex> lock(mu);
      const std::optional<np::Command> command = np::parse_command(message);
      if (!command) {
        np::Outcome rejected;
        rejected.error = "The message could not be read.";
        ws.send(np::outcome_json(rejected, std::nullopt));
        continue;
      }

      np::Outcome outcome;
      switch (command->type) {
        case np::CommandType::Create:
          outcome = rooms.create(command->name, command->player_count, command->dice_count,
                                 command->round_count);
          break;
        case np::CommandType::Solo:
          outcome = rooms.solo(command->name, command->dice_count, command->round_count);
          break;
        case np::CommandType::Join:
          outcome = rooms.join(command->code, command->name);
          break;
        case np::CommandType::Reconnect:
          outcome = rooms.reconnect(command->code, command->token);
          break;
        case np::CommandType::Start:
          outcome = rooms.start(command->token);
          break;
        case np::CommandType::Hold:
          outcome = rooms.hold(command->token, command->indexes);
          break;
        case np::CommandType::Choose:
          outcome = rooms.choose(command->token, command->choice);
          break;
      }

      if (outcome.ok && !outcome.token.empty()) {
        for (const std::shared_ptr<Client>& other : clients) {
          if (other.get() != client.get() && other->token == outcome.token) {
            other->token.clear();
          }
        }
        client->token = outcome.token;
      } else if (outcome.ok && outcome.token.empty() && !command->token.empty()) {
        outcome.token = command->token;
      }

      std::optional<np::Snapshot> snapshot;
      const std::string seat_token = !outcome.token.empty() ? outcome.token : command->token;
      if (!seat_token.empty()) {
        snapshot = rooms.snapshot_for(seat_token);
      }
      if (outcome.ok && snapshot && snapshot->room_code != outcome.code && !outcome.code.empty()) {
        snapshot.reset();
      }
      ws.send(np::outcome_json(outcome, snapshot));
      if (outcome.ok && !outcome.code.empty()) {
        broadcast(outcome.code);
        play_computer(lock, outcome.code);
      }
    }

    std::string token;
    {
      std::lock_guard<std::mutex> lock(mu);
      client->socket = nullptr;
      bool owned_elsewhere = false;
      for (const std::shared_ptr<Client>& other : clients) {
        if (other.get() != client.get() && !client->token.empty() && other->token == client->token) {
          owned_elsewhere = true;
        }
      }
      token = client->token;
      clients.erase(std::remove_if(clients.begin(), clients.end(),
                                  [&](const std::shared_ptr<Client>& other) {
                                    return other.get() == client.get();
                                  }),
                    clients.end());
      if (!owned_elsewhere && !token.empty()) {
        const np::Outcome dropped = rooms.disconnect(token);
        if (dropped.ok) {
          broadcast(dropped.code);
        }
      }
    }
  });

  std::cout << "Noppapeli at http://127.0.0.1:" << port << std::endl;
  if (!server.listen("127.0.0.1", port)) {
    std::cerr << "Could not listen on port " << port << "\n";
    return 1;
  }
  return 0;
}
