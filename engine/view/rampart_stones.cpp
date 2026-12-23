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
constexpr uint32_t kMoss[] = {0x344034, 0x396339, 0x586848};
constexpr int kTones = static_cast<int>(std::size(kStone));
constexpr int kFirstMoss = kTones;  // the same numbers go on with it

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

// Where the wall gives way later the stones have already moved. The game draws the lowest part of that crack itself.
void crack(Part& front) {
    constexpr int kFoot = Stones::kFront.height;
    constexpr Stones::Place kWays[][5] = {
        {{200, kFoot - 11}, {203, kFoot - 15}, {201, kFoot - 19}, {206, kFoot - 24}, {204, kFoot - 28}},
        {{203, kFoot - 15}, {208, kFoot - 16}, {211, kFoot - 20}, {216, kFoot - 21}, {218, kFoot - 24}},
        {{201, kFoot - 19}, {196, kFoot - 20}, {193, kFoot - 24}, {188, kFoot - 25}, {187, kFoot - 27}},
        {{193, kFoot - 5}, {190, kFoot - 9}, {185, kFoot - 10}, {183, kFoot - 14}, {179, kFoot - 15}},
        {{209, kFoot - 4}, {213, kFoot - 8}, {218, kFoot - 8}, {221, kFoot - 12}, {224, kFoot - 12}},
    };
    for (const auto& way : kWays) {
        for (int i = 0; i < 4; i++) {
            const int across = way[i + 1].across - way[i].across, down = way[i + 1].row - way[i].row, steps = std::max(std::abs(across), std::abs(down));
            for (int step = 0; step <= steps; step++) {
                const int x = way[i].across + across * step / steps, y = way[i].row + down * step / steps;
                front.put(x, y, 0);
                // It is wider further down. The stones beside it lean back or stand out.
                if (y > kFoot - 18 && i < 2) front.put(x + 1, y, 0);
                else if (step % 2) front.shift(x + 1, y, 1);
                front.shift(x - 1, y, -1, 1);
            }
        }
    }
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
                const uint32_t colour = tone < kTones ? kStone[tone] : kMoss[tone - kFirstMoss];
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
