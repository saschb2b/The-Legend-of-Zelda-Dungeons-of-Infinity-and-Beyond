#include "view/rampart_stones.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "view/chance.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

using Stones = RampartStones;

// From dark to light: the colours that the game's own wall has
constexpr uint32_t kStone[] = {0x383028, 0x605840, 0x787058, 0xa09878, 0xc0b088, 0xe0d0c0, 0xf8f8f0};
constexpr uint32_t kMoss[] = {0x344034, 0x396339, 0x586848}, kDark = 0x060405;
constexpr int kTones = static_cast<int>(std::size(kStone));
constexpr int kFirstMoss = kTones, kGap = kFirstMoss + static_cast<int>(std::size(kMoss));  // the same numbers go on with it, and then with a deep gap

constexpr int kFaceTop = Stones::kDeep + Stones::kCoping;  // the first row of courses

// Every wall has its own stones.
enum Which { kFrontStones = 300, kSideStones = 320, kTowerStones = 340, kWalkStones = 360, kFloorStones = 370, kMerlonStones = 380 };

// The columns of the joints in a course that is so long. The first one lies left of it.
std::vector<int> joints_of(int which, int course, int long_, int least, int most) {
    std::vector<int> joints{-1 - static_cast<int>(chance(course, 0, which) * least)};
    for (int number = 1; joints.back() < long_; number++) {
        joints.push_back(joints.back() + least + static_cast<int>(chance(course, number, which) * (most - least + 1)));
    }
    return joints;
}

constexpr int kShortest = 8, kLongest = 13;               // stones of the wall,
constexpr int kPlinthShortest = 14, kPlinthLongest = 20;  // of its plinth,
constexpr int kKerb = 16;                                 // and of its coping, which are all alike

// A part of the picture, as numbers of tones.
class Part {
public:
    explicit Part(const Area& area) : area_(area), tones_(static_cast<size_t>(area.width * area.height), 2) {}

    int width() const { return area_.width; }
    int height() const { return area_.height; }
    const Area& area() const { return area_; }
    int& at(int x, int y) { return tones_[static_cast<size_t>(y * area_.width + x)]; }
    int at(int x, int y) const { return tones_[static_cast<size_t>(y * area_.width + x)]; }
    bool has(int x, int y) const { return x >= 0 && y >= 0 && x < area_.width && y < area_.height; }
    void put(int x, int y, int tone) {
        if (has(x, y)) at(x, y) = tone;
    }
    // Darker or lighter by some steps, but never all black. Moss stays as it is.
    void shift(int x, int y, int by, int least = 0) {
        if (has(x, y) && at(x, y) < kTones) at(x, y) = std::clamp(at(x, y) + by, std::min(least, at(x, y)), kTones - 1);
    }

private:
    const Area area_;
    std::vector<int> tones_;
};

// One stone, with its joint to the right and below it.
void lay_stone(Part& part, int left, int top, int wide, int high, int tone, int number, int which) {
    const auto roll = [&](int what) { return chance(left * 7 + number, top, which + what); };
    const bool lit = roll(1) < 0.62, worn = roll(2) < 0.45;
    const int chipped = static_cast<int>(roll(3) * 9);  // which corner is broken off, mostly none
    for (int y = 0; y < high; y++) {
        for (int x = 0; x < wide; x++) {
            const bool right = x == wide - 1, below = y == high - 1;
            int here = tone;
            if (right || below) here = right && below ? 0 : 1;
            else if (y == 0 && lit && x < wide - 2) here = tone + 1;
            else if (x == 0 && roll(4) < 0.35) here = tone + 1;
            else if (y == high - 2 && worn && x > static_cast<int>(roll(5) * 4)) here = tone - 1;
            else if (chance(left + x, top + y, which + 6) > 0.95) here = tone - 1;
            const bool corner = (x == 0 || x == wide - 2) && (y == 0 || y == high - 2);
            if (corner && chipped == (x == 0 ? 0 : 1) + (y == 0 ? 0 : 2)) here = 1;
            part.put(left + x, top + y, std::max(here, 0));
        }
    }
}

void lay_course(Part& part, int top, int high, const std::vector<int>& joints, int which) {
    for (size_t i = 0; i + 1 < joints.size(); i++) {
        const int number = static_cast<int>(i);
        const double colour = chance(number, top, which + 7);
        const int tone = colour < 0.12 ? 1 : colour < 0.42 ? 3 : 2;
        lay_stone(part, joints[i] + 1, top, joints[i + 1] - joints[i], high, tone, number, which);
    }
}

