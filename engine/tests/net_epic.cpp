// With no arguments this test never goes online. Use separate homes for the two live players.
#include "net/epic.h"
#include "net/open_game.h"
#include "tests/system_checks.h"
#ifdef BEYOND_EOS
#include "tests/net_epic_live.h"
#include "tests/net_epic_service.h"
#include "tests/net_epic_open.h"
#include "tests/net_epic_pair.h"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <thread>

#ifdef BEYOND_MAC_RUN_LOOP
#include <CoreFoundation/CoreFoundation.h>
#endif

using namespace beyond;

namespace {

using State = Meeting::State;
using Why = Meeting::Why;
using Clock = std::chrono::steady_clock;

volatile std::sig_atomic_t back = 0;
constexpr unsigned kCount = 1000;
constexpr unsigned kBytes = 768 * 1024;

double seconds() {
    static const auto start = Clock::now();
    return std::chrono::duration<double>(Clock::now() - start).count();
}

void pump(Meeting& meeting, double now) {
#ifdef BEYOND_MAC_RUN_LOOP
    // In the game SDL does this when it takes the events from the window.
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true);
#endif
    meeting.step(now);
}

bool read_code(const char* text, Meeting::Code& code) {
    for (auto& thing : code.things) {
        char* end = nullptr;
        const long number = std::strtol(text, &end, 10);
        if (end == text || number < 0 || number >= 12) return false;
        thing = static_cast<uint8_t>(number);
        if (&thing == &code.things.back()) return !*end;
        if (*end != '-') return false;
        text = end + 1;
    }
    return false;
}

struct Traffic {
    std::array<double, kCount> sent{};
    std::array<bool, kCount> seen{}, returned{};
    std::vector<double> times;
    unsigned count = 0, received = 0, block = 0, duplicates = 0, withheld = 0;
    double start = 0;
    bool seen_packet = false;

    static void put(uint8_t* bytes, unsigned number) {
        for (int i = 0; i < 4; ++i) bytes[i] = static_cast<uint8_t>(number >> (8 * i));
    }

    static unsigned get(const uint8_t* bytes) {
        unsigned number = 0;
        for (int i = 0; i < 4; ++i) number |= static_cast<unsigned>(bytes[i]) << (8 * i);
        return number;
    }

    void step(Wire& wire, bool host, double now, bool cut) {
        if (start == 0) start = now;
        if (count < kCount && (now - start) * 60 >= count) {
            uint8_t bytes[80]{2};
            put(bytes + 1, count);
            if (cut) ++withheld;
            else wire.send(bytes, sizeof(bytes));
            sent[count++] = now;
            if (host) {
                for (int i = 0; i < 8 && block < kBytes; ++i) {
                    uint8_t data[1029]{kPackedState};
                    put(data + 1, block);
                    for (unsigned j = 0; j < 1024; ++j) data[5 + j] = static_cast<uint8_t>((block / 1024) + j);
                    wire.send(data, sizeof(data));
                    block += 1024;
                }
            }
        }
        std::vector<uint8_t> bytes;
        while (wire.take(bytes)) {
            if (!seen_packet) {
                std::printf("%.3f s first packet\n", now);
                seen_packet = true;
            }
            if (bytes.size() == 1029 && bytes[0] == kPackedState && !host) {
                if (block >= kBytes || get(bytes.data() + 1) != block) return check(false, "block order");
                for (unsigned j = 0; j < 1024; ++j)
                    if (bytes[5 + j] != static_cast<uint8_t>((block / 1024) + j)) return check(false, "block data");
                block += 1024;
                if (block == kBytes) std::printf("768 KiB verified after %.3f s\n", now - start);
            } else if (bytes.size() == 80 && (bytes[0] == 2 || bytes[0] == 3)) {
                const auto n = get(bytes.data() + 1);
                if (n >= kCount) return check(false, "packet number");
                if (bytes[0] == 2) {
                    if (!seen[n]) ++received;
                    else ++duplicates;
                    seen[n] = true;
                    bytes[0] = 3;
                    if (!cut) wire.send(bytes.data(), bytes.size());
                } else if (!returned[n] && n < count) {
                    times.push_back((now - sent[n]) * 1000);
                    returned[n] = true;
                }
            } else return check(false, "unexpected packet");
        }
    }

