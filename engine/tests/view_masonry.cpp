// How hands have laid the stones of some walls (wall_masonry.cpp): each leans a little to a side of its own, now and then a small one sits in a joint, and no two are of quite
// the same colour, but all are equally light.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/cells.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/stone_shaders.h"
#include "view/wall_courses.h"
#include "view/wall_styles.h"

using namespace beyond;

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kLong = 1600, kNarrow = 6;  // of a wall, and of a stone that is none of the others
constexpr int kBlocks = 2;                   // the course of the highest ones

struct Laid {
    double from = 0, to = 0, back = 0;  // its front between its two edges, and how far behind the foot of the wall it is
    double turned = 0;                  // how much further it stands out for every pixel to its right
    int light = 0;                      // its number for the shader
};

std::vector<Corner> build(int kind, int number, double line = 0) {
    CellGrid grid;
    grid.wall_kind = kind;
    const WallStyle style = wall_style(kind, WallPart::kUpper);
    WallCourses::Run wall;
    wall.to = kLong;
    wall.line = line;
    wall.high = 34;
    wall.own = &style;
    std::vector<Corner> corners;
    WallCourses(grid).add(wall, number, 0, kLong, corners);
    return corners;
}

// The front of every stone of a course. A cut block shows by its light how it lies, so that its row stays straight.
std::vector<Laid> lay(int kind, int number, double line = 0) {
    const std::vector<Corner> corners = build(kind, number, line);
    std::vector<Laid> stones;
    for (size_t i = 0; i + 3 < corners.size(); i += 4) {
        const Corner* const at = &corners[i];  // its foot from the left to the right, and its head back again
        const auto across = [](const Corner& corner) { return static_cast<double>(corner.u) - std::floor(static_cast<double>(corner.u)); };
        const double high = static_cast<double>(at[2].z - at[1].z), wide = static_cast<double>(at[1].x - at[0].x);
        const bool is_front = high > 1.5 && across(at[0]) < 0.45 && across(at[1]) > 0.55 && across(at[1]) - across(at[0]) > 0.2;
        if (!is_front) continue;
        const auto part = [&](int shift) { return (static_cast<int>(at[0].colour >> shift & 255) - 128) / 127.0; };
        const bool by_light = wall_style(kind, WallPart::kUpper).courses[number].cut.firm;
        stones.push_back({static_cast<double>(at[0].x), static_cast<double>(at[1].x), line - static_cast<double>(at[0].y + at[1].y + at[2].y + at[3].y) / 4,
                          by_light ? part(0) / std::max(std::fabs(part(8)), 0.1) : static_cast<double>(at[1].y - at[0].y) / wide, static_cast<int>(at[0].colour >> 24)});
    }
    return stones;
}

void test_lean() {
    for (const int kind : {1, 2}) {
        const std::string name = "kind " + std::to_string(kind);
        const double most = std::tan(static_cast<double>(stone_variety(kind).leans) * kPi / 180);
        int whole = 0, lean = 0, wrong = 0;
        for (const Laid& stone : lay(kind, kBlocks)) whole++, lean += std::fabs(stone.turned) > most * 0.35, wrong += std::fabs(stone.turned) > most * 1.1;
        // The others lean forward or back.
        check(whole > 60 && lean > whole / 2 && !wrong, name + ": " + std::to_string(lean) + " of " + std::to_string(whole) + " stones lean to a side, and " + std::to_string(wrong) + " too much");
        const std::vector<Laid> foot = lay(kind, 0);
        double free = 0;
        for (const Laid& stone : foot) free = std::max(free, std::fabs(stone.turned));
        check(!foot.empty() && free < most * 0.4, name + ": the row at its foot lies nearly even, at most " + std::to_string(free) + " of " + std::to_string(most));
    }
}