// The coping, seen from above and from the front.
void lay_coping(Part& part, int which) {
    for (int x = 0; x < part.width(); x++) {
        const bool joint = x % kKerb == kKerb - 1;
        for (int y = 0; y < kFaceTop; y++) {
            constexpr int kTone[kFaceTop] = {2, 2, 3, 2, 3, 3, 4, 3, 2, 1};
            int tone = kTone[y];
            if (joint) tone = y < Stones::kDeep ? 2 : 1;
            else if (chance(x, y, which + 8) > 0.92) tone--;
            else if (x % kKerb == 0 && y >= Stones::kDeep && y < Stones::kDeep + 3) tone++;
            part.put(x, y, tone);
        }
        // Its shadow on the stones below it
        part.shift(x, kFaceTop, -1);
        if (chance(x, 0, which + 9) < 0.35) part.shift(x, kFaceTop + 1, -1, 1);
    }
}

void lay_wall(Part& part, int courses, int which) {
    for (int course = 0; course < courses; course++) {
        lay_course(part, kFaceTop + course * Stones::kCourse, Stones::kCourse, joints_of(which, course, part.width(), kShortest, kLongest), which);
    }
    const int slope = kFaceTop + courses * Stones::kCourse;
    const std::vector<int> joints = joints_of(which, courses, part.width(), kPlinthShortest, kPlinthLongest);
    lay_course(part, slope + Stones::kSlope, Stones::kPlinth, joints, which);
    for (int x = 0; x < part.width(); x++) {
        const bool joint = std::find(joints.begin(), joints.end(), x) != joints.end();
        part.put(x, slope, joint ? 1 : 2);
        part.put(x, slope + 1, joint ? 2 : chance(x / 3, 1, which + 8) < 0.7 ? 3 : 2);
    }
    lay_coping(part, which);
}

// Rain has run down from the coping, and what is close to the ground stays wet. There grows moss, most of it in the joints.
void weather(Part& part, int which) {
    const SoftNoise streaks(which + 11), damp(which + 14);
    const int ledge = part.height() - Stones::kPlinth - Stones::kSlope;
    for (int x = 0; x < part.width(); x++) {
        const double run = streaks.at(x * 2.6 + 40, 8);
        const int until = kFaceTop + static_cast<int>((run - 0.55) * 60 + chance(x, 3, which + 12) * 4);
        for (int y = kFaceTop; y < part.height(); y++) {
            const int low = part.height() - 1 - y;
            const bool joint = part.at(x, y) < 2;
            if (run > 0.60 && y < until) part.shift(x, y, -1, 1);
            if (low < 2 || (low < 6 && streaks.at(x * 1.8, y * 2.0 + 90) > 0.62)) part.shift(x, y, -1, 1);
            const double wet = damp.at(x * 2.2, y * 3.0) + 0.16 * chance(x, y, which + 13) + (joint ? 0.14 : 0) - low * 0.024;
            if (low < 16 && wet > 0.74) part.put(x, y, kFirstMoss + (joint || low < 2 ? 0 : wet > 0.86 ? 1 : 2));
        }
        // Most of it lies on the ledge of the plinth, and hangs over that.
        const double lies = damp.at(x * 3.1 + 30, 120);
        for (int y = ledge; lies > 0.56 && y < ledge + 1 + static_cast<int>((lies - 0.5) * 8 + chance(x, 4, which + 12) * 2); y++) {
            part.put(x, y, kFirstMoss + (y == ledge ? 1 : chance(x, y, which + 12) < 0.5 ? 1 : 2));
        }
        // A little of it hangs over the coping.
        const double edge = damp.at(x * 2.2 + 90, 200);
        for (int y = Stones::kDeep; edge > 0.74 && y < Stones::kDeep + 1 + static_cast<int>(edge * 2 + chance(x, 2, which + 12) * 3); y++) {
            part.put(x, y, kFirstMoss + (y % 2 ? 1 : 2));
        }
    }
}

void darken_threads(Part& front) {
    for (const Stones::Thread& thread : Stones::threads()) {
        for (size_t i = 0; i + 1 < thread.size(); i++) {
            const Stones::Place &from = thread[i], &to = thread[i + 1];
            const int steps = std::max(std::abs(to.across - from.across), std::abs(to.row - from.row));
            for (int step = 0; step < steps; step++) {
                const int x = from.across + (to.across - from.across) * step / steps, y = from.row + (to.row - from.row) * step / steps;
                for (int beside = -1; beside <= 1; beside++) front.shift(x + beside, y, -1, 1);
            }
        }
    }
}