    void report() {
        check(count == kCount && received && !times.empty(), "traffic in both directions");
        check(block == kBytes, "whole block");
        if (times.empty()) return;
        std::sort(times.begin(), times.end());
        std::printf("%u sent, %u withheld, %u received, %u missing, %u duplicates, %zu echoed, RTT median %.1f ms, p95 %.1f ms\n",
                    count - withheld, withheld, received, kCount - received, duplicates, times.size(), times[times.size() / 2], times[times.size() * 95 / 100]);
    }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc == 1) {
#ifdef BEYOND_EOS
        epic::test::orders();
        epic::test::four();
        epic::test::open_dungeon();
#endif
        const auto game = epic_meeting("missing-file-for-epic-test.ini");
        check(!epic_available("missing-file-for-epic-test.ini"), "unconfigured program");
        check(game->can_open_dungeon() == epic_compiled() && !game->open_dungeon(false, true),
              "offering or declining a public game never needs a login");
        game->step(0);
        const auto open = game->open_dungeon(true, false);
        game->step(0.5);
        check((!epic_compiled() && !open) ||
                  (epic_compiled() && open && open->stopped && open->why == Why::kNotInThisProgram),
              "missing settings stop a consented search without a private invitation");
        check(game->state() == State::kOff && !game->take_wire(), "off at start");
        game->invite("Host", 2);
        game->step(1);
        check(game->why() == Why::kNotInThisProgram && !game->take_wire(), "no configuration");
        game->leave();
        game->join({}, "Guest");
        game->step(2);
        check(game->state() == State::kFailed && game->why() == Why::kNotInThisProgram, "no joining either");
        game->leave();
        check(game->state() == State::kOff && game->why() == Why::kNothing, "back");
        return result();
    }
    if (argc == 2 && !std::strcmp(argv[1], "--online")) return check_epic();
    if (argc < 4 || std::strcmp(argv[1], "--online")) return 2;
#ifdef BEYOND_EOS
    if (!std::strcmp(argv[3], "open-host") || !std::strcmp(argv[3], "open-guest")) {
        if (argc != 5) return 2;
        return epic::test::open_pair(argv[2], argv[4], !std::strcmp(argv[3], "open-host"), pump, seconds);
    }
    if (!std::strcmp(argv[3], "four")) {
        Meeting::Code things{};
        if (argc != 4 && (argc != 6 || argv[4][0] < '1' || argv[4][0] > '4' || argv[4][1] || !read_code(argv[5], things))) return 2;
        return epic::live::play(*epic_meeting(argv[2]), argc == 4 ? 0u : static_cast<unsigned>(argv[4][0] - '0'), things, pump, seconds);
    }
