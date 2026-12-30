// A wire with a clock of its own. Losing, repeating and reordering packets must never change a step.
#include <algorithm>
#include <deque>
#include <utility>

#include "core/zip.h"
#include "net/home_packet.h"
#include "net/packets.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Block = Packets::Block;
struct Line {
    struct Letter { int due; Block bytes; };
    std::deque<Letter> to[2];
    int tick = 0, count = 0;
    int latency = 0;
    bool paced = false;
    int buttons[2]{};
    size_t largest = 0;
    bool quiet = false, deaf = false;
};

struct End final : Wire {
    Line& line;
    int me;
    End(Line& from, int who) : line(from), me(who) {}
    void step(double) override {}
    double interval() const override { return line.paced ? 1.0 / 64 : 0; }
    void send(const uint8_t* bytes, size_t size) override {
        line.largest = std::max(line.largest, size);
        if (bytes[0] != kPackedState) ++line.buttons[me];
        if (line.quiet || (!me && line.deaf) || ++line.count % 20 == 0) return;
        const int time = line.tick + (line.latency ? line.latency : line.tick < 800 ? 5 : 1);
        auto& queue = line.to[1 - me];
        queue.push_back({time, Block(bytes, bytes + size)});
        if (line.count % 7 == 0) queue.push_back(queue.back());
        if (!line.latency && line.count % 3 == 0 && queue.size() >= 2) std::iter_swap(queue.end() - 1, queue.end() - 2);
    }
    bool take(Block& packet) override {
        auto& queue = line.to[me];
        if (queue.empty() || queue.front().due > line.tick) return false;
        packet = std::move(queue.front().bytes);
        queue.pop_front();
        return true;
    }
    State state() const override { return State::kOpen; }
};

void game() {
    Line line;
    Packets one(std::make_unique<End>(line, 0), true, 0), two(std::make_unique<End>(line, 1), false, 0);
    Block bytes(725333);
    for (size_t i = 0; i < bytes.size(); i++) bytes[i] = static_cast<uint8_t>(i % 251);
    int sent = 0, received = 0, longest = 0;
    std::vector<std::pair<Packets::Buttons, Packets::Buttons>> played[2][2];
    for (; line.tick < 4000; line.tick++) {
        const double now = line.tick / 60.0;
        line.quiet = line.tick >= 530 && line.tick < 830;
        for (auto* side : {&one, &two}) {
            side->step(now);
            if (side->gone()) {
                check(false, "gone at tick " + std::to_string(line.tick));
                return;
            }
            if (side->wants_game()) {
                side->give_game(bytes);
                sent++;
            }
            if (side->has_game()) {
                check(side->take_game() == bytes, "the whole game");
                received++;
            }
            if (!side->ready()) continue;
            const int hero = side == &one ? 0 : 1;
            played[hero][(hero ? received : sent) > 1].emplace_back(side->held(0), side->held(1));
            side->finish({static_cast<uint32_t>(line.tick * 2 + hero), -30000, 1000, -2, 0});
            if (side->frame() == 100) side->new_room();
            if (side->frame() % 60 == 0) {
                const bool wrong = received == 1 && side == &two && side->frame() == 900;
                side->compare(side->frame() + (wrong ? 1u : 0u));
            }
            longest = std::max(longest, side->delay());
        }
        if (line.tick == 700) check(one.silent() && two.silent(), "five seconds without the wire");
        if (received == 2 && std::min(one.frame(), two.frame()) >= 600) break;
    }
    check(sent == 2 && received == 2, "one difference, one new game");
    check(longest >= 5 && longest <= 8 && one.delay() == 2, "delay peak " + std::to_string(longest) + ", now " + std::to_string(one.delay()));
    // The guest may already have taken a few more steps when the host replaces the game.
    for (int round : {0, 1}) {
        const auto& a = played[0][round];
        const auto& b = played[1][round];
        const auto count = std::min(a.size(), b.size());
        check(count >= (round ? 600u : 900u), "played on after silence");
        check(std::equal(a.begin(), a.begin() + static_cast<ptrdiff_t>(count), b.begin()), "every button the same");
    }
    line.quiet = true;
    two.new_room();
    two.step(line.tick / 60.0 + 15);
    check(two.silent() && !two.gone(), "a slow picture after taking a door");
    two.step(line.tick / 60.0 + 31);
    check(two.gone(), "the other player never came through the door");
    one.step(line.tick / 60.0 + 11);
    check(one.gone(), "ten seconds without a word");
}

