// How what hangs on a wall swings when something goes by (view/swings.h, view/hanging_body.h). With a word after its name it says how far everything goes.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/cells.h"
#include "view/draughts.h"
#include "view/hanging_body.h"
#include "view/hangings.h"
#include "view/modeller.h"
#include "view/models.h"
#include "view/models_parts.h"
#include "view/relief.h"
#include "view/relief_builder.h"
#include "view/swings.h"
#include "view/wall_pictures.h"
#include "view/walls.h"

using namespace beyond;

namespace {

constexpr int kColumns = 32, kRows = 28, kThick = 6;  // of a room, and of its walls

CellGrid hall() {
    CellGrid grid;
    grid.width = kColumns + 2 * kRim;
    grid.height = kRows + 2 * kRim;
    for (int row = -kRim; row < kRows + kRim; row++) {
        for (int column = -kRim; column < kColumns + kRim; column++) {
            const int across = std::clamp(column, 0, kColumns - 1), down = std::clamp(row, 0, kRows - 1);
            const bool floor = across >= kThick && across < kColumns - kThick && down >= kThick && down < kRows - kThick;
            const bool picture = across >= kThick - 3 && across < kColumns - kThick + 3 && down >= kThick - 3 && down < kRows - kThick + 3;
            const unsigned cell = floor ? kCellCover : kCellWall | kCellCover | kCellUnder | (picture ? 0U : kCellRoof | kCellAbove);
            grid.cells.push_back(static_cast<uint16_t>(cell | (across == column && down == row ? kCellInner : 0)));
        }
    }
    return grid;
}

struct Most {
    float along = 0, out = 0, in = 0, aside = 0;
    int over = 0;  // steps after the last push until it hangs still
};

// A thing on the northern wall whose middle is at 128, while `happens(step, air)` says what goes by
template <typename Happens>
Most swing(Swing::Kind kind, Happens&& happens) {
    constexpr Rectangle kRoom{0, 0, 512, 224};
    constexpr float kFoot = 56;
    Swing swing(kind);
    Draughts air;
    Most most;
    for (int step = 0; step < 400; step++) {
        happens(step, air, kRoom);
        air.step(1);
        Swing::Air here[Swing::kPlaces];
        bool felt = false;
        for (int i = 0; i < Swing::kPlaces; i++) {
            const Draughts::Air one = air.at(128 + 10.7f * static_cast<float>(i - 1), kFoot);
            here[i] = {one.across, one.down};
            felt = felt || here[i].is_felt();
        }
        swing.step(here);
        if (felt) most.over = 0;
        else if (!swing.is_still()) most.over++;
        for (const float across : {0.0f, 0.5f, 1.0f}) {
            const Swing::Way way = swing.at(across, 1);
            most.along = std::max(most.along, std::fabs(way.along));
            if (across > 0.4f && across < 0.6f) most.aside = std::fabs(way.along) > std::fabs(most.aside) ? way.along : most.aside;
            most.out = std::max(most.out, way.out);
            most.in = std::min(most.in, way.out);
        }
    }
    check(swing.is_still() && swing.at(0.5f, 1).along == 0, "in the end it hangs still");
    return most;
}

Happening happening(Happening::Kind kind, float x, float y, float across = 0, float down = 0) {
    Happening one;
    one.kind = kind;
    one.x = x, one.y = y;
    one.across = across, one.down = down;
    return one;
}

// Somebody goes along the wall from the left to the right.
Most by(Swing::Kind kind, float fast, float away) {
    return swing(kind, [=](int step, Draughts& air, const Rectangle& room) {
        const float x = 40 + fast * static_cast<float>(step);
        if (x < 230) air.add(happening(Happening::kPassing, x, 56 + away, fast, 0), room);
    });
}
Most stroke(Swing::Kind kind) {
    return swing(kind, [](int step, Draughts& air, const Rectangle& room) {
        if (step >= 1 && step < 8) air.add(happening(Happening::kStroke, 116 + 4.0f * static_cast<float>(step), 60, 5, 0), room);
    });
}
Most blast(Swing::Kind kind, float x, float y) {
    return swing(kind, [=](int step, Draughts& air, const Rectangle& room) {
        if (step == 1) air.add(happening(Happening::kBlast, x, y), room);
    });
}

void test_ways(bool tells) {
    const char* const names[] = {"nothing", "cloth", "roots", "web", "iron", "bones"};
    for (const Swing::Kind kind : {Swing::kCloth, Swing::kRoots, Swing::kWeb, Swing::kIron, Swing::kBones}) {
        const Most all[] = {by(kind, 1.5f, 10), by(kind, 2.5f, 10), by(kind, 1.5f, 40), stroke(kind), blast(kind, 100, 90), blast(kind, 128, 110), blast(kind, 290, 150)};
        const char* const what[] = {"walks by", "runs by", "far away", "stroke", "blast beside", "blast before", "blast far away"};
        for (size_t i = 0; tells && i < std::size(all); i++) {
            printf("%-6s %-15s along %5.2f  out %5.2f  in %5.2f  middle %5.2f  over after %d\n", names[kind], what[i], static_cast<double>(all[i].along), static_cast<double>(all[i].out),
                   static_cast<double>(all[i].in), static_cast<double>(all[i].aside), all[i].over);
        }
        const std::string name = names[kind];
        check(all[0].along > 0.3f && all[0].along < 3 && all[0].aside > 0, name + " goes a little with who walks by");
        check(all[1].along > all[0].along, "more with who runs");
        check(all[2].along == 0 && all[2].out == 0, "and not at all with who is far away");
        check(all[4].along > all[0].along && all[4].aside > 0 && all[4].along < 8, "a bomb beside it throws it away from it");
        check(all[6].along > 0.2f && all[6].aside < 0, "also one at the other end of a hall");
        for (const Most& one : all) check(one.over <= 122, "two seconds later it hangs still");
        for (const Most& one : all) check(one.in > -1.8f, "nothing goes far into the wall");
    }
}

// --- Its body --------------------------------------------------------------------------------------------------------

void test_body() {
    const Relief relief = build_relief(hall(), {}, false);
    const Walls& walls = *relief.walls_of(false);
    for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kSouth, WallFrame::kWest, WallFrame::kEast}) {
        const bool turned = side == WallFrame::kWest || side == WallFrame::kEast;
        const int column = side == WallFrame::kWest ? kThick - 3 : side == WallFrame::kEast ? kColumns - kThick : 14, row = side == WallFrame::kNorth ? kThick - 3 : side == WallFrame::kSouth ? kRows - kThick : 12;
        WallFrame frame(side, static_cast<double>(relief.x) + (column + kRim) * kTile, static_cast<double>(relief.y) + (row + kRim) * kTile, 32, 24);
        if (!frame.hang(walls)) {
            check(false, "a place on a wall");
            continue;
        }
        frame.set_back();
        const double flat = turned ? 0.4 : 1;
        std::vector<Corner> rest;
        Modeller model(space_on_wall(frame), true, rest), laid = model.laid({0, 0, 0}, {0, 1, 0}, {0, 0, flat});
        add_banner(laid);
        HangingBody body;
        body.hang(Swing::kCloth, frame, flat, rest);
        Swing swing(Swing::kCloth);
        std::vector<Corner> moved;
        body.move(swing, 0, moved);
        check(moved.size() == rest.size() && std::memcmp(moved.data(), rest.data(), rest.size() * sizeof(Corner)) == 0, "at rest it is what it was, to the last bit");
        const WallFrame::Place from = frame.at(0, 0, 0), out = frame.way(0, 0, 1), down = frame.way(0, 1, 0);
        const auto along_way = [&](const Corner& corner, const WallFrame::Place& way) { return (static_cast<double>(corner.x) - from.x) * way.x + (static_cast<double>(corner.y) - from.y) * way.y + (static_cast<double>(corner.z) - from.z) * way.z; };
        double most = 0, deepest = 100, top = 0, longest = 0;
        for (int step = 0; step < 90; step++) {
            const float hard = step < 11 ? 3 * std::sin(static_cast<float>(step) * 0.28f) : 0;
            const Swing::Air air[Swing::kPlaces] = {{hard * 0.6f, -hard * 0.8f}, {hard * 0.7f, -hard * 0.7f}, {hard * 0.8f, -hard * 0.6f}};
            swing.step(air);
            moved.clear();
            body.move(swing, 0.5f, moved);
            for (size_t i = 0; i < moved.size(); i++) {
                const double way = std::hypot(static_cast<double>(moved[i].x - rest[i].x), static_cast<double>(moved[i].y - rest[i].y), static_cast<double>(moved[i].z - rest[i].z));
                const double low = along_way(rest[i], down);
                most = std::max(most, way);
                if (low < 4.5 * std::hypot(down.x, down.y, down.z)) top = std::max(top, way);
                deepest = std::min(deepest, along_way(moved[i], out) - std::min(along_way(rest[i], out), 0.3));
                longest = std::max(longest, std::fabs(static_cast<double>(moved[i].u - rest[i].u)) + std::fabs(static_cast<double>(moved[i].v - rest[i].v)));
            }
        }
        check(most > 2.5 && most < 12, "its lower end swings");
        check(top < 0.5, "and its upper end holds");
        check(deepest > -0.01, "no part of it goes into the wall");
        check(longest == 0, "it keeps its colours");
    }
}

