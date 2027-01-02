// The doors of a dungeon as bodies, and what is made like them: frames and leaves, posts, rails, low walls, cells, the borders of platforms and the rims of
// holes. Every kind of dungeon has all of them, and they leave free where one walks.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "view/borders.h"
#include "view/carvings.h"
#include "view/door_frames.h"
#include "view/door_leaves.h"
#include "view/jails.h"
#include "view/paint_box.h"
#include "view/parapets.h"
#include "view/posts.h"
#include "view/props.h"
#include "view/rails.h"
#include "view/rims.h"
#include "view/wall_styles.h"
#include "view_bodies.h"

using namespace beyond;

namespace {

constexpr WallFrame::Side kSides[] = {WallFrame::kNorth, WallFrame::kSouth, WallFrame::kWest, WallFrame::kEast};

void test_frames() {
    constexpr DoorLook kLooks[] = {DoorLook::kFramed, DoorLook::kExit, DoorLook::kBlown, DoorLook::kBreach};
    // On a low wall all of it begins behind the feet of whoever stands before that.
    constexpr Bounds kHigh{{-5.5, -5, -2}, {37.5, 7, 36}}, kLow{{-5.5, -28.5, -2.5}, {37.5, -0.5, 16}};
    constexpr Bounds kOpening{{9.5, -30, 1}, {22.5, 30, 21}}, kOverFloor{{9.5, -14, 0.5}, {22.5, 30, 40}};
    Verdict piers, lintels;
    for (int at = 0; at < kFloorKinds * 4 * 2 * 4; at++) {
        const DoorFrame frame{at / 32, kLooks[at / 8 % 4], at / 4 % 2 != 0, kSides[at % 4]};
        const bool south = frame.side == WallFrame::kSouth;
        const auto add_piers = [&](Modeller& to) { build_door_piers(to, frame); };
        const auto add_lintel = [&](Modeller& to) { build_door_lintel(to, frame); };
        const Corners fine = build(true, add_piers), over = build(true, add_lintel);
        piers.add(fine, build(false, add_piers), south ? kLow : kHigh);
        lintels.add(over, build(false, add_lintel), south ? kLow : kHigh);
        piers.free = piers.free && kOpening.are_free(fine);
        // The lintel of a low wall lies at its outer edge, so that whoever goes through is seen up to there.
        lintels.free = lintels.free && (south ? kOverFloor : kOpening).are_free(over);
    }
    piers.tell("piers beside its doors", 1200);
    lintels.tell("lintels over them", 1200);
    check(piers.free && lintels.free, "and between them the way is free");
}

// How much light a corner gives back, from 0 to 1
double shown(const Corner& corner, const Pixels& box) {
    const size_t at = static_cast<size_t>(corner.u - Props::kOnCanvas) * 4;
    const double light = (corner.colour >> 16 & 255) / 255.0;
    const auto part = [&](size_t channel) {
        const double value = box.rgba[at + channel] / 255.0 * light;
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * part(0) + 0.7152 * part(1) + 0.0722 * part(2);
}

// One finds a door because its frame stands out from the wall that it is in. In a dark room it is of the very stone of that wall, and so is what is left around a hole.
void test_contrast() {
    constexpr int kSand = 6;
    constexpr double kMore = 1.5, kLess = 0.67;
    const Pixels box = PaintBox::picture();
    const auto piers = [](const DoorFrame& frame) { return build(true, [&](Modeller& to) { build_door_piers(to, frame); }); };
    const auto middle = [&](const Corners& corners) {
        std::vector<double> lights;
        for (const Corner& corner : corners) lights.push_back(shown(corner, box));
        std::nth_element(lights.begin(), lights.begin() + static_cast<std::ptrdiff_t>(lights.size() / 2), lights.end());
        return lights[lights.size() / 2];
    };
    const auto is_of_wall = [](const Corners& corners, int kind) {
        return std::all_of(corners.begin(), corners.end(), [&](const Corner& corner) {
            const int colour = static_cast<int>(corner.u - Props::kOnCanvas) / PaintBox::kField;
            return colour == PaintBox::of_wall(kind, 0) || colour == PaintBox::of_wall(kind, own_tone(kind, 2));
        });
    };
    double least = 9, most = 0;
    bool same = true;
    for (int at = 0; at < kFloorKinds * 4; at++) {
        DoorFrame lit{at / 4, DoorLook::kFramed, false, kSides[at % 4]}, dark = lit, hole = lit;
        if (!kOfTheWall[lit.kind]) continue;
        dark.dark = true;
        hole.look = DoorLook::kBlown;
        same = same && is_of_wall(piers(dark), lit.kind) && is_of_wall(piers(hole), lit.kind);
        const double times = middle(piers(lit)) / middle(piers(dark));
        if (lit.kind == kSand && lit.side != WallFrame::kSouth) most = std::max(most, times);
        else least = std::min(least, times);
    }
    check(least > kMore, "a frame gives back " + std::to_string(least) + " times as much light as the stone of its wall");
    check(most < kLess, "and in the pale wall over the sand " + std::to_string(most) + " times");
    check(same, "in a dark room it is of that stone, and so is what is left around a hole");
}

// A pair of narrow, dressed jambs under the peaks. The old rubble reached over four pixels into the room
// and stood in front of the floor when the eye looked back over a doorway.
void test_rock_door() {
    constexpr int kMoldorm = 10;
    constexpr Bounds kPassage{{5.6, -5, -1}, {26.4, 5, 24}};
    for (const bool fine : {false, true}) {
        const DoorFrame frame{kMoldorm, DoorLook::kFramed, false, WallFrame::kNorth};
        const Corners piers = build(fine, [&](Modeller& to) { build_door_piers(to, frame); });
        const auto beside = [&](double x) {
            return std::any_of(piers.begin(), piers.end(), [&](const Corner& at) { return std::fabs(at.x - x) < 0.1; });
        };
        check(beside(5.5) && beside(26.5) && kPassage.are_free(piers), "the dressed edges leave the whole passage open under the peaks");
        check(std::all_of(piers.begin(), piers.end(), [](const Corner& at) { return at.y <= 1.5f; }), "the foot of the doorway stays against the rock");
    }
}

void test_leaves() {
    constexpr double kMiddle = 16;
    Verdict all;
    bool halves = true, cut = true, dark = true;
    for (int at = 0; at < kFloorKinds * DoorLeaf::kParts * 4; at++) {
        const DoorLeaf leaf{at / 4 / DoorLeaf::kParts, static_cast<DoorLeaf::Part>(at / 4 % DoorLeaf::kParts), kSides[at % 4]};
        const auto add = [&](Modeller& to) { build_door_leaf(to, leaf); };
        Corners fine = build(true, add);
        // Here y is down and z out of the wall. A leaf fills the opening between the piers, and no more than its lock stands out.
        all.add(fine, build(false, add), {{6.5, -0.7, -3}, {25.5, DoorLeaf::kHigh + 0.01, 4.2}});
        if (leaf.part == DoorLeaf::kLeftHalf || leaf.part == DoorLeaf::kRightHalf) {
            const bool left = leaf.part == DoorLeaf::kLeftHalf;
            for (const Corner& corner : fine) halves = halves && (left ? static_cast<double>(corner.x) <= kMiddle : static_cast<double>(corner.x) >= kMiddle);
        }
        // The skins take black lines out of the drawing (Structure::take_lines), so keyholes and eyes have a colour of the view.
        if (leaf.part == DoorLeaf::kLocked || leaf.part == DoorLeaf::kLock || leaf.part == DoorLeaf::kShutter) {
            dark = dark && std::any_of(fine.begin(), fine.end(), [](const Corner& corner) { return corner.z > 0.9f && corner.u >= Props::kOnCanvas; });
        }
        for (const double line : {0.0, 7.3, 22.0}) {
            cut_leaf(fine, space_on_floor(0, 0, 0, 0, 0), line);
            cut = cut && fine.size() % 4 == 0 && !fine.empty();
            for (const Corner& corner : fine) cut = cut && static_cast<double>(corner.y) >= line - 0.01;
        }
    }
    all.tell("leaves that close its doors", 800);
    check(halves, "a locked door opens in the middle");
    check(dark, "one sees its keyhole, and the eyes of a shutter");
    check(cut, "and of a shutter that goes up only the part below its lintel is left");
}

// One knows a lock as a keyhole by nothing but its outline: a round head, a waist, and a narrower shank. No plate lies below it.
void test_lock() {
    constexpr double kMiddle = 16;
    bool known = true, flat = true, narrow = true;
    for (const bool fine : {true, false}) {
        const Corners all = build(fine, [](Modeller& to) { build_door_leaf(to, {0, DoorLeaf::kLock, WallFrame::kNorth}); });
        double head = 0, shank = 0, top = DoorLeaf::kHigh, foot = 0;
        for (const Corner& corner : all) {
            const double aside = std::fabs(static_cast<double>(corner.x) - kMiddle), down = static_cast<double>(corner.y);
            flat = flat && corner.z < 2.2f;
            narrow = narrow && aside < 4.2;
            if (static_cast<int>(corner.colour >> 24 & 31) != Matter::kGold) continue;
            top = std::min(top, down), foot = std::max(foot, down);
            if (down < 13.5) head = std::max(head, aside);
            else if (down > 14.3) shank = std::max(shank, aside);
        }
        known = known && head > 1.4 * shank && foot - top > 3.6 * head && foot < DoorLeaf::kHigh - 2;
    }
    check(known, "a lock is a keyhole: its head is wider than its shank, and it is twice as high as wide");
    check(flat && narrow, "it lies flat on its door, and there is no plate below it");
}

void test_posts() {
    const Modeller::Paint paint{1, 1, Matter::kStone, 1, 0, 0};
    Verdict all;
    for (int kind = 0; kind < kFloorKinds; kind++) {
        const auto add = [&](Modeller& to) { add_post(to, rail_post(kind), {}, {paint, paint, paint}); };
        all.add(build(true, add), build(false, add), {{-4.6, -4.6, -0.1}, {4.6, 4.6, 14}});
    }
    all.tell("posts", 240);
}

void test_rails() {
    Verdict all;
    bool goes_on = true;
    for (int at = 0; at < kFloorKinds * 3; at++) {
        const RailTile tile{at / 3, static_cast<RailTile::Form>(RailTile::kPost + at % 3), 0, kTile, at};
        const auto add = [&](Modeller& to) { build_rail(to, tile); };
        const Corners fine = build(true, add);
        // The post is in the space around its foot (prop_shapes.cpp).
        all.add(fine, build(false, add), tile.form == RailTile::kPost ? Bounds{{-4.6, -4.6, -0.1}, {4.6, 4.6, 14}} : Bounds{{-2.5, -2.5, -0.1}, {10.5, 10.5, 9}});
        if (tile.form == RailTile::kPost) continue;
        const float Corner::*const way = tile.form == RailTile::kAcross ? &Corner::x : &Corner::y;
        const auto [least, most] = std::minmax_element(fine.begin(), fine.end(), [&](const Corner& a, const Corner& b) { return a.*way < b.*way; });
        goes_on = goes_on && (*least).*way < 0.6f && (*most).*way > kTile - 0.6f;
    }
    all.tell("rails around its upper floors", 300);
    check(goes_on, "which go on from tile to tile");
}

void test_borders() {
    Verdict all;
    for (int at = 0; at < kFloorKinds * BorderTile::kColumns * BorderTile::kRows * 16; at++) {
        const int beside = at % 16;
        const BorderTile tile{at / 16 / 12, at / 16 % 12, (beside & 1) != 0, (beside & 2) != 0, (beside & 4) != 0, (beside & 8) != 0};
        const auto add = [&](Modeller& to) { build_border(to, tile); };
        all.add(build(true, add), build(false, add), {{-1, -1, -0.1}, {9, 9, 6}});
    }
    all.tell("borders around its platforms", 240);
}

// Beside a notch (outlets.h) each of both stones is so much shorter, and nothing else about it changes.
void test_notches() {
    constexpr double kShorter = 2;
    struct Size { double first = 1e6, last = -1e6, high = -1e6; };
    int wrong = 0;
    for (int at = 0; at < kFloorKinds * 4 * 2; at++) {
        const auto side = static_cast<BorderTile::Side>(BorderTile::kNorth + at % 4);
        const bool across = side == BorderTile::kWest || side == BorderTile::kEast, is_last = side == BorderTile::kSouth || side == BorderTile::kEast;
        BorderTile tile{at / 8, across ? 10 : 6, !across, !across, across, across};
        const auto measure = [&] {
            Size size;
            for (const Corner& corner : build(at / 4 % 2 != 0, [&](Modeller& to) { build_border(to, tile); })) {
                const double along = static_cast<double>(across ? corner.x : corner.y);
                size = {std::min(size.first, along), std::max(size.last, along), std::max(size.high, static_cast<double>(corner.z))};
            }
            return size;
        };
        const Size whole = measure();
        tile.notch = side;
        const Size cut = measure();
        const double before = cut.first - whole.first, after = whole.last - cut.last, less = is_last ? after : before, other = is_last ? before : after;
        wrong += less < kShorter - 0.3 || less > kShorter + 0.7 || std::fabs(other) > 0.3 || std::fabs(cut.high - whole.high) > 0.3;
    }
    check_same(wrong, 0, "borders whose end beside a notch is not two pixels shorter, or that change elsewhere");
}

// Whoever stands on them stands on their floor, so they are low.
void test_platform_steps() {
    Verdict all;
    for (int at = 0; at < kFloorKinds * 8; at++) {
        const PlatformSteps steps{at / 8, 1 + at % 8, 1 + at % 2, at};
        const auto add = [&](Modeller& to) { build_platform_steps(to, steps); };
        all.add(build(true, add), build(false, add), {{0, -0.4, -0.1}, {steps.columns * 8.0, steps.rows * 8 + 0.1, 2.2}});
    }
    all.tell("the steps before them", 700);
}

void test_parapets() {
    Verdict all;
    bool goes_on = true;
    for (int at = 0; at < kFloorKinds * 6; at++) {
        const Parapet parapet{at / 6, static_cast<Parapet::Form>(Parapet::kAcross + at % 3), at % 6 < 3 ? 1 : 9, at};
        const auto add = [&](Modeller& to) { build_parapet(to, parapet); };
        const Corners fine = build(true, add);
        const ParapetFoot foot = parapet_foot(parapet);
        all.add(fine, build(false, add), {{foot.left - 0.4, foot.top - 0.4, -0.1}, {foot.right + 0.4, foot.bottom + 0.4, foot.high + 0.6}});
        if (parapet.form == Parapet::kPillar) continue;
        const bool across = parapet.form == Parapet::kAcross;
        const float Corner::*const way = across ? &Corner::x : &Corner::y;
        const auto [least, most] = std::minmax_element(fine.begin(), fine.end(), [&](const Corner& a, const Corner& b) { return a.*way < b.*way; });
        const double from = across ? foot.left : foot.top;
        goes_on = goes_on && std::abs(static_cast<double>((*least).*way) - from) < 0.5 && std::abs(static_cast<double>((*most).*way) - from - parapet.tiles * kTile) < 0.5;
    }
    all.tell("low walls that divide its rooms", 2400);
    check(goes_on, "as long as their tiles");
}

// The front of a cell. Whoever goes through its way passes below the beam.
void test_jails() {
    constexpr double kPlayer = 26;  // as high as he is
    Verdict all;
    bool open = true, whole = true;
    for (int tiles = 8; tiles < 26; tiles++) {
        for (const bool is_open : {false, true}) {
            if (is_open && tiles < 12) continue;
            const Jail jail{tiles, is_open};
            const auto add = [&](Modeller& to) { build_jail(to, jail); };
            const Corners fine = build(true, add);
            all.add(fine, build(false, add), {{-0.1, 31.5, -0.1}, {tiles * kTile + 0.1, 40.1, 34.1}});
            const double middle = jail.half() * kTile;
            const Bounds way{{middle - kTile, 0, 0.5}, {middle + kTile, 60, kPlayer}};
            (is_open ? open : whole) = (is_open ? open : whole) && way.are_free(fine) == is_open;
        }
    }
    all.tell("the fronts of cells", 6000);
    check(open, "through which one can go where they are open");
    check(whole, "and not where they are closed");
}

// The floor within a ring is the game's drawing, so none of its stones may stand there.
void test_rims() {
    Verdict all;
    bool same = true, open = true;
    for (int number = 0; number < RimTile::kRows * RimTile::kColumns; number++) {
        const RimTile tile = RimTile::of_number(number);
        same = same && tile.number() == number;
        const bool between = tile.column == RimTile::kBetween;
        if (between && tile.row == RimTile::kSide) continue;  // no tile shows that
        const auto add = [&](Modeller& to) { build_rim(to, tile, number); };
        const Corners fine = build(true, add);
        all.add(fine, build(false, add), {{-0.4, -4, -12.3}, {8.4, 13, 8}});
        if (!between) open = open && Bounds{{tile.column == RimTile::kLeft ? 8.4 : -20, -20, -20}, {tile.column == RimTile::kLeft ? 20 : -0.4, 20, 20}}.are_free(fine);
    }
    all.tell("rims around its holes", 400);
    check(same, "each of their tiles has a number");
    check(open, "and the floor within them stays free");
}

}  // namespace

int main() {
    test_frames();
    test_contrast();
    test_rock_door();
    test_leaves();
    test_lock();
    test_posts();
    test_rails();
    test_parapets();
    test_jails();
    test_borders();
    test_notches();
    test_platform_steps();
    test_rims();
    return result();
}