void several(int guests) {
    Line lines[4];
    std::unique_ptr<Packets> side[4];
    side[0] = std::make_unique<Packets>(std::make_unique<End>(lines[1], 0), true, 0);
    for (int i = 1; i <= guests; ++i) {
        if (i > 1) side[0]->add(i, std::make_unique<End>(lines[i], 0), 0);
        side[i] = std::make_unique<Packets>(std::make_unique<End>(lines[i], 1), false, 0);
        side[0]->name(i, std::to_string(i));
    }
    std::vector<StepSet> played[4];
    for (int tick = 0; tick < 9000; ++tick) {
        for (auto& line : lines) line.tick = tick;
        if (tick == 500) side[0]->tell(0x80706050);
        for (int i = 0; i <= guests; ++i) {
            auto& game = *side[i];
            game.step(tick / 60.0);
            if (game.gone()) return check(false, "gone at place " + std::to_string(i) + " at " + std::to_string(game.frame()));
            if (game.wants_game()) game.give_game(Block(2048, 11));
            if (game.has_game()) game.take_game();
            if (!game.ready()) continue;
            StepSet step;
            step.word = game.told();
            for (int p = 0; p <= guests; ++p) if (game.plays(p)) {
                step.hands[p] = game.held(p);
                step.places |= static_cast<uint8_t>(1u << p);
            }
            played[i].push_back(step);
            game.finish({static_cast<uint32_t>(tick * 4 + i), -20000, 30000});
        }
        if (played[0].size() >= 4200) break;
    }
    for (int i = 1; i <= guests; ++i) {
        check(side[i]->place() == i && side[i]->name(1) == "1", "the host assigns each place");
        auto count = std::min(played[0].size(), played[i].size());
        check(count >= 4180, "wrapped the history with " + std::to_string(guests) + " guests");
        if (!count) continue;
        check(played[i][count - 1].word == 0x80706050 && played[i][count - 1].places == (2 << guests) - 1, "all have come");
        for (size_t f = 0; f < count; ++f) {
            const auto& a = played[0][f];
            const auto& b = played[i][f];
            if (a.word != b.word || a.places != b.places || !std::equal(std::begin(a.hands), std::end(a.hands), b.hands))
                return check(false, "different set at " + std::to_string(f));
        }
    }
}

void delays(int a, int b, int c, int host, int first, int second, int third, int players = 4) {
    Line lines[4];
    for (auto& line : lines) line.paced = true;
    lines[1].latency = a;
    lines[2].latency = b;
    lines[3].latency = c;
    std::unique_ptr<Packets> side[4];
    side[0] = std::make_unique<Packets>(std::make_unique<End>(lines[1], 0), true, 0, 1, players);
    for (int i = 1; i < players; ++i) {
        if (i > 1) side[0]->add(i, std::make_unique<End>(lines[i], 0), 0);
        side[i] = std::make_unique<Packets>(std::make_unique<End>(lines[i], 1), false, 0, 1, players);
    }
    for (int tick = 0; tick < 6000; ++tick) {
        for (auto& line : lines) line.tick = tick;
        for (int i = 0; i < players; ++i) {
            auto& game = side[i];
            game->step(tick / 1000.0);
            if (game->wants_game()) game->give_game(Block(42, 0));
            if (game->has_game()) game->take_game();
            if (tick % 16 == 0 && game->ready()) game->finish({});
        }
    }
    for (int i = 1; i < players; ++i) {
        check(lines[i].buttons[0] <= 6 * 64 && lines[i].buttons[1] <= 6 * 64, "at most one set of buttons per picture");
        check(lines[i].largest <= 1100, "one packet holds all hands");
    }
    const int want[] = {host, first, second, third};
    for (int i = 0; i < players; ++i) {
        check(!side[i]->gone() && side[i]->frame() >= 30, "playing despite delay");
        check_same(side[i]->delay(), want[i], "delay for " + std::to_string(i) + " at " + std::to_string(a * 2) + " ms");
    }
}