// Of roots that have been cut the stumps swing, and the rest lies on the floor. The row between them is far from both, or a tip of what lies there swings alone.
void test_heap(bool tells) {
    const Relief relief = build_relief(hall(), {}, false);
    const auto cut = std::find_if(std::begin(kWallPictureTable), std::end(kWallPictureTable), [](const WallPicture& one) { return one.kind == WallPicture::kCut && one.side == WallFrame::kNorth; });
    WallFrame frame;
    if (cut == std::end(kWallPictureTable) || !cut->find_frame(*relief.walls_of(false), static_cast<double>(relief.x) + (14 + kRim) * kTile, static_cast<double>(relief.y) + (kThick - 3 + kRim) * kTile, frame)) {
        check(false, "a place for roots");
        return;
    }
    std::vector<Corner> rest, moved;
    cut->add_faces(frame, 0, true, rest);
    HangingBody body;
    body.hang(Swing::kRoots, frame, 1, rest, HangingBody::kHeap);
    Swing swing(Swing::kRoots);
    const WallFrame::Place from = frame.at(0, 0, 0), next = frame.at(0, 1, 0), down = {next.x - from.x, next.y - from.y, next.z - from.z};
    const double tall = down.x * down.x + down.y * down.y + down.z * down.z;
    double stumps = 0, heap = 0, hangs = 0, lies = 100;
    int heaped = 0;
    for (int step = 0; step < 60; step++) {
        const Swing::Air air[Swing::kPlaces] = {{step < 8 ? 3.0f : 0, 0}, {step < 8 ? 3.0f : 0, 0}, {step < 8 ? 3.0f : 0, 0}};
        swing.step(air);
        moved.clear();
        body.move(swing, 0.5f, moved);
        for (size_t i = 0; i < moved.size(); i++) {
            const double low = ((static_cast<double>(rest[i].x) - from.x) * down.x + (static_cast<double>(rest[i].y) - from.y) * down.y + (static_cast<double>(rest[i].z) - from.z) * down.z) / tall;
            const double way = std::hypot(static_cast<double>(moved[i].x - rest[i].x), static_cast<double>(moved[i].y - rest[i].y), static_cast<double>(moved[i].z - rest[i].z));
            double& most = low > HangingBody::kHeap ? heap : stumps;
            most = std::max(most, way);
            heaped += low > HangingBody::kHeap;
            low > HangingBody::kHeap ? lies = std::min(lies, low) : hangs = std::max(hangs, low);
        }
    }
    if (tells) printf("the stumps end at row %.2f, and what lies begins at row %.2f\n", hangs, lies);
    check(stumps > 0.1 && stumps < 3, "the stumps of cut roots swing a little");
    check(heaped > 0 && heap == 0, "and what lies on the floor does not");
    check(hangs < HangingBody::kHeap - 2 && lies > HangingBody::kHeap + 2, "and neither of them comes close to the row between them");
}

}  // namespace

int main(int count, char**) {
    test_ways(count > 1);
    test_body();
    test_heap(count > 1);
    return result();
}