void test_wedges() {
    constexpr int kKind = 3;
    const std::vector<Laid> stones = lay(kKind, kBlocks);
    double usual = 0;
    for (const Laid& stone : stones) usual += stone.back / static_cast<double>(stones.size());
    int whole = 0, small = 0, sunk = 0;
    for (const Laid& stone : stones) {
        const bool is_small = stone.to - stone.from < kNarrow;
        whole += !is_small, small += is_small, sunk += is_small && stone.back > usual;
    }
    const double share = small / static_cast<double>(whole), wanted = static_cast<double>(stone_variety(kKind).wedges);
    check(share > wanted * 0.4 && share < wanted * 1.6 && sunk > small * 0.8,
          std::to_string(small) + " small ones sit in the joints of " + std::to_string(whole) + ", " + std::to_string(sunk) + " of them behind the others");
}

// A block is cut: its face is flat, and only a narrow worn edge goes around it. No soft roll, or it is a loaf.
void test_firm() {
    for (const int kind : {1, 2}) {
        const std::vector<Corner> corners = build(kind, kBlocks);
        double flat = 0, all = 0, highest = -1000, lowest = 1000;
        for (size_t i = 0; i + 3 < corners.size(); i += 4) {
            const Corner* const at = &corners[i];
            const double area = std::max(static_cast<double>(at[1].x - at[0].x), 0.0) * std::max(static_cast<double>(at[2].z - at[1].z), 0.0);  // as one sees it from the room
            bool is_even = true;
            for (int j = 1; j < 4; j++) {
                for (const int shift : {0, 8}) is_even = is_even && std::abs(static_cast<int>(at[j].colour >> shift & 255) - static_cast<int>(at[0].colour >> shift & 255)) < 3;
            }
            all += area;
            flat += is_even ? area : 0;
            if (area > 20) highest = std::max(highest, static_cast<double>(at[2].z)), lowest = std::min(lowest, static_cast<double>(at[2].z));
        }
        check(flat > 0.8 * all, "kind " + std::to_string(kind) + ": " + std::to_string(flat / all) + " of a block's face is flat");
        check(highest - lowest < 0.5, "kind " + std::to_string(kind) + ": and a course of them is straight, but for " + std::to_string(highest - lowest));
    }
}

// Cut stone lies as it did.
void test_even() {
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (stone_variety(kind).leans > 0) continue;
        double most = 0;
        const WallStyle style = wall_style(kind, WallPart::kUpper);
        for (int number = 0; number < style.count; number++) {
            if (style.courses[number].cut.shape != StoneCut::kHewn || style.courses[number].cut.bulge > 0) continue;
            for (const Laid& stone : lay(kind, number)) most = std::max(most, std::fabs(stone.turned));
        }
        check(most < 0.03, "kind " + std::to_string(kind) + ": its stones lie even");
    }
}

// Where a mason has cut all stones to one measure none of them stands out. It would look as if somebody had moved it, and behind it is nothing.
void test_flush() {
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!stone_variety(kind).is_cut) continue;
        const WallStyle style = wall_style(kind, WallPart::kUpper);
        int whole = 0;
        double most = 0;
        for (int number = 0; number < style.count; number++) {
            if (style.courses[number].cut.shape != StoneCut::kHewn || style.courses[number].cut.seamless) continue;
            const std::vector<Laid> stones = lay(kind, number);
            double usual = 0;
            for (const Laid& stone : stones) usual += stone.back / static_cast<double>(stones.size());
            for (const Laid& stone : stones) whole++, most = std::max(most, usual - stone.back);
        }
        check(whole > 40 && most < 0.3, "kind " + std::to_string(kind) + ": none of " + std::to_string(whole) + " stones stands out, at most " + std::to_string(most));
    }
}