void coming_back(bool one_way) {
    Line lines[4];
    std::unique_ptr<Packets> side[4];
    side[0] = std::make_unique<Packets>(std::make_unique<End>(lines[1], 0), true, 0);
    int copies[4]{};
    bool was_away = false, returned = false, caught = false, waited[4]{};
    uint32_t first = 0;
    for (int tick = 0; tick < 2400; ++tick) {
        for (auto& line : lines) line.tick = tick;
        const double now = tick / 60.0;
        for (int i = 1; i < 4; ++i) if (tick == (i - 1) * 170) {
            if (i > 1) side[0]->add(i, std::make_unique<End>(lines[i], 0), now);
            side[i] = std::make_unique<Packets>(std::make_unique<End>(lines[i], 1), false, now);
        }
        if (tick == 900) first = side[0]->frame();
        if (tick == 1100) check(side[0]->frame() > first + 70, "the others did not wait for the missing guest");
        (one_way ? lines[2].deaf : lines[2].quiet) = (tick >= 900 && tick < 1100) || tick >= 1600;
        for (int i = 0; i < 4; ++i) {
            if (!side[i]) continue;
            // While the third copy is on its way, the host stops for two seconds.
            if (!i && tick >= 342 && tick < 462) continue;
            auto& game = *side[i];
            game.step(now);
            if (tick >= 342 && tick < 462 && game.silent()) waited[i] = true;
            if (game.gone()) {
                if (i == 2 && tick >= 2100) continue;
                return check(false, "early departure at " + std::to_string(tick) + " place " + std::to_string(i));
            }
            if (game.wants_game()) game.give_game(Block(280000, 11));
            if (game.has_game()) {
                game.take_game();
                copies[i]++;
            }
            do {
                if (!game.ready()) break;
                if (!i && tick >= 900 && tick < 1100 && game.away(2)) was_away = true;
                if (!i && tick >= 1100 && game.plays(2) && !game.away(2)) returned = true;
                if (i == 2 && game.catching_up()) caught = true;
                game.finish({static_cast<uint32_t>(tick)});
            } while (game.catching_up());
        }
    }
    check(waited[1] && waited[2] && waited[3], "every guest waited for the host during the copy");
    check(was_away && returned && caught, "away, caught up and back");
    check(copies[1] == 1 && copies[2] == 2 && copies[3] == 1, "only the guest who came back got a second copy");
    check(!side[0]->connected(2) && side[0]->connected(1) && side[0]->connected(3), "only the missing guest leaves after ten seconds");
}

void slow_start() {
    Line line;
    line.quiet = true;
    Packets one(std::make_unique<End>(line, 0), true, 0), two(std::make_unique<End>(line, 1), false, 0);
    one.give_game(Block(1024, 33));
    for (auto* side : {&one, &two}) {
        side->step(15);
        check(!side->gone(), "the first picture may take fifteen seconds");
        side->step(31);
        check(side->gone(), "the other player never arrived");
    }
}

// This computer may never have drawn the friend's room. That picture comes after a step or two, and none takes longer.
void first_picture() {
    Line line;
    Packets one(std::make_unique<End>(line, 0), true, 0), two(std::make_unique<End>(line, 1), false, 0);
    for (; line.tick < 600 && std::min(one.frame(), two.frame()) < 5; line.tick++) {
        for (auto* side : {&one, &two}) {
            side->step(line.tick / 60.0);
            if (side->wants_game()) side->give_game(Block(1024, 33));
            if (side->has_game()) side->take_game();
            if (side->ready()) side->finish({});
        }
    }
    check(std::min(one.frame(), two.frame()) == 5, "both have begun");
    line.quiet = true;
    for (auto& queue : line.to) queue.clear();
    one.step(line.tick / 60.0 + 15);
    check(!one.gone(), "the first picture after a step or two may take fifteen seconds, too");
    one.step(line.tick / 60.0 + 31);
    check(one.gone(), "the friend stays away after his first steps");
}

// Even a complete copy cannot give the guest a place his game has not opened.
void two_only() {
    Line line;
    Packets host(std::make_unique<End>(line, 0), true, 0, 2);
    Packets guest(std::make_unique<End>(line, 1), false, 0, 1, 2);
    host.give_game(Block(42, 33));
    host.step(0);
    line.tick = 10;
    guest.step(0);
    check(guest.gone() && !guest.has_game(), "no third place in a game for two");
}

