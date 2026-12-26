// How well a thumb steers on the glass of a phone: with the D-pad as it was, where nothing gives way, with the one that does while the game is played, and with
// the stick. The thumb is made of numbers. It comes down some millimetres beside what it wants, feels no edge, creeps on while it presses, misses a little
// with each move, and mends that only once it sees the hero go astray.
//
//     test_system_touch_thumb table    says all numbers
//
// All three get the same ways through the same rooms, with the same hands.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "system/touch_controls.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Controls = TouchControls;
const TouchScreen kPhone{2400, 1080, 3, 90, 0, 90, 63};
constexpr float kMillimetre = 160 / 25.4f * 3;  // pixels
constexpr double kPi = 3.14159265358979323846;
constexpr int kTimes = 2;                       // so often in a step the glass says where a finger is
constexpr double kStep = 1000.0 / 60;           // milliseconds

struct Chance {
    uint64_t state = 88172645463325252u;
    double part() {  // 0 to 1
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return static_cast<double>(state >> 11) / 9007199254740992.0;
    }
    double between(double low, double high) { return low + (high - low) * part(); }
    double error(double size) {  // as errors are spread: most of them small, two thirds below `size`
        return size * std::sqrt(-2 * std::log(1 - part())) * std::cos(2 * kPi * part());
    }
};

struct Point {
    double x = 0, y = 0;
    Point operator+(const Point& other) const { return {x + other.x, y + other.y}; }
    Point operator-(const Point& other) const { return {x - other.x, y - other.y}; }
    Point operator*(double times) const { return {x * times, y * times}; }
    double length() const { return std::hypot(x, y); }
};

// Millimetres and milliseconds.
struct Hand {
    const char* name;
    double lands;    // so far beside what it wants it comes down
    double misses;   // the end of a move, in parts of its length
    double creeps;   // in a second, towards where it presses, and about half as much anywhere
};
constexpr Hand kHands[] = {{"a calm hand", 1.5, 0.10, 0.5}, {"most hands", 3, 0.15, 1}, {"a large hand in a hurry", 4.5, 0.20, 1.6}};
constexpr double kPushes = 6.5;    // from the middle of the D-pad or the stick
constexpr double kNotices = 280;   // after this time somebody sees that the hero goes astray,
constexpr double kMendsAgain = 220;  // and after this whether it has helped

enum Way { kFixed, kYields, kStick, kWays };
constexpr const char* kNames[] = {"the D-pad as it was", "the D-pad that gives way", "the stick"};

struct Counts {
    double steps = 0, astray = 0, stands = 0, runs_on = 0;  // steps: all in which he is to go somewhere or to stop, and what comes of them
    double starts = 0, wrong_starts = 0, missed = 0;        // times the thumb comes down
    double turns = 0, turn_time = 0;                        // until he goes the new way
    double begins = 0, begin_time = 0;                      // the same when he has stood still
    double away = 0, lies = 0;                              // how far the thumb is from where it belongs, in all steps in which it lies there
};

// The eight directions, from right over down, and none.
Point way_of(int direction) { return direction < 0 ? Point{} : Point{std::cos(direction * kPi / 4), std::sin(direction * kPi / 4)}; }
uint32_t bits_of(int direction) {
    constexpr uint32_t kRight = Controls::kRight, kDown = Controls::kDown, kLeft = Controls::kLeft, kUp = Controls::kUp;
    constexpr uint32_t kAround[] = {kRight, kRight | kDown, kDown, kDown | kLeft, kLeft, kLeft | kUp, kUp, kUp | kRight};
    return direction < 0 ? 0 : kAround[direction];
}

class Player {
public:
    Player(Way way, const Hand& hand, float size, uint64_t luck) : way_(way), hand_(hand) {
        chance_.state = luck;
        touch_.set_screen(kPhone);
        touch_.show();
        touch_.choose({way == kStick, size, 0.5f});
        say_use();
        const Controls::Shape& pad = touch_.shape(Controls::kPad);
        home_ = {pad.x + pad.width / 2, pad.y + pad.height / 2};
    }

