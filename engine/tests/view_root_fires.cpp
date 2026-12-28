// Bowls with fire that stand before a curtain of roots (view/root_fires.h): between the flame and the roots one sees some of the wall, wherever it stands. The curtain is
// still whole, hangs where it did, and one that no fire is close to does not change at all.
//
//   test_view_root_fires
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/modeller.h"
#include "view/root_fires.h"
#include "view/wall_pictures.h"
#include "view/wall_roots.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

using Place = WallFrame::Place;
constexpr const char* kNames[] = {"north", "south", "west", "east"};
constexpr double kWide = 32;

double seen_down(double y, double z) { return y * Modeller::kViewer.z - z * Modeller::kViewer.y; }

// How many corners one sees in a flame that stands there, or so close to it that no wall is seen between them
int in_fire(const std::vector<Corner>& corners, const Place& flame) {
    constexpr double kBeside = 8 + 1.5, kAbove = 8.5 + 1.5;  // half of its width and of its height, and of the wall
    return static_cast<int>(std::count_if(corners.begin(), corners.end(), [&](const Corner& corner) {
        const double across = (static_cast<double>(corner.x) - flame.x) / kBeside;
        const double up = (seen_down(static_cast<double>(corner.y), static_cast<double>(corner.z)) - seen_down(flame.y, flame.z) + 8.5) / kAbove;
        return across * across + up * up < 1;
    }));
}

struct Reach {
    double from = 1e9, to = -1e9;
    void add(double at) { from = std::min(from, at), to = std::max(to, at); }
};

void check_wall(const WallPicture& picture, const BuiltHall& hall) {
    constexpr double kBefore = 8;  // pixels of the drawing that lie on the floor before the wall
    constexpr int kAlong = (kHallSize - 4) / 2, kFirst = kHallRoof, kLast = kHallSize - kHallRoof - kHallWall;
    const WallFrame::Side side = picture.side;
    const std::string name = std::string("roots in the ") + kNames[side];
    WallFrame frame;
    check(picture.find_frame(*hall.relief.walls, side == WallFrame::kWest ? kFirst * kTile : side == WallFrame::kEast ? kLast * kTile - kBefore : kAlong * kTile,
                             side == WallFrame::kNorth ? kFirst * kTile : side == WallFrame::kSouth ? kLast * kTile - kBefore : kAlong * kTile, frame), name + " have a wall");
    const bool aside = side == WallFrame::kWest || side == WallFrame::kEast;
    const auto along_of = [&](const Corner& corner) { return static_cast<double>(aside ? corner.y : corner.x); };
    int burning = 0, changed = 0, close = 0, lost = 0, far = 0, moved = 0, wrong = 0;
    double longest = 0;
    for (const int look : {0, 1, 2, 3, 4, 5, 6, 7}) {
        const bool cut = look & 1, turned = look & 2, fine = look & 4;
        std::vector<Corner> plain;
        add_roots(frame, {cut, turned, 0, fine}, plain);
        Reach top, high;
        for (const Corner& corner : plain) {
            high.add(static_cast<double>(corner.z));
            if (static_cast<double>(corner.z) > frame.at(0, 1, 0).z) top.add(along_of(corner));
        }
        for (int along = -40; along <= 72; along += 8) {
            for (const double before : {8.0, 12.0, 17.0}) {
                const Place foot = frame.at(along, frame.tall(), 0), out = frame.way(0, 0, 1);
                const double level = std::hypot(out.x, out.y);
                const Place flame{foot.x + out.x / level * before, foot.y + out.y / level * before, foot.z + 8};
                const RootFires fires = RootFires::before(frame, {flame});
                const RootFires same = RootFires::of(fires.number());
                wrong += same.count() != fires.count() || (same.count() && (same[0].x != fires[0].x || same[0].y != fires[0].y));
                changed += !fires.count() && in_fire(plain, flame) > 0;
                far += fires.count() && (along < -24 || along > 56);
                if (!fires.count()) continue;
                close++;
                std::vector<Corner> roots;
                const auto began = std::chrono::steady_clock::now();
                add_roots(frame, {cut, turned, 0, fine, {}, fires}, roots);
                longest = std::max(longest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
                const int there = in_fire(roots, flame);
                if (there && !burning) std::printf("%s: %d corners in a fire at %d, %.0f before it, look %d\n", name.c_str(), there, along, before, look);
                burning += there;
                Reach all, above, upright;
                for (const Corner& corner : roots) {
                    all.add(along_of(corner)), upright.add(static_cast<double>(corner.z));
                    if (static_cast<double>(corner.z) > frame.at(0, 1, 0).z) above.add(along_of(corner));
                }
                const double begins = std::min(aside ? frame.at(0, 0, 0).y : frame.at(0, 0, 0).x, aside ? frame.at(kWide, 0, 0).y : frame.at(kWide, 0, 0).x);
                far += all.from < begins - 12 || all.to > begins + kWide + 12;
                // They hide more of each other where they hang closer together, but every one is there from its ledge down to the floor.
                lost += !cut && (std::fabs(upright.from - high.from) > 1.5 || std::fabs(upright.to - high.to) > 1.5 || roots.size() * 5 < plain.size() * 2);
                moved += std::fabs(above.from - top.from) > 1.5 || std::fabs(above.to - top.to) > 1.5;
            }
        }
    }
    std::printf("%s: %d fires close to them, at most %.2f ms for one curtain\n", name.c_str(), close, longest);
    check(side == WallFrame::kSouth || close > 0, name + " have grown aside where a fire is close");
    check(burning == 0, name + ": some of the wall is seen between them and the flame");
    check(changed == 0, name + ": no fire is forgotten");
    check(lost == 0, name + " are still a whole curtain");
    check(far == 0, name + " stay close to where they hang, and a fire further away changes nothing");
    check(moved == 0, name + " come out of the wall where they did");
    check(wrong == 0, name + ": the number of the fires tells where they are");
}

// Two bowls at both sides of one curtain, as on the rug of a merchant
void check_two(const BuiltHall& hall) {
    for (const WallPicture& picture : kWallPictureTable) {
        if (picture.kind != WallPicture::kCurtain || picture.side != WallFrame::kNorth) continue;
        WallFrame frame;
        picture.find_frame(*hall.relief.walls, (kHallSize - 4) / 2 * kTile, kHallRoof * kTile, frame);
        std::vector<Place> flames;
        for (const double along : {-8.0, 40.0}) flames.push_back({frame.at(along, 32, 0).x, frame.at(along, 32, 0).y + 10, 8});
        const RootFires fires = RootFires::before(frame, flames);
        std::vector<Corner> roots;
        add_roots(frame, {false, false, 0, true, {}, RootFires::of(fires.number())}, roots);
        check(fires.count() == 2 && in_fire(roots, flames[0]) + in_fire(roots, flames[1]) == 0, "between two bowls they are away from both");
    }
}

}  // namespace

int main() {
    const BuiltHall hall(make_hall(0, false));
    for (const WallPicture& picture : kWallPictureTable) {
        if (picture.kind == WallPicture::kCurtain) check_wall(picture, hall);
    }
    check_two(hall);
    return result();
}