constexpr int kGivesWay = 200;  // the column of the front in the middle of the cracked place

// One crack from place to place, half as wide as that at each of them.
struct Crack {
    double across, row, half;
};
using Cracks = std::vector<std::vector<Crack>>;

// Broken edges are light where they look up.
void open_cracks(Part& front, const Cracks& cracks) {
    constexpr double kHigh = 1.8;  // a row is higher than wide on the wall
    for (int y = kFaceTop; y < front.height(); y++) {
        for (int x = Stones::kBreachFrom; x < Stones::kBreachFrom + Stones::kBreach.width; x++) {
            // How far the edge is, and whether the crack lies above or left of it.
            double out = 100;
            bool is_after = false;
            for (const std::vector<Crack>& crack : cracks) {
                for (size_t i = 0; i + 1 < crack.size(); i++) {
                    const Crack &from = crack[i], &to = crack[i + 1];
                    const double wide = to.across - from.across, high = (to.row - from.row) * kHigh, right = x + 0.5 - from.across, down = (y + 0.5 - from.row) * kHigh;
                    const double part = std::clamp((right * wide + down * high) / (wide * wide + high * high), 0.0, 1.0);
                    const double off_right = right - wide * part, off_down = down - high * part, far = std::hypot(off_right, off_down) - (from.half + (to.half - from.half) * part);
                    if (far >= out) continue;
                    out = far;
                    is_after = off_right + off_down > 0;
                }
            }
            out += 0.9 * (chance(x, y, kFrontStones + 19) - 0.5);
            if (out < 0.2) front.put(x, y, kGap);
            else if (out < 1.2) front.shift(x, y, is_after ? 1 : -1, 1);
        }
    }
}

// Where the wall gives way later the stones have already moved. The game draws a sign there: a crack comes down from above and runs around a piece of
// the wall, and from this two short ones go on down to the ground. Ours follow the joints, and they are larger, because this is the goal that one
// sees from the title on, far away between two torches.
void crack(Part& front) {
    const std::vector<Crack> west{{203, 15, 2.0}, {197, 16.4, 1.5}, {195, 20, 1.3}, {193, 22, 1.9}, {187, 22.6, 1.6}, {185, 27, 1.5}, {182, 28.6, 1.9}, {183, 33, 2.1}};
    const std::vector<Crack> east{{203, 15, 2.0}, {209, 16.4, 1.4}, {211, 20, 1.2}, {212, 22.2, 1.7}, {217, 23, 1.1}, {217, 27.5, 1.2}, {220, 28.8, 1.7}, {217, 33.5, 1.4}};
    const std::vector<Crack> below{{183, 33, 1.6}, {190, 34.6, 0.9}, {197, 33.4, 1.4}, {205, 34.8, 0.7}, {211, 33.4, 1.1}, {217, 33.5, 1.3}};
    // The piece has sunk back a little.
    for (int y = 15; y < 34; y++) {
        for (int x = 182; x < 220; x++) {
            const auto end_of = [&](const std::vector<Crack>& crack) {
                for (size_t i = 0; i + 1 < crack.size(); i++) {
                    if (y + 0.5 < crack[i + 1].row) return crack[i].across + (crack[i + 1].across - crack[i].across) * (y + 0.5 - crack[i].row) / (crack[i + 1].row - crack[i].row);
                }
                return crack.back().across;
            };
            if (x + 0.5 <= end_of(west) || x + 0.5 >= end_of(east)) continue;
            if (front.at(x, y) < kTones) front.shift(x, y, -1, 0);
            else front.put(x, y, chance(x, y, kFrontStones + 20) < 0.4 ? 1 : kFirstMoss);
        }
    }
    open_cracks(front, {
        {{200, 10, 0.4}, {202, 12.4, 1.1}, {199, 13.4, 1.0}, {203, 15, 1.9}},
        west, east, below,
        {{183, 33, 1.7}, {180, 36, 1.1}, {181, 39, 0.5}},
        {{217, 33.5, 1.6}, {220, 36, 1.0}, {219, 39, 0.4}},
        {{209, 16.4, 0.7}, {215, 16.2, 0.3}},
        {{187, 22.6, 0.7}, {181, 22.2, 0.3}},
        {{185, 27, 1.0}, {192, 28.4, 0.7}, {195, 31, 0.2}},
    });
}