    // One way through a room: so many times he wants to go somewhere else.
    Counts play(int decisions, Chance& ways) {
        for (int i = 0; i < decisions; i++) decide(ways);
        lift();
        return counts_;
    }

private:
    void say_use() {
        touch_.set_use(way_ == kFixed ? Controls::kPage : Controls::kPlay);
        touch_.pieces(time_ / 1000);
    }

    // What he wants next, the same for all three. Straight ways are more common than others, and a turn is often a small one.
    void decide(Chance& ways) {
        const double turn = ways.part(), lasts = 250 + 900 * ways.part() * ways.part() + 200 * ways.part();
        const bool stays = ways.part() < 0.4;  // on the glass, while the hero stands
        int next = -1;
        if (wanted_ < 0 || turn > 0.2) {
            constexpr int kTurns[] = {1, -1, 2, -2, 2, -2, 4, 3, -3};
            next = wanted_ < 0 ? 2 * static_cast<int>(4 * ways.part()) : (wanted_ + kTurns[static_cast<int>(9 * ways.part())] + 8) % 8;
            if (next % 2 == 1 && ways.part() < 0.4) next = (next + 1) % 8;
        }
        const int before = wanted_;
        wanted_ = next;
        since_ = 0;
        is_right_ = false;
        if (next < 0) {
            if (stays) go_to({}); else lift();
        } else if (is_down_) {
            go_to(way_of(next) * kPushes);
        } else {
            land(next, 1);
        }
        counts_.turns += before >= 0 && next >= 0 && before != next;
        counts_.begins += before < 0 && next >= 0;
        for (double passed = 0; passed < lasts; passed += kStep) step(before);
    }

    // Down comes the thumb. On the D-pad it wants to be where it presses, on the stick it only has to be there, and is pushed then.
    void land(int direction, double care) {
        const Point aim = way_ == kStick ? Point{} : way_of(direction) * kPushes;
        const Point error = {chance_.error(hand_.lands * care), chance_.error(hand_.lands * care)};
        at_ = home_ + (aim + error) * kMillimetre;
        believed_ = aim;
        is_down_ = touch_.down(1, static_cast<float>(at_.x), static_cast<float>(at_.y));
        counts_.starts++;
        counts_.missed += !is_down_;
        moves_ = 0;
        first_ = true;
        if (is_down_ && way_ == kStick) go_to(way_of(direction) * kPushes);
    }

    void lift() {
        if (is_down_) touch_.up(1);
        is_down_ = false;
        moves_ = 0;
    }

    // From where he believes the thumb to be to another place, both from the middle.
    void go_to(const Point& place) {
        const Point way = place - believed_;
        const double misses = 0.3 + hand_.misses * way.length();
        goes_ = (way + Point{chance_.error(misses), chance_.error(misses)}) * kMillimetre;
        believed_ = place;
        moves_ = moment_ = (50 + 7 * way.length()) / kStep * kTimes;
    }

    void step(int before) {
        time_ += kStep;
        since_ += kStep;
        for (int i = 0; i < kTimes && is_down_; i++) {
            if (moves_ > 0) {
                const double part = std::min(1.0, moves_) / moment_;
                at_ = at_ + goes_ * part;
                moves_ -= 1;
            }
            const double seconds = kStep / 1000 / kTimes, slip = 0.5 * hand_.creeps * std::sqrt(seconds);
            const Point creeps = way_of(wanted_) * (hand_.creeps * seconds) + Point{chance_.error(slip), chance_.error(slip)};
            at_ = at_ + creeps * kMillimetre;
            touch_.move(1, static_cast<float>(at_.x), static_cast<float>(at_.y));
        }
        const uint32_t held = touch_.take().now, wanted = bits_of(wanted_);
        say_use();
        count(held, wanted, bits_of(before));
        mend(held, wanted);
    }

    void count(uint32_t held, uint32_t wanted, uint32_t before) {
        counts_.steps++;
        if (is_down_) counts_.lies++, counts_.away += (at_ - home_).length() / kMillimetre;
        if (held && first_ && wanted) counts_.wrong_starts += held != wanted, first_ = false;
        if (held && held != wanted && held != before && !(moves_ > 0 && is_between(held, before))) counts_.astray++;
        if (!wanted && held && since_ > 150) counts_.runs_on++;
        if (wanted && !held) counts_.stands++;
        if (!is_right_ && wanted && held == wanted) (before ? counts_.turn_time : counts_.begin_time) += since_, is_right_ = true;
    }