#endif
    const bool host = !std::strcmp(argv[3], "invite");
    Meeting::Code code{};
    if (!host && (argc < 5 || std::strcmp(argv[3], "join") || !read_code(argv[4], code))) return 2;
    const int option = host ? 4 : 5;
    const std::string_view mode = argc > option ? argv[option] : "";
    const double cut = mode == "cut5" ? 5 : mode == "cut40" ? 40 : 0;
    constexpr const char* reasons[] = {"", "not_here", "no_connection", "no_answer", "no_game", "other_version", "full", "refused", "gone", "runtime", "blocked", "permission"};
    const std::string_view expected = cut == 40 ? "gone" : mode;
    bool passed = false, silent = false, resumed = false, refused = false;
    if (!mode.empty() && cut == 0 && mode != "cancel" && mode != "refuse" &&
        std::find(std::begin(reasons), std::end(reasons), mode) == std::end(reasons)) return 2;
    std::signal(SIGINT, [](int) { back = 1; });
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    seconds();
    auto game = epic_meeting(argv[2]);
    if (host) game->invite("Host", 2);
    else game->join(code, "Guest");
    Traffic traffic;
    std::unique_ptr<Wire> wire;
    auto last = State::kOff;
    while (!back && seconds() < 260 && !failures) {
        const double now = seconds();
        pump(*game, now);
        if (mode == "cancel" && now >= 0.1) {
            passed = true;
            break;
        }
        const bool departed = host && game->state(1) == State::kFailed;
        const auto state = departed ? State::kFailed : game->state();
        if (last != state) {
            last = state;
            constexpr const char* steps[] = {"off", "asking", "open", "looking", "knocking", "joining", "together", "failed"};
            std::printf("%.3f s %s\n", now, steps[static_cast<int>(state)]);
            if (state == State::kOpen) {
                if (refused) {
                    passed = true;
                    break;
                }
                const auto things = game->code().things;
                std::printf("code %d-%d-%d-%d\n", things[0], things[1], things[2], things[3]);
            } else if (state == State::kKnocking) {
                check(game->friend_name() == "Guest" && !game->take_wire(), "knock before admission");
                refused = mode == "refuse";
                game->answer(!refused);
            } else if (state == State::kTogether) {
                wire = game->take_wire();
                check(wire && !game->take_wire(), "one wire");
                check(game->friend_name() == (host ? "Guest" : "Host"), "name");
                if (wire) {
                    const char* forced = std::getenv("BEYOND_TEST_ONLINE_RELAY");
                    if (forced && std::string_view(forced) == "1") check(wire->relayed(), "used the relay");
                    std::printf("path %s\n", wire->relayed() ? "relay" : "direct");
                }
            } else if (state == State::kFailed) {
                const auto why = departed ? Why::kGone : game->why();
                const auto reason = reasons[static_cast<int>(why)];
                std::printf("reason %s\n", reason);
                passed = expected == reason || ((mode.empty() || cut == 5) && wire && why == Why::kGone && now - traffic.start >= kCount / 60.0);
                break;
            }
        }
        if (wire) {
            wire->step(now);
            const double elapsed = traffic.start == 0 ? 0 : now - traffic.start;
            // Cut the test's outgoing traffic on both sides. The SDK and the game keep ticking.
            traffic.step(*wire, host, now, elapsed >= 4 && elapsed < 4 + cut);
            if (!silent && wire->state() == Wire::State::kSilent) {
                std::printf("%.3f s silent\n", now);
                silent = true;
            }
            if (silent && !resumed && wire->state() == Wire::State::kOpen) {
                std::printf("%.3f s resumed\n", now);
                resumed = true;
            }
            // This test uses the bare wire. Let its fallback timeout expire even after we have sent the last packet.
            const double until = expected == "gone" ? 44 : kCount / 60.0 + (host ? 3 : 2);
            if (elapsed >= until) {
                passed = mode.empty() || cut == 5;
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(passed || back, "expected outcome");
    if (!back && (mode.empty() || cut == 5)) traffic.report();
    if (!back && cut > 0) check(silent && resumed == (cut == 5), "silence and recovery");
    if (!back && (cut == 40 || mode == "gone")) {
        const bool gone = game->why() == Why::kGone || (host && game->state(1) == State::kFailed);
        check(gone && wire && wire->state() == Wire::State::kClosed, "peer gone");
    }
    game->leave();
    check(game->state() == State::kOff && game->why() == Why::kNothing, "back");
    const double until = !back && cut == 40 ? traffic.start + 44 : seconds() + 3;
    while (seconds() < until) {
        pump(*game, seconds());
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(game->state() == State::kOff && !game->take_wire(), "canceled operations cannot reopen the room");
    return result();
}