// The same place after a bomb. The stones have fallen out, and the hole has the outline that the game gives it: widest below its lintel and narrow at
// its foot, where one sees a little of the floor behind it.
void blow_open(Part& breach, Part front) {
    struct Row {
        int left, right;  // from the middle: the first column of the hole, and the one after its last
    };
    constexpr int kTop = 17;  // its first row in the front
    constexpr Row kRows[] = {{-9, 8}, {-10, 11}, {-12, 11}, {-12, 13}, {-13, 13}, {-15, 14}, {-16, 15}, {-15, 16}, {-14, 14}, {-13, 14}, {-12, 12},
                             {-11, 11}, {-10, 10}, {-10, 10}, {-9, 10}, {-9, 9}, {-10, 9}, {-10, 10}, {-9, 10}, {-9, 10}, {-10, 11}, {-10, 11}};
    static_assert(kTop + static_cast<int>(std::size(kRows)) == Stones::kFront.height);
    static_assert(kTop + 2 + Stones::kHoleHigh + 1 == Stones::kFront.height);  // two rows of the slope are only one high
    open_cracks(front, {
        {{206, 11, 0.6}, {202, 14, 1.0}, {205, 18, 1.6}},
        {{190, 20, 1.0}, {186, 18, 0.7}, {183, 19, 0.3}},
        {{186, 25, 1.0}, {182, 28, 0.8}, {184, 32, 0.6}, {181, 35, 0.3}},
        {{214, 24, 1.1}, {219, 26, 0.7}, {218, 30, 0.5}, {221, 33, 0.3}},
        {{209, 34, 0.8}, {213, 36, 0.5}, {215, 39, 0.3}},
    });
    constexpr int kMiddle = kGivesWay - Stones::kBreachFrom;
    for (int y = 0; y < breach.height(); y++) {
        for (int x = 0; x < breach.width(); x++) breach.put(x, y, front.at(Stones::kBreachFrom + x, kFaceTop + y));
    }
    // A stone of the lintel hangs lower than the others.
    const auto is_open = [&](int x, int row) {
        if (row < kTop || row >= Stones::kFront.height || (row < kTop + 2 && x > -4 && x < 4)) return false;
        const Row& there = kRows[row - kTop];
        return x >= there.left && x < there.right;
    };
    for (int row = kTop; row < Stones::kFront.height; row++) {
        const int low = Stones::kFront.height - 1 - row;
        for (int x = -20; x < 20; x++) {
            if (!is_open(x, row)) {
                if (is_open(x - 1, row) || is_open(x + 1, row) || is_open(x, row + 1)) breach.shift(kMiddle + x, row - kFaceTop, -1, 1);
                continue;
            }
            // How thick the wall is: broken stone at both sides, on which the light of the torches falls. The lintel is dark from below.
            const Row& there = kRows[row - kTop];
            const int deep = std::min(x - there.left, there.right - 1 - x);
            int tone = kGap;
            if (!is_open(x, row - 1)) tone = 0;
            else if (deep == 0) tone = row % Stones::kCourse == 3 ? 1 : 4;
            else if (deep == 1) tone = 2;
            else if (deep == 2 && chance(x, row, kFrontStones + 17) < 0.5) tone = 0;
            // The floor
            else if (low < 4 && std::abs(2 * x + 1) < 19 - low * 4) tone = low < 2 ? 2 : low < 3 ? 1 : 0;
            breach.put(kMiddle + x, row - kFaceTop, tone);
        }
    }
    // What fell down and stayed
    const int foot = breach.height();
    lay_stone(breach, kMiddle - 12, foot - 5, 7, 5, 3, 1, kFrontStones + 18);
    lay_stone(breach, kMiddle - 7, foot - 3, 5, 3, 2, 2, kFrontStones + 18);
    lay_stone(breach, kMiddle + 7, foot - 4, 6, 4, 3, 3, kFrontStones + 18);
}

// Large slabs, worn by those who walk there. All around they go on at the other side.
void lay_slabs(Part& part, int which) {
    constexpr int kDeepSlab = 8;
    for (int y = 0; y < part.height(); y++) {
        const int row = y / kDeepSlab, from = static_cast<int>(chance(row, 0, which) * 7), other = from + 12 + static_cast<int>(chance(row, 1, which) * 8);
        for (int x = 0; x < part.width(); x++) {
            const bool joint = y % kDeepSlab == kDeepSlab - 1 || x == from || x == other;
            const int number = x > from && x <= other ? 1 : 0;
            int tone = chance(row, number, which + 2) < 0.35 ? 3 : 2;
            if (joint) tone = 1;
            else if (y % kDeepSlab == 0 && chance(x, y, which + 3) < 0.7) tone++;
            else if (chance(x, y, which + 4) > 0.93) tone--;
            part.put(x, y, tone);
        }
    }
}