void home_packets() {
    using namespace home;
    const uint8_t things[] = {2, 4, 8, 11};
    Block packet(kHeader + kMost + 1, 'a');
    std::memcpy(packet.data(), &kMagic, 4);
    std::memcpy(packet.data() + 6, things, 4);
    packet[4] = kWireVersion;
    for (unsigned kind = 0; kind < 256; ++kind) {
        packet[5] = static_cast<uint8_t>(kind);
        for (size_t size = 0; size <= packet.size(); ++size) {
            const bool name = kind <= kYes && size > kGreeting && size <= kGreeting + kName;
            const bool answer = ((kind >= kNo && kind <= kBusy) || kind == kLeft) && size == kHeader;
            const bool game = kind == kGame && size > kHeader && size <= kHeader + kMost;
            if (valid({packet.data(), size}, things) != (name || answer || game)) return check(false, "broken home packet");
        }
    }
    packet[5] = kKnock;
    packet[4] = 3;
    check(valid({packet.data(), kHeader + 1}, things), "a knock from the previous version");
    packet[4] = kWireVersion;
    const Bytes knock{packet.data(), kGreeting + kName};
    for (size_t i = 0; i < knock.size; ++i) {
        if (i == 4 || i == 5 || (i >= 10 && i < kGreeting)) continue;
        packet[i] ^= 128;
        check(!valid(knock, things), "wrong header, code or name");
        packet[i] ^= 128;
    }
}

void broken() {
    Line line;
    Packets one(std::make_unique<End>(line, 0), true, 0), two(std::make_unique<End>(line, 1), false, 0);
    one.give_game(Block(1024, 33));
    one.step(0);
    if (line.to[1].empty()) return check(false, "no packet");
    const auto original = line.to[1].front();
    line.tick = 10;
    for (size_t trial = 0; trial < 100000; trial++) {
        const size_t size = trial % original.bytes.size();
        auto cut = original;
        cut.bytes.resize(size);
        line.to[1] = {cut};
        Packets shortened(std::make_unique<End>(line, 1), false, 0);
        shortened.step(0);
        if (!shortened.gone()) return check(false, "short packet");
        auto changed = original;
        changed.bytes[size] ^= static_cast<uint8_t>(1 + trial / original.bytes.size());
        line.to[1] = {changed};
        Packets damaged(std::make_unique<End>(line, 1), false, 0);
        damaged.step(0);
        if (!damaged.gone()) return check(false, "changed packet");
    }
    // A sound packet from a different version tells the guest why it cannot join.
    auto older = original;
    older.bytes[1] ^= 1;
    const auto at = older.bytes.size() - 4;
    const uint32_t sum = crc32({older.bytes.data(), at});
    for (size_t i = 0; i < 4; i++) older.bytes[at + i] = static_cast<uint8_t>(sum >> (8 * i));
    line.to[1] = {older};
    Packets another(std::make_unique<End>(line, 1), false, 0);
    another.step(0);
    check(another.gone() && another.other_version(), "another version");

    line.to[1] = {original, original};
    two.step(0);
    check(two.has_game() && two.take_game() == Block(1024, 33), "a whole packet, twice");
}