// And as only their tints tell them apart, none has an outermost one, and two beside each other are neither alike nor far apart.
void test_beside() {
    constexpr double kLoud = 1.12, kAlike = 0.4, kFar = 1.6;
    check(std::string(kOnStone).find("vec2(0.6180340, 0.7548777)") != std::string::npos, "the shader takes a tint from the light of a stone by the same two steps");
    const auto tint = [](const Laid& stone, double step) { return (stone.light * step - std::floor(stone.light * step)) * 2 - 1; };
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!stone_variety(kind).is_cut) continue;
        const WallStyle style = wall_style(kind, WallPart::kUpper);
        double loudest = 0, nearest = 9, farthest = 0;
        std::set<int> lights;
        int pairs = 0;
        for (int which = 0; which < style.count * 6; which++) {
            const int number = which % style.count;
            if (style.courses[number].cut.shape != StoneCut::kHewn || style.courses[number].cut.seamless) continue;
            const std::vector<Laid> stones = lay(kind, number, which / style.count * 8);
            for (size_t i = 0; i < stones.size(); i++) {
                const double one = tint(stones[i], 0.6180340), other = tint(stones[i], 0.7548777);
                lights.insert(stones[i].light);
                loudest = std::max(loudest, std::hypot(one, other));
                if (i == 0) continue;
                const double from = std::hypot(one - tint(stones[i - 1], 0.6180340), other - tint(stones[i - 1], 0.7548777));
                nearest = std::min(nearest, from), farthest = std::max(farthest, from), pairs++;
            }
        }
        const std::string name = "kind " + std::to_string(kind) + ": ";
        check(pairs > 500 && loudest < kLoud, name + "no stone has an outermost tint, the loudest is " + std::to_string(loudest));
        check(nearest > kAlike && farthest < kFar, name + "two beside each other are " + std::to_string(nearest) + " to " + std::to_string(farthest) + " apart");
        check(lights.size() > 12, name + "and there are " + std::to_string(lights.size()) + " of them");
    }
}

double lightness(uint32_t colour) {
    const auto light = [&](int shift) {
        const double part = (colour >> shift & 255) / 255.0;
        return part <= 0.04045 ? part / 12.92 : std::pow((part + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * light(16) + 0.7152 * light(8) + 0.0722 * light(0);
}

void test_tints() {
    const Pixels box = PaintBox::picture();
    const auto colour_of = [&](const Modeller::Paint& paint) {
        const size_t at = static_cast<size_t>(paint.column - static_cast<double>(Props::kOnCanvas)) * 4;
        return static_cast<uint32_t>(box.rgba[at] << 16 | box.rgba[at + 1] << 8 | box.rgba[at + 2]);
    };
    for (int kind = 0; kind < kWallKinds; kind++) {
        const std::string name = "kind " + std::to_string(kind);
        const bool differ = !stone_variety(kind).is_even();
        const Modeller::Paint own = own_paint(kind);
        std::set<uint32_t> colours;
        double most = 0;
        bool is_marked = true;
        for (int i = 0; i < 100; i++) {
            const Modeller::Paint paint = tinted(kind, own, i / 100.0);
            colours.insert(colour_of(paint));
            most = std::max(most, std::fabs(lightness(colour_of(paint)) / lightness(colour_of(own)) - 1));
            is_marked = is_marked && std::fabs(std::fmod(paint.column, 1) - std::fmod(own.column, 1)) < 1e-6 && paint.row == own.row;
        }
        check(colours.size() == (differ ? static_cast<size_t>(PaintBox::kTints + 1) : 1u), name + ": " + std::to_string(colours.size()) + " tints");
        check(most < 0.06, name + ": equally light, but for " + std::to_string(most));
        check(is_marked, name + ": and all are known as stone of that wall");
        const Modeller::Paint joint = wall_paint(kind, 0);
        check(own_tone(kind, 2) == 0 || tinted(kind, joint, 0.9).column == joint.column, name + ": the dark of its joints stays as it is");
    }
}

}  // namespace

int main() {
    test_lean();
    test_wedges();
    test_firm();
    test_even();
    test_flush();
    test_beside();
    test_tints();
    return result();
}