// The tower's floor: slabs with a gutter around them.
void lay_floor(Part& part, int which) {
    lay_slabs(part, which);
    const double middle = part.width() / 2.0;
    for (int y = 0; y < part.height(); y++) {
        for (int x = 0; x < part.width(); x++) {
            const double far = std::hypot(x + 0.5 - middle, y + 0.5 - middle);
            if (far > middle - 5) part.put(x, y, far < middle - 4 ? 0 : 2);
        }
    }
}

// Its corners are of long and short stones in turns.
void lay_buttress(Part& part, int which) {
    for (int y = 0; y < Stones::kButtressCap; y++) {
        for (int x = 0; x < part.width(); x++) part.put(x, y, chance(x / 2, y, which + 9) < 0.35 ? kFirstMoss + 1 : y == Stones::kButtressCap - 1 || x == 0 ? 3 : 2);
    }
    const int wide = part.width(), plinth = part.height() - Stones::kPlinth;
    int course = 0;
    for (int top = Stones::kButtressCap; top < plinth; top += Stones::kCourse, course++) {
        const int first = course % 2 ? 5 : 7;
        const int high = std::min(Stones::kCourse, plinth - top);
        lay_stone(part, 0, top, first, high, 3, course, which);
        lay_stone(part, first, top, wide - first + 1, high, 2, course + 9, which);
    }
    lay_stone(part, 0, plinth, wide + 1, Stones::kPlinth, 2, 20, which);
    for (int x = 0; x < wide; x++) {
        part.shift(x, Stones::kButtressCap, -1);
        part.shift(x, part.height() - 1, -1);
        if (chance(x, 0, which + 10) < 0.6) part.put(x, plinth - 1 + static_cast<int>(chance(x, 1, which + 10) * 3), kFirstMoss + 1);
        if (chance(x, 2, which + 10) < 0.5) part.put(x, part.height() - 1 - static_cast<int>(chance(x, 3, which + 10) * 4), kFirstMoss);
    }
}

void lay_merlon(Part& part, int which) {
    const int joint = 4 + static_cast<int>(chance(0, 0, which) * 4);
    lay_stone(part, 0, 1, part.width() + 1, 4, 3, 0, which);
    lay_stone(part, 0, 5, joint, 5, 2, 1, which);
    lay_stone(part, joint, 5, part.width() - joint + 1, 5, chance(1, 0, which) < 0.5 ? 3 : 2, 2, which);
    for (int x = 0; x < part.width(); x++) {
        part.put(x, 0, 4);
        part.shift(x, part.height() - 1, -1);
        if (chance(x / 3, 3, which) < 0.25) {
            for (int y = 0; y < 1 + static_cast<int>(chance(x, 4, which) * 3); y++) part.put(x, y, kFirstMoss + (y ? 1 : 2));
        }
    }
    for (int y = 1; y < part.height(); y++) part.shift(part.width() - 1, y, -1, 1);
}

void lay_merlon_top(Part& part, int which) {
    for (int y = 0; y < part.height(); y++) {
        for (int x = 0; x < part.width(); x++) {
            int tone = y == part.height() - 1 || x == 0 ? 4 : 3;
            if (chance(x, y, which + 5) > 0.90) tone--;
            const double far = std::hypot(x - part.width() * chance(0, 1, which + 6), y - part.height() * chance(0, 2, which + 6));
            if (far + 2.2 * chance(x, y, which + 7) < 3.4) tone = kFirstMoss + (chance(x, y, which + 6) < 0.4 ? 1 : 2);
            part.put(x, y, tone);
        }
    }
}

// Two columns through which someone may look out, and the frame around them.
void cut_slit(Part& part, int x, int y, int high) {
    for (int row = -1; row <= high; row++) {
        for (int column = -1; column <= 2; column++) {
            const bool inside = row >= 0 && row < high && column >= 0 && column < 2;
            part.put(x + column, y + row, inside ? 0 : row < 0 ? 1 : row == high ? 4 : column < 0 ? 1 : 3);
        }
    }
}

