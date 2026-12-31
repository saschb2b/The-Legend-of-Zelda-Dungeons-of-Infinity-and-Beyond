// Thirty native guest endpoints for the two rendered games. The harness hands
// each one its own connected loopback socket. Only the two games may host.
#include "net/open_trial.h"

#include <chrono>
#include <cstdlib>
#include <thread>

using namespace beyond::dungeon;

int main(int argc, char** argv) {
    constexpr unsigned count = kSeats - 2;
    if (argc != static_cast<int>(count) + 4) return 2;
    const auto room = static_cast<unsigned>(std::atoi(argv[1]));
    const int x = std::atoi(argv[2]), y = std::atoi(argv[3]);
    if (room >= kFloors * kRooms || x < 64 || x > 1980 || y < 64 || y > 1980) return 2;
    std::array<Trial, count> players;
    for (unsigned i = 0; i < count; ++i) if (!players[i].enter(std::atoi(argv[4 + i]), 0, false)) return 1;
    const auto start = std::chrono::steady_clock::now();
    for (unsigned tick = 0; tick < 60 * kSecond; ++tick) {
        unsigned changed = 0;
        for (unsigned i = 0; i < count; ++i) {
            const auto px = static_cast<unsigned>(x - 55) + 22 * (i % 6);
            const auto py = static_cast<unsigned>(y - 44) + 20 * (i / 6) + tick / 12 % 8;
            auto& guest = players[i];
            guest.step({room, px, py, i % 4, tick / 6 % 5});
            if (guest.stopped || guest.player.serving()) return 1;
            if (guest.player.roster().term == 2 && guest.player.ready()) ++changed;
        }
        if (changed == count) {
            for (auto& guest : players) guest.leave();
            return 0;
        }
        std::this_thread::sleep_until(start + std::chrono::microseconds(1000000 * (tick + 1) / kSecond));
    }
    return 1;
}
