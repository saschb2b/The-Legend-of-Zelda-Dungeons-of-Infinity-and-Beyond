// One of the processes driven by epic_four.py. Only the test reads orders from a pipe.
#pragma once

#include "net/epic.h"
#include "tests/system_checks.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

namespace beyond::epic::live {

struct Line {
    std::unique_ptr<Wire> wire;
    unsigned visitor = 0, sent = 0, received = 0, sum = 2166136261u;
    double next = 0, cut = 0;
    bool quiet = false;

    // A different stream for each visitor. Both ends check every byte and count the same sum.
    std::array<uint8_t, 80> packet(unsigned number) const {
        std::array<uint8_t, 80> data{kPackedState, static_cast<uint8_t>(visitor)};
        for (unsigned i = 2; i < data.size(); ++i) data[i] = static_cast<uint8_t>((number >> (8 * (i % 4))) + i);
        return data;
    }

    void step(bool host, double now) {
        if (host && cut == 0 && now >= next) {
            const auto data = packet(sent++);
            wire->send(data.data(), data.size());
            next = now + 1.0 / 60;
        }
        const bool silent = wire->state() == Wire::State::kSilent;
        if (silent != quiet) std::printf("%s %u\n", silent ? "silent" : "back", visitor);
        quiet = silent;
        std::vector<uint8_t> data;
        while (wire->take(data)) {
            const auto expected = packet(received);
            if (data.size() != expected.size() || !std::equal(data.begin(), data.end(), expected.begin())) {
                return check(false, "wrong visitor or packet order");
            }
            if (!host) wire->send(data.data(), data.size());
            for (auto byte : data) sum = (sum ^ byte) * 16777619u;
            if (++received % 60 == 0) std::printf("sum %u %u %08x\n", visitor, received, sum);
        }
    }
};

inline int play(Meeting& game, unsigned visitor, Meeting::Code code, void (*pump)(Meeting&, double), double (*seconds)()) {
    if (kWireVersion < 2) {
        std::puts("Four places require wire version 2.");
        return 2;
    }
    const bool host = visitor == 0;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::atomic<int> order{0};
    std::thread input([&] {
        char line[16];
        while (std::fgets(line, sizeof(line), stdin)) {
            if (line[1] >= '1' && line[1] <= '3') order = line[0] * 10 + line[1] - '0';
        }
        order = -1;
    });
    if (host) game.invite("Host", 4);
    else game.join(code, "Visitor" + std::to_string(visitor));
    std::array<Line, 4> lines;
    bool opened = false;
    while (!failures && seconds() < 180) {
        const double now = seconds();
        pump(game, now);
        const int command = order.exchange(0);
        if (command < 0) break;
        if (game.state() == Meeting::State::kFailed) {
            const auto why = game.why();
            if (why == Meeting::Why::kFull) std::puts("full");
            else if (why == Meeting::Why::kRefused) std::puts("refused");
            else if (why == Meeting::Why::kGone) std::puts("gone");
            else check(false, "unexpected service failure " + std::to_string(static_cast<int>(why)));
            break;
        }
        if (host && !opened && game.state() == Meeting::State::kOpen) {
            code = game.code();
            const auto& c = code.things;
            std::printf("code %d-%d-%d-%d\n", c[0], c[1], c[2], c[3]);
            opened = true;
        }
        if (opened && code.things != game.code().things) check(false, "code changed");
        for (int i = host ? 1 : 0; i < (host ? 4 : 1); ++i) {
            auto& line = lines[static_cast<size_t>(i)];
            const auto state = host ? game.state(i) : game.state();
            if (state == Meeting::State::kKnocking && !line.visitor) {
                const auto name = game.friend_name(i);
                if (name.size() != 8 || name.compare(0, 7, "Visitor") || name.back() < '1' || name.back() > '4') {
                    game.answer(i, false);
                    continue;
                }
                line.visitor = static_cast<unsigned>(name.back() - '0');
                std::printf("knock %u %d %u\n", line.visitor, i, game.visit(i));
            }
            if (command == 'y' * 10 + i) game.answer(i, true);
            if (command == 'n' * 10 + i) {
                game.answer(i, false);
                line = {};
                continue;
            }
            if (state == Meeting::State::kFailed) {
                check(line.wire && line.wire->state() == Wire::State::kClosed, "only the departed wire closes");
                std::printf("left %u %d\n", line.visitor, i);
                game.part(i);
                line = {};
                continue;
            }
            if (state != Meeting::State::kTogether) continue;
            if (!line.wire) {
                if (!host) line.visitor = visitor;
                line.wire = host ? game.take_wire(i) : game.take_wire();
                if (!line.wire) {
                    check(false, "missing wire");
                    break;
                }
                std::printf("open %u %s\n", line.visitor, line.wire->relayed() ? "relay" : "direct");
            }
            if (command == 'c' * 10 + i) line.cut = now;
            line.step(host, now);
            // The bare wire waits thirty seconds. Here the host ends one silent line as the game does.
            if (line.cut != 0 && now - line.cut >= 11) {
                check(line.quiet, "cut was silent");
                game.part(i);
                check(line.wire->state() == Wire::State::kClosed, "part closes the wire");
                std::printf("cut %u %.3f\n", line.visitor, now - line.cut);
                line = {};
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    game.leave();
    const double until = seconds() + 2;
    while (seconds() < until) {
        pump(game, seconds());
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    input.join();
    return result();
}

}  // namespace beyond::epic::live