class Painter {
public:
    Painter() : picture_{Stones::kWidth, Stones::kHeight, std::vector<uint8_t>(static_cast<size_t>(Stones::kWidth * Stones::kHeight) * 4)} {}

    // Around it, it goes on for some pixels: with its own other side, or as it ends.
    void show(const Part& part, bool begins_again = false) {
        const auto place = [&](int at, int length) { return begins_again ? (at + length) % length : std::clamp(at, 0, length - 1); };
        for (int y = -Stones::kMargin; y < part.height() + Stones::kMargin; y++) {
            for (int x = -Stones::kMargin; x < part.width() + Stones::kMargin; x++) {
                const int tone = part.at(place(x, part.width()), place(y, part.height()));
                const uint32_t colour = tone < kTones ? kStone[tone] : tone == kGap ? kDark : kMoss[tone - kFirstMoss];
                uint8_t* const to = &picture_.rgba[static_cast<size_t>((part.area().y + y) * picture_.width + part.area().x + x) * 4];
                for (int i = 0; i < 3; i++) to[i] = static_cast<uint8_t>(colour >> (16 - 8 * i));
                to[3] = 255;
            }
        }
    }
    Pixels take() { return std::move(picture_); }

private:
    Pixels picture_;
};

}  // namespace

// They start at joints of the highest course, and go on at the nearest one of the next.
std::vector<RampartStones::Thread> RampartStones::threads() {
    constexpr int kFurthest = 5;
    constexpr double kMany = 0.55;  // of the joints have one
    std::vector<Thread> threads;
    std::vector<int> joints[kWall + 1];
    for (int course = 0; course <= kWall; course++) {
        joints[course] = course < kWall ? joints_of(kFrontStones, course, kFront.width, kShortest, kLongest)
                                        : joints_of(kFrontStones, course, kFront.width, kPlinthShortest, kPlinthLongest);
    }
    for (size_t i = 0; i < joints[0].size(); i++) {
        if (chance(static_cast<int>(i), 1, kFrontStones + 15) > kMany) continue;
        int x = joints[0][i];
        Thread thread{{x, kFaceTop - 1}};
        for (int course = 1; course <= kWall; course++) {
            const int row = kFaceTop + course * kCourse - 1;
            const auto near = std::min_element(joints[course].begin(), joints[course].end(), [&](int a, int b) { return std::abs(a - x) < std::abs(b - x); });
            thread.push_back({x, row});
            if (std::abs(*near - x) <= kFurthest) x = *near;
            if (x != thread.back().across) thread.push_back({x, row});
        }
        thread.push_back({x, kFront.height});
        if (std::all_of(thread.begin(), thread.end(), [](const Place& place) { return place.across > 1 && place.across < kFront.width - 2; })) threads.push_back(thread);
    }
    return threads;
}

Pixels paint_rampart() {
    Painter painter;

    Part front(Stones::kFront);
    lay_wall(front, Stones::kWall, kFrontStones);
    darken_threads(front);
    weather(front, kFrontStones);
    Part breach(Stones::kBreach);
    blow_open(breach, front);
    painter.show(breach);
    crack(front);
    for (const int x : {16, 50, 119, 154, 244, 279}) cut_slit(front, x, kFaceTop + 5, 9);
    painter.show(front);

    Part side(Stones::kSide);
    lay_wall(side, Stones::kWall, kSideStones);
    weather(side, kSideStones);
    painter.show(side);

    Part tower(Stones::kTower);
    lay_wall(tower, Stones::kTall, kTowerStones);
    weather(tower, kTowerStones);
    cut_slit(tower, 24, kFaceTop + 8, 10);
    painter.show(tower);

    Part walk(Stones::kWalk), floor(Stones::kFloor), buttress(Stones::kButtress);
    lay_slabs(walk, kWalkStones);
    painter.show(walk, true);
    lay_floor(floor, kFloorStones);
    painter.show(floor);
    lay_buttress(buttress, kFloorStones);
    painter.show(buttress);
    for (int kind = 0; kind < Stones::kMerlons; kind++) {
        Area front_area = Stones::kMerlon, top_area = Stones::kMerlonTop;
        front_area.x += kind * Stones::kNextMerlon;
        top_area.x += kind * Stones::kNextMerlon;
        Part merlon(front_area), top(top_area);
        lay_merlon(merlon, kMerlonStones + kind * 16);
        lay_merlon_top(top, kMerlonStones + kind * 16 + 8);
        painter.show(merlon);
        painter.show(top);
    }
    return painter.take();
}

}  // namespace beyond
