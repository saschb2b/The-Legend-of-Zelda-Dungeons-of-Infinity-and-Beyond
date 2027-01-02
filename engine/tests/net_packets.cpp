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
    int reports[2]{}, pieces[2]{};
    bool hold = false;
    Block offer[2];
    std::vector<Block> held;
};

struct End final : Wire {
    Line& line;
    int me;
    End(Line& from, int who) : line(from), me(who) {}
    void step(double) override {}
    double interval() const override { return line.paced ? 1.0 / 64 : 0; }
    void send(const uint8_t* bytes, size_t size) override {
        line.largest = std::max(line.largest, size);
        if (bytes[0] == kOutfitPacket && size > 6) {
            Block packet(bytes, bytes + size);
            auto& queue = line.to[1 - me];
            if (bytes[6] == 4) {
                ++line.reports[me];
                line.offer[me] = packet;
            } else {
                const int n = ++line.pieces[me];
                if (line.hold && me) {
                    line.held.push_back(std::move(packet));
                    return;
                }
                // Lose the first piece, then reverse and repeat pairs.
                if (n % 7 == 1) return;
                if (n % 2 && !queue.empty()) queue.push_front({line.tick, packet});
                if (n % 3 == 0) queue.push_back({line.tick + 4, packet});
            }
            queue.push_back({line.tick + 4, std::move(packet)});
            return;
        }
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

// `slow`: so many ticks the devices of the guests need to take a copy over. They neither hear nor say anything then
void coming_back(bool one_way, int slow = 0) {
    Line lines[4];
    std::unique_ptr<Packets> side[4];
    side[0] = std::make_unique<Packets>(std::make_unique<End>(lines[1], 0), true, 0);
    int copies[4]{}, busy[4]{};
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
            if (!side[i] || tick < busy[i]) continue;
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
                busy[i] = tick + slow;
                if (slow) continue;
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

// Deliver a wake reply after the next copy, before the guest has taken it.
void late_wake() {
    Line line;
    Packets host(std::make_unique<End>(line, 0), true, 0), guest(std::make_unique<End>(line, 1), false, 0);
    guest.step(0);
    const Block game(42, 7);
    host.give_game(game);
    host.step(0);
    if (line.to[0].empty() || line.to[1].empty()) return check(false, "missing hello or copy");
    auto hello = line.to[0].front(), copy = line.to[1].front();
    line.tick = 10;
    guest.step(1);
    check(guest.take_game() == game, "first copy before silence");

    auto seal = [](Block& packet) {
        packet.resize(packet.size() - 4);
        sets::put(packet, crc32({packet.data(), packet.size()}));
    };
    copy.bytes[2] = 2;
    seal(copy.bytes);
    line.to[1] = {copy, hello};
    guest.step(2);
    check(!guest.gone() && guest.has_game() && !guest.ready(), "a late wake leaves the copy waiting");
    line.to[1] = {hello};
    guest.step(2.6);
    check(guest.silent() && guest.take_game() == game, "a repeated wake does not count as progress");

    copy.bytes[2] = 3;
    seal(copy.bytes);
    hello.bytes.push_back(0);
    seal(hello.bytes);
    line.to[1] = {copy, hello};
    guest.step(3);
    check(guest.gone(), "a wake with extra data is still malformed");
}

void outfits(bool defer) {
    Line lines[4];
    std::unique_ptr<Packets> side[4];
    int tick = 0, copies[4]{};
    auto join = [&](int i) {
        const double now = tick / 60.0;
        auto wire = std::make_unique<End>(lines[i], 0);
        if (!side[0]) side[0] = std::make_unique<Packets>(std::move(wire), true, now);
        else side[0]->add(i, std::move(wire), now);
        side[i] = std::make_unique<Packets>(std::make_unique<End>(lines[i], 1), false, now);
    };
    auto play = [&](int steps) {
        for (int end = tick + steps; tick < end; ++tick) {
            for (auto& line : lines) line.tick = tick;
            for (int i = 0; i < 4; ++i) if (side[i]) {
                auto& game = *side[i];
                const double now = tick / 60.0;
                game.step(now, defer);
                if (game.wants_game()) game.give_game(Block(42, 0));
                if (game.has_game()) {
                    game.take_game();
                    ++copies[i];
                }
                while (game.ready()) {
                    game.finish({});
                    if (!game.catching_up()) break;
                }
                if (defer) game.flush(now + 0.001);
            }
        }
    };
    for (int i = 1; i < 4; ++i) join(i);
    auto& host = *side[0];
    auto& viewer = *side[1];
    Block plain(Packets::kOutfitSheet, 63), dyed(Packets::kOutfitSheet + Packets::kOutfitPalette, 129);
    for (size_t i = 0; i < 8192; ++i) dyed[i] = static_cast<uint8_t>(i * i / 33 + 1);
    for (size_t i = 3; i < 8192; i += 4) dyed[i] = 255;
    dyed[3] = dyed.back() = 0;
    check(side[2]->share_outfit(true, dyed), "choose a drawing before getting a place");
    const auto own = side[2]->outfit(side[2]->place());
    play(180);
    check(side[2]->place() == 2 && own && own == side[2]->outfit(2), "the drawing follows the assigned place");
    check(!lines[2].reports[0] && !lines[2].reports[1] && !lines[2].pieces[1], "the host has not opted in");
    check(viewer.share_outfit(true) && host.share_outfit(true, plain), "one viewer, two wearers");
    play(480);
    check(side[2]->share_outfit(true, dyed) && own == side[2]->outfit(2), "choosing the same picture keeps its handle");
    std::fill_n(dyed.begin(), 4, uint8_t{0});
    std::fill_n(dyed.end() - 4, 4, uint8_t{0});
    for (int i = 0; i < 3; ++i) {
        auto a = side[i]->outfit(0), b = side[i]->outfit(2);
        check(a && *a == plain && b && *b == dyed && !side[i]->outfit(1), "only visible colours in sheet and palette");
    }
    check(!host.outfit(-1) && !host.outfit(4) && !side[3]->outfit(0) && !side[3]->outfit(2), "no drawing outside consent");
    check(!lines[3].pieces[0] && !lines[3].reports[1] && !lines[1].pieces[1], "no pictures to a fourth player or from the viewer");
    check(lines[2].pieces[1] > 4 && lines[1].pieces[0] > 4, "pieces lost on both legs");
    for (int i = 1; i < 4; ++i) {
        auto& line = lines[i];
        check(line.largest <= 1100 && line.pieces[0] + line.reports[0] <= 240, "pictures fit and are paced");
        check(copies[i] == 1 && side[i]->frame() > 200, "all play on during sharing");
    }
    const auto old = lines[2].offer[1];
    if (old.empty()) return check(false, "no guest offer");
    lines[2].quiet = true;
    for (int i = 0; i < 13; ++i) {
        lines[2].to[0].push_back({tick, old});
        play(10);
    }
    check(side[2]->silent() && !host.outfit(2) && !viewer.outfit(2), "picture messages cannot keep a place alive");
    lines[2].quiet = false;
    play(480);
    check(!side[2]->gone() && copies[2] == 2 && copies[1] == 1, "only the returning guest gets a new copy");
    check(viewer.outfit(2) && *viewer.outfit(2) == dyed, "share again after a new copy");

    side[2]->share_outfit(false);
    check(!side[2]->outfit(0) && !side[2]->outfit(2), "opting out clears both pictures here");
    play(90);
    check(!host.outfit(2) && !viewer.outfit(2) && viewer.outfit(0), "the host passes the withdrawal on");
    side[2]->share_outfit(true, plain);
    play(240);
    check(viewer.outfit(2) && *viewer.outfit(2) == plain, "a new choice after opting out");
    host.part(2);
    side[2].reset();
    lines[2] = {};
    play(90);
    check(!host.outfit(2) && !viewer.outfit(2), "a guest leaves with the drawing");
    join(2);
    play(90);
    lines[2].to[0].push_back({tick, old});
    play(90);
    check(!lines[2].pieces[0] && !host.outfit(2), "an old yes cannot give a new guest pictures");

    // Hold back this guest's drawing while trying damaged pieces on the same line.
    auto& line = lines[2];
    line.hold = true;
    side[2]->share_outfit(true, plain);
    play(120);
    if (line.held.empty() || line.held.front().size() < 30) return check(false, "no drawing to test");
    auto inject = [&](Block packet) {
        packet.resize(packet.size() - 4);
        sets::put(packet, crc32({packet.data(), packet.size()}));
        line.to[0].push_back({tick, std::move(packet)});
    };
    auto claim = line.offer[1];
    if (claim.size() < 15 + 3 * 37 + 4) return check(false, "no report of the new drawing");
    // Each place has a row in a report. A guest may only fill in their own drawing.
    std::copy_n(claim.begin() + 15 + 2 * 37, 4, claim.begin() + 15 + 37);
    inject(claim);
    for (auto piece : line.held) {
        piece[6] = 1;
        inject(piece);
    }
    for (int at : {22, 23, 24}) {
        auto bad = line.held.front();
        bad[at] = 255;
        inject(bad);
    }
    auto damaged = line.held.front();
    damaged.back() ^= 1;
    line.to[0].push_back({tick, damaged});
    auto short_stream = line.held.front();
    short_stream.resize(19);
    sets::put(short_stream, 4);
    short_stream.resize(25 + 4 + 4);
    inject(short_stream);
    play(60);
    check(!host.outfit(1) && !host.outfit(2) && !viewer.outfit(2), "a broken or misplaced picture never travels further");
    line.hold = false;
    side[2]->share_outfit(true, dyed);
    play(480);
    check(viewer.outfit(2) && *viewer.outfit(2) == dyed && copies[2] == 3, "a new drawing works on the same line");
    side[2]->share_outfit(true);
    play(90);
    check(!viewer.outfit(2) && side[2]->outfit(0), "a wearer can become a viewer");
    for (size_t size : {Packets::kOutfitSheet - 1, Packets::kOutfitSheet + 1, Packets::kOutfitSheet + Packets::kOutfitPalette + 1})
        check(!host.share_outfit(true, Block(size)) && !host.outfit(0), "reject any other sheet size");
    play(90);
    check(!viewer.outfit(0) && !side[2]->outfit(0), "the host has stopped sharing");
}

// The host waits for the first buttons of whoever has a new copy and says nothing until then. So the guest must not wait for a word of the host, at the beginning and later on
void slow_copy(int ticks) {
    Line line;
    Packets host(std::make_unique<End>(line, 0), true, 0), guest(std::make_unique<End>(line, 1), false, 0);
    int copies = 0, busy = 0;
    for (; line.tick < 3600 && (copies < 2 || guest.frame() < 200); ++line.tick) {
        host.step(line.tick / 60.0);
        if (host.wants_game()) host.give_game(Block(280000, 11));
        if (host.ready()) {
            host.finish({});
            if (host.frame() == 100) host.resend_game();
        }
        if (line.tick < busy) continue;
        guest.step(line.tick / 60.0);
        if (guest.has_game()) {
            guest.take_game();
            ++copies;
            busy = line.tick + ticks;
        } else if (guest.ready()) guest.finish({});
    }
    check(!host.gone() && !guest.gone() && copies == 2 && guest.frame() == 200, "a device that needs " + std::to_string(ticks) + " ticks for a copy: " +
        std::to_string(copies) + " copies, step " + std::to_string(guest.frame()));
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
    coming_back(false, 90);
    coming_back(true, 90);
    for (int ticks : {24, 36, 120, 900}) slow_copy(ticks);
    late_wake();
    outfits(false);
    outfits(true);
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