    // A thumb that turns by a right angle comes past the direction between the two. That is no mistake.
    bool is_between(uint32_t held, uint32_t before) const {
        for (int from = 0; from < 8; from++) {
            if (bits_of(from) != before || wanted_ < 0) continue;
            const int turn = (wanted_ - from + 12) % 8 - 4;
            for (int i = 1; i < std::abs(turn) && std::abs(turn) < 4; i++) {
                if (bits_of((from + (turn > 0 ? i : -i) + 8) % 8) == held) return true;
            }
        }
        return false;
    }

    // He sees that the hero goes somewhere else, and pushes to where he wants to have him. If nothing comes of the thumb he sets it down again, with more care.
    void mend(uint32_t held, uint32_t wanted) {
        if (held == wanted) {
            wrong_ = 0;
            return;
        }
        wrong_ += kStep;
        if (wrong_ < kNotices || moves_ > 0) return;
        wrong_ = kNotices - kMendsAgain;
        if (!wanted) return lift();
        if (!is_down_) return land(wanted_, 0.6);
        int goes = -1;
        for (int i = 0; i < 8; i++) if (bits_of(i) == held) goes = i;
        const Point lacks = way_of(wanted_) - way_of(goes);
        const Point believed = believed_;
        go_to(believed_ + lacks * (2.5 / std::max(0.5, lacks.length())));
        believed_ = believed;
    }

    Way way_;
    const Hand& hand_;
    Chance chance_;
    Controls touch_;
    Counts counts_;
    Point home_, at_, goes_;   // pixels
    Point believed_;           // where he thinks the thumb is, from the middle, in millimetres
    double moves_ = 0, moment_ = 1;  // so many moments a move goes on, and how many it has
    double time_ = 0, since_ = 0, wrong_ = 0;
    int wanted_ = -1;
    bool is_down_ = false, is_right_ = false, first_ = false;
};

Counts play_all(Way way, const Hand& hand, float size) {
    Counts all;
    for (uint64_t room = 1; room <= 200; room++) {
        Chance ways;
        ways.state = room * 0x9E3779B97F4A7C15u;
        for (int i = 0; i < 8; i++) ways.part();
        const Counts one = Player(way, hand, size, room * 0xD1B54A32D192ED03u + 11).play(50, ways);
        const double* from = &one.steps;
        double* to = &all.steps;
        for (size_t i = 0; i < sizeof(Counts) / sizeof(double); i++) to[i] += from[i];
    }
    return all;
}

double share(double part, double all) { return 100 * part / std::max(1.0, all); }

}  // namespace

int main(int count, char** arguments) {
    const bool says_all = count > 1 && std::strcmp(arguments[1], "table") == 0;
    const float size = count > 2 ? std::strtof(arguments[2], nullptr) : 1;
    if (says_all) std::puts("                                                   goes astray  stands still    runs on  wrong at the start  came down for nothing  a start takes  a turn takes  from its place");
    for (const Hand& hand : kHands) {
        Counts all[kWays];
        for (int way = 0; way < kWays; way++) {
            all[way] = play_all(static_cast<Way>(way), hand, size);
            const Counts& one = all[way];
            if (says_all) {
                std::printf("%-24s %-25s %5.2f %%  %8.2f %%  %6.2f %%  %17.1f %%  %19.1f %%  %10.0f ms  %9.0f ms  %9.1f mm\n", way == 0 ? hand.name : "", kNames[way], share(one.astray, one.steps),
                            share(one.stands, one.steps), share(one.runs_on, one.steps), share(one.wrong_starts, one.starts), share(one.missed, one.starts),
                            one.begin_time / one.begins, one.turn_time / one.turns, one.away / one.lies);
            }
        }
        const std::string who = std::string(hand.name) + ": ";
        check(all[kYields].astray < all[kFixed].astray, who + "a D-pad that gives way leads astray less often");
        check(all[kYields].missed == 0 && all[kStick].missed == 0, who + "no thumb comes down for nothing");
    }
    return result();
}