void flush_immediate() {
    Line line;
    line.latency = 1;
    Packets host(std::make_unique<End>(line, 0), true, 0), guest(std::make_unique<End>(line, 1), false, 0);
    for (; line.tick < 200; ++line.tick) {
        const double now = line.tick / 1000.0;
        for (auto* side : {&host, &guest}) {
            side->step(now);
            if (side->wants_game()) side->give_game(Block(42, 7));
            if (side->has_game()) side->take_game();
        }
        if (host.ready() && guest.ready()) break;
    }
    check(host.ready() && guest.ready(), "both ready before flush check");
    // Align past any packet already in flight.
    for (int k = 0; k < 20; ++k) {
        ++line.tick;
        const double now = line.tick / 1000.0;
        host.step(now);
        guest.step(now);
    }
    line.count = 0;  // keep the single flushed packet from hitting the synthetic 1-in-20 drop
    const int before = line.buttons[0];
    const double now = line.tick / 1000.0;
    host.step(now, true);
    check(line.buttons[0] == before, "defer skips sending stale buttons when ready");
    const uint32_t mark = 0x12345u;
    host.finish({mark, 0, 0, 0, 0});
    check(host.flush(now + 0.001), "flush sends freshly finished buttons right away");
    check(line.buttons[0] == before + 1, "flush wrote one packet immediately");
    // Deliver 1 ms later and confirm the guest receives it without waiting a full frame.
    line.tick += 2;
    guest.step(line.tick / 1000.0);
    while (guest.ready() && guest.held(0).down != mark) guest.finish({});
    check(guest.ready() && guest.held(0).down == mark, "guest received flushed input right away");

    // When not ready (stalled), step(now, true) must still transmit.
    while (host.ready()) host.finish({});
    check(!host.ready(), "host stalled waiting for guest");
    line.tick += 30;
    const int stalled = line.buttons[0];
    host.step(line.tick / 1000.0, true);
    check(line.buttons[0] == stalled + 1, "defer still sends when stalled");
}

void pacing_jitter() {
    // Real monitor cadences on an Epic-paced wire (64 pkt/s): average <= 62.5 Hz, but individual steps arrive in 12-14 ms.
    const std::vector<std::vector<double>> cadences = {
        {13.89, 13.89, 20.83, 13.89, 20.83},              // 144 Hz (avg 60 Hz)
        {12.12, 18.18, 18.18, 18.18},                     // 165 Hz (avg 60 Hz)
        {13.33, 13.33, 13.33, 13.33, 26.67},              // 75 Hz (avg 62.5 Hz)
    };
    for (size_t c = 0; c < cadences.size(); ++c) {
        Line line;
        line.paced = true;
        line.latency = 1;
        Packets host(std::make_unique<End>(line, 0), true, 0), guest(std::make_unique<End>(line, 1), false, 0);
        double ms = 0;
        for (int n = 0; n < 40; ++n) {
            ms += 16.0;
            line.tick = static_cast<int>(ms);
            host.step(ms / 1000.0);
            guest.step(ms / 1000.0);
            if (host.wants_game()) host.give_game(Block(42, 0));
            if (guest.has_game()) guest.take_game();
            if (host.ready()) host.finish({});
            if (guest.ready()) guest.finish({});
        }
        const auto& pattern = cadences[c];
        const double window_start = ms;
        const int sent_start = line.buttons[0];
        int held_back = 0;
        for (int step = 0; step < 300; ++step) {
            ms += pattern[static_cast<size_t>(step) % pattern.size()];
            line.tick = static_cast<int>(ms);
            const double now = ms / 1000.0;
            guest.step(now, true);
            if (guest.ready()) {
                guest.finish({});
                guest.flush(now + 0.0005);
            }
            host.step(now, true);
            if (host.ready()) {
                host.finish({static_cast<uint32_t>(step + 1)});
                const bool sent = host.flush(now + 0.0005);
                if (step >= 10 && !sent) ++held_back;
            }
        }
        const double seconds = (ms - window_start) / 1000.0;
        const int sent = line.buttons[0] - sent_start;
        check(held_back == 0, "cadence " + std::to_string(c) + " held back " + std::to_string(held_back) + " steps");
        check(sent <= static_cast<int>(seconds * 64) + 1, "cadence " + std::to_string(c) + " stayed within 64 pkt/s (" + std::to_string(sent) + ")");
    }
}

