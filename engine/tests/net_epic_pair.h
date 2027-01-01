// Explicit --online open-host/open-guest only. Both homes get the same
// disposable rules number, and no published game searches this test bucket.
#pragma once

#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

#include "net/epic_open.h"

namespace beyond::epic::test {

inline int open_pair(const char* file, const char* number, bool host, void (*pump)(Meeting&, double), double (*seconds)()) {
    uint32_t rules = 0;
    if (std::strlen(number) != 8) return 2;
    const auto parsed = std::from_chars(number, number + 8, rules, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != number + 8 || !rules) return 2;
    auto device = std::make_shared<Room>(file);
    device->rules = rules;
    device->test_pair = true;
    auto line = meeting(device);
    const auto game = line->open_dungeon(true, true);
    if (!game) return 1;
    const auto connection = device->dungeon;
    const auto report = [](const char* message) {
        std::puts(message);
        std::fflush(stdout);
    };
    // Sample after a complete tick so repeated snapshot retries don't flood stdout.
    unsigned previous = 0;
    int previous_result = 0;
    const auto diagnose = [&] {
        const auto stage = static_cast<unsigned>(device->pair_stage);
        const auto result_code = static_cast<int>(device->pair_result);
        if (previous == stage && previous_result == result_code) return;
        previous = stage;
        previous_result = result_code;
        std::printf("Open pair stage %u (result %d).\n", stage, result_code);
        std::fflush(stdout);
    };
    diagnose();
    bool ready = false, relay = false, asked = false, route = false, second = false, passed = false;
    const double limit = seconds() + 90;
    while (!game->stopped && seconds() < limit) {
        pump(*line, seconds());
        game->step({dungeon::kRooms, host ? 90u : 60u, 70});
        diagnose();
        const auto& player = game->player;
        const auto& roster = player.roster();
        if (!game->leaving && player.ready() && player.view().room == dungeon::kRooms) {
            if (host && !ready && player.serving() && roster.term == 1 && roster.members.size() == 1) {
                ready = true;
                report("Open host ready");
            }
            if (!relay && roster.term == 1 && roster.members.size() == 2 && player.serving() == host &&
                player.view().others.size() == 1 && connection->relayed(player.view().others.begin()->first)) {
                relay = true;
                report(host ? "Open host relayed" : "Open guest relayed");
            }
            if (host && ready && relay && player.view().routes.count(4) && player.view().routes.count(5)) {
                route = true;
                report("Open host saw guest route");
                game->leave();
            }
            if (!host && relay && !asked) asked = game->player.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, 4});
            if (!host && asked && !route && game->player.answer() == 1 && player.view().routes.count(4)) {
                route = true;
                report("Open guest route confirmed");
            }
            // Let the host know the first receipt made the return trip before it leaves.
            if (!host && route && !second) second = game->player.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, 5});
            if (!host && second && player.serving() && roster.term == 2 && roster.members.size() == 1 &&
                player.view().others.empty() && player.view().routes.count(4) && player.view().routes.count(5)) {
                passed = true;
                report("Open guest serving alone");
                game->leave();
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    if (!game->stopped) connection->stop(Why::kNoAnswer);
    if (host && ready && route && connection->handed_off()) {
        passed = true;
        report("Open host handed off");
    }
    const double cleanup = seconds() + 10;
    while (!connection->drained() && seconds() < cleanup) {
        pump(*line, seconds());
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    if (!connection->drained() || game->why != Why::kNothing || !relay || !route || !passed) {
        std::printf("Open pair incomplete (reason %d).\n", static_cast<int>(game->why));
        std::fflush(stdout);
        return 1;
    }
    report(host ? "Open host left" : "Open guest left");
    return 0;
}

}  // namespace beyond::epic::test
