// Run by hand with --ten-minutes. Advance simulated time at the game's 60 Hz,
// measuring the real host cost. Includes the bytes of retries, offers and copies.
#include "net/open_peer.h"
#include "tests/system_checks.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string_view>

using namespace beyond;
using namespace beyond::dungeon;

namespace {

using Clock = std::chrono::steady_clock;
struct Mail {
    Id from, to;
    Packet bytes;
};

// An hour into the adventure, when a copy of the run is long. Everybody finds something every second and walks into another room every ten seconds.
// What the host sends in the last of six minutes, and how long a find waits for its answer.
void late_hour(unsigned count) {
    Lobby service;
    std::vector<Peer> players(count);
    for (unsigned i = 1; i <= count; ++i) service.join(i, true);
    for (unsigned i = 0; i < count; ++i) {
        players[i].require_all_backups();
        players[i].notice(service, i + 1);
    }
    std::array<std::vector<Mail>, 5> transit;
    std::vector<unsigned> asked(count), finds(count);
    uint64_t bytes = 0, copies = 0, waited = 0, answers = 0;
    constexpr unsigned minutes = 6, last = (minutes - 1) * 60 * kSecond;
    for (unsigned tick = 0; tick < last + 60 * kSecond; ++tick) {
        auto& mail = transit[tick % transit.size()];
        for (auto& letter : mail) players[letter.to - 1].receive(letter.from, letter.bytes);
        mail.clear();
        for (unsigned i = 0; i < count; ++i) {
            auto& peer = players[i];
            const unsigned way = tick / (10 * kSecond), where = (1 + (way + i) % 12) * kRooms + way / 12 * 8 + i, x = 56 + i * 4, y = 52 + tick / 3 % 72;
            if (peer.answer() == 1 && tick >= last) waited += tick - asked[i], ++answers;
            if (tick % kSecond == i * 7 % kSecond && tick % (10 * kSecond) > kSecond &&
                peer.ask({Act::kDrop, 0, where, (y << 11) + x, 40 + 256 * (finds[i] % 200), 1, 0, (y << 11) + x})) asked[i] = tick, ++finds[i];
            peer.step({where, x, y, 1, tick % 6});
            for (auto& out : peer.outgoing) {
                if (!i && tick >= last) {
                    bytes += out.second.size();
                    if (out.second.front() == kPackedState) copies += out.second.size();
                }
                transit[(tick + 4) % transit.size()].push_back({i + 1, out.first, std::move(out.second)});
            }
            peer.outgoing.clear();
        }
    }
    std::printf("%2u an hour in: a copy has %zu bytes, %llu B/s (copies %llu), an answer after %.1f steps, %llu of them\n", count, players[0].copy().checkpoint().size(),
        static_cast<unsigned long long>(bytes / 60), static_cast<unsigned long long>(copies / 60), static_cast<double>(waited) / static_cast<double>(answers), static_cast<unsigned long long>(answers));
    for (const auto& peer : players) check(peer.ready(), "still in play");
}

void exercise(unsigned count, bool spread) {
    Lobby service;
    std::vector<Peer> players(count);
    for (unsigned i = 1; i <= count; ++i) service.join(i, true);
    for (unsigned i = 0; i < count; ++i) players[i].notice(service, i + 1);
    std::array<std::vector<Mail>, 5> transit;
    std::vector<double> host_times;
    unsigned receipts = 0, random = 805;
    uint64_t bytes = 0, copies = 0, sent = 0, lost = 0;
    constexpr unsigned seconds = 600;
    for (unsigned tick = 0; tick < seconds * kSecond; ++tick) {
        auto& mail = transit[tick % transit.size()];
        // 60 ms each way, rounded to the closest game step over each five-step interval.
        const unsigned delay = tick % 5 < 3 ? 4 : 3;
        auto& next = transit[(tick + delay) % transit.size()];
        const auto start = Clock::now();
        for (auto& letter : mail) if (letter.to == 1) players[0].receive(letter.from, letter.bytes);
        for (unsigned i = 0; i < count; ++i) {
            if (i == 1) {
                for (auto& letter : mail) if (letter.to != 1) players[letter.to - 1].receive(letter.from, letter.bytes);
                mail.clear();
            }
            auto& peer = players[i];
            const unsigned where = spread ? (i % 12 + 1) * kRooms + i : kRooms;
            const unsigned step = tick / 3 % 144, x = 56 + i * 4 + tick / 600, y = 52 + (step < 72 ? step : 143 - step);
            if (tick % 600 == 120 && i == (tick / 600) % count) {
                check(peer.ask({Act::kDrop, 0, where, (y << 11) + x, 40, 1, 0, (y << 11) + x}), "a pickup while moving");
            }
            peer.step({where, x, y, 1, tick % 6});
            if (peer.answer() == 1) receipts++;
            for (auto& out : peer.outgoing) {
                if (!i) {
                    bytes += out.second.size();
                    if (out.second.front() == kPackedState) copies += out.second.size();
                }
                ++sent;
                random = random * 1664525u + 1013904223u;
                if ((random >> 8) % 20 == 0) ++lost;
                else next.push_back({i + 1, out.first, std::move(out.second)});
            }
            peer.outgoing.clear();
            if (!i) host_times.push_back(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
        }
    }
    std::sort(host_times.begin(), host_times.end());
    const auto p99 = host_times[host_times.size() * 99 / 100];
    std::printf("%2u %s: %llu B/s (copies %llu), %llu/%llu lost, host p99 %.3f ms, %u receipts\n",
        count, spread ? "apart" : "crowd", static_cast<unsigned long long>(bytes / seconds),
        static_cast<unsigned long long>(copies / seconds), static_cast<unsigned long long>(lost),
        static_cast<unsigned long long>(sent), p99, receipts);
    check(p99 <= 16.7, "host cadence");
    check(receipts == seconds / 10, "every pickup acknowledged once");
    for (const auto& peer : players) check(peer.ready() && peer.view().others.size() == (spread ? 0u : count - 1), "still in play");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2 || std::string_view(argv[1]) != "--ten-minutes") return 2;
    for (auto n : {3u, 4u, 8u, 16u}) late_hour(n);
    for (auto n : {4u, 8u, 16u, 32u}) {
        exercise(n, false);
        exercise(n, true);
    }
    return result();
}