void lossless_shrink() {
    Line line;
    line.latency = 4;  // ~133 ms RTT at 60 Hz ticks -> delay grows to 5+
    Packets host(std::make_unique<End>(line, 0), true, 0), guest(std::make_unique<End>(line, 1), false, 0);
    int peak = 0;
    int sent_taps = 0, host_taps = 0, guest_taps = 0;
    bool prev_host = false, prev_guest = false;
    bool shrinking = false;
    for (; line.tick < 2400; ++line.tick) {
        const double now = line.tick / 60.0;
        if (line.tick == 600) {
            line.latency = 1;  // drop RTT so delay shrinks back to 2
            shrinking = true;
        }
        for (auto* side : {&host, &guest}) {
            side->step(now, true);
            if (side->wants_game()) side->give_game(Block(64, 5));
            if (side->has_game()) side->take_game();
            if (!side->ready()) continue;
            const bool tap_now = (side->held(0).down & (1u << 15)) != 0;
            if (side == &host) {
                if (tap_now && !prev_host) ++host_taps;
                prev_host = tap_now;
            } else {
                if (tap_now && !prev_guest) ++guest_taps;
                prev_guest = tap_now;
            }
            uint32_t down = 0;
            if (side == &host && shrinking && line.tick % 4 == 0) {
                down = 1u << 15;
                ++sent_taps;
            }
            side->finish({down, 0, 0, 0, 0});
            side->flush(now + 0.001);
            peak = std::max(peak, side->delay());
        }
    }
    // Drain the remaining delay buffer so all sent taps execute.
    for (int extra = 0; extra < 40; ++extra) {
        ++line.tick;
        const double now = line.tick / 60.0;
        for (auto* side : {&host, &guest}) {
            side->step(now, true);
            if (!side->ready()) continue;
            const bool tap_now = (side->held(0).down & (1u << 15)) != 0;
            if (side == &host) {
                if (tap_now && !prev_host) ++host_taps;
                prev_host = tap_now;
            } else {
                if (tap_now && !prev_guest) ++guest_taps;
                prev_guest = tap_now;
            }
            side->finish({});
            side->flush(now + 0.001);
        }
    }
    check(peak >= 5 && host.delay() == 2 && guest.delay() == 2, "delay peaked at " + std::to_string(peak) + " and shrank to " + std::to_string(host.delay()));
    check(sent_taps > 100 && host_taps == sent_taps && guest_taps == sent_taps,
          "no 1-step taps dropped during shrink: sent " + std::to_string(sent_taps) + ", host " + std::to_string(host_taps) + ", guest " + std::to_string(guest_taps));
}

void behind_catchup() {
    Line line;
    line.latency = 1;
    Packets host(std::make_unique<End>(line, 0), true, 0), guest(std::make_unique<End>(line, 1), false, 0);
    bool synced = false;
    for (; line.tick < 200 && !synced; ++line.tick) {
        const double now = line.tick / 60.0;
        for (auto* side : {&host, &guest}) {
            side->step(now, true);
            if (side->wants_game()) side->give_game(Block(42, 3));
            if (side->has_game()) side->take_game();
            if (side == &guest && guest.ready() && guest.frame() >= 10 && guest.plays(1) && !guest.away(1) && !guest.behind()) {
                synced = true;
                break;
            }
            if (side->ready()) {
                side->finish({});
                if (side == &guest && side->behind()) side->finish({});
                side->flush(now + 0.001);
            }
        }
    }
    check(synced && guest.plays(1) && !guest.away(1) && !guest.behind(), "guest playing in sync");
    // Host advances 3 steps while guest pauses stepping (e.g. hitch or clock drift), still receiving packets.
    const uint32_t paused_at = guest.frame();
    for (int k = 0; k < 12; ++k) {
        ++line.tick;
        const double now = line.tick / 60.0;
        host.step(now, true);
        if (host.ready() && host.frame() < paused_at + 3) {
            host.finish({});
            host.flush(now + 0.001);
        }
        guest.step(now);
    }
    check(guest.behind() && !guest.catching_up(), "active guest lagging behind host signals behind()");
    while (guest.behind()) guest.finish({});
    check(!guest.behind(), "guest caught up within one step of host");
}

}  // namespace

int main() {
    game();
    several(2);
    several(3);
    delays(20, 20, 20, 2, 3, 3, 3);
    delays(40, 40, 40, 3, 6, 6, 6);
    delays(75, 75, 75, 6, 10, 10, 10);
    delays(20, 40, 75, 6, 7, 8, 8);
    delays(130, 130, 130, 9, 12, 12, 12);
    delays(130, 0, 0, 8, 8, 0, 0, 2);
    coming_back(false);
    coming_back(true);
    slow_start();
    first_picture();
    two_only();
    home_packets();
    broken();
    flush_immediate();
    pacing_jitter();
    lossless_shrink();
    behind_catchup();
    return result();
}
