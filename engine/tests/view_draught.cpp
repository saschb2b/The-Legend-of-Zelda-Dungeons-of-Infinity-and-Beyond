// Air that comes through a wall (view/draught.h): flames lean to that place, less the further away they are, and only the roots before it stir. Whatever
// is not in it stays as it is, to the last bit.
#include <algorithm>
#include <cmath>
#include <string>

#include "system_checks.h"
#include "view/draught.h"
#include "view/wall_frame.h"
#include "view/wall_pictures.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

using Place = WallFrame::Place;

constexpr const char* kNames[] = {"north", "south", "west", "east"};  // WallFrame::Side

void test_flames() {
    const Draught none{100, 100, 0}, draws{100, 100, 1}, blows{100, 100, -0.5f};
    float most = 0, leap = 0;
    bool to_it = true, turns = true, still = true;
    for (int row = -160; row <= 160; row += 4) {
        float last = 0;
        for (int column = -160; column <= 160; column++) {
            const double x = 100 + column, y = 100 + row;
            const float leans = draws.lean_at(x, y);  // to the right
            still = still && none.lean_at(x, y) == 0 && (std::hypot(column, row) < 104 || leans == 0);
            to_it = to_it && static_cast<float>(column) * leans <= 0;
            turns = turns && std::fabs(blows.lean_at(x, y) + 0.5f * leans) < 0.0001f;
            most = std::max(most, std::fabs(leans));
            if (column > -160) leap = std::max(leap, std::fabs(leans - last));
            last = leans;
        }
    }
    check(still, "without air, and further than 104 pixels away, every flame burns as it did");
    check(to_it && draws.lean_at(130, 100) < -0.4f && draws.lean_at(70, 100) > 0.4f, "from both sides they lean to the opening");
    check(turns, "and away from it when the air comes out there");
    check(most < 0.501f && leap < 0.07f, "none by more than half of its height, and beside each other all alike: " + std::to_string(most) + ", " + std::to_string(leap));
}

void test_roots() {
    constexpr double kMiddle = 16, kBefore = 8;  // pixels. So much of the drawing lies on the floor before the wall
    constexpr int kAlong = (kHallSize - 4) / 2, kFirst = kHallRoof, kLast = kHallSize - kHallRoof - kHallWall;
    const BuiltHall hall(make_hall(0, false));
    for (const WallPicture& picture : kWallPictureTable) {
        if (picture.kind != WallPicture::kCurtain) continue;
        const WallFrame::Side side = picture.side;
        const std::string name = std::string("roots in the ") + kNames[side];
        const auto hang = [&](int along) {
            const double across = side == WallFrame::kWest ? kFirst * kTile : side == WallFrame::kEast ? kLast * kTile - kBefore : along * kTile;
            const double down = side == WallFrame::kNorth ? kFirst * kTile : side == WallFrame::kSouth ? kLast * kTile - kBefore : along * kTile;
            WallFrame frame;
            check(picture.find_frame(*hall.relief.walls, across, down, frame), name + " have a wall");
            return frame;
        };
        const WallFrame roots = hang(kAlong), beside = hang(kAlong + 4);
        const Place foot = roots.at(kMiddle, roots.tall(), 0);
        Draught draught{static_cast<float>(foot.x), static_cast<float>(foot.y), 1};
        check(draught.is_behind(roots) && !draught.is_behind(beside), name + " stir where the air is, and those beside them do not");
        double top = 0, along = 0, most_in = 0, most_out = 0;
        for (int time = 0; time < 600; time++) {
            const Matrix matrix = draught.stir(roots, static_cast<float>(time));
            const auto moved = [&](double down) {
                const Place from = roots.at(kMiddle, down, 0);
                const double at[] = {from.x, from.y, from.z, 1};
                double to[3] = {};
                for (int row = 0; row < 4; row++) {
                    for (int column = 0; column < 3; column++) to[column] += at[row] * static_cast<double>(matrix.at[row * 4 + column]);
                }
                return Place{to[0] - from.x, to[1] - from.y, to[2] - from.z};
            };
            const Place above = moved(0), below = moved(roots.tall()), way = roots.way(1, 0, 0), out = roots.way(0, 0, 1);
            const auto by = [&](const Place& a, const Place& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
            top = std::max(top, std::sqrt(by(above, above)));
            along = std::max(along, std::fabs(by(below, way)));
            most_in = std::max(most_in, -by(below, out));
            most_out = std::max(most_out, by(below, out));
        }
        check(top < 0.01, name + " hold on above: " + std::to_string(top));
        check(along > 2 && along < 4, name + " go to and fro by a few pixels: " + std::to_string(along));
        check(most_in > 0.5 && most_in < 1.5 && most_out < 0.01, name + " go into the opening a little, and never out of it: " + std::to_string(most_in) + ", " + std::to_string(most_out));
        draught.air = 0;
        check(!draught.is_behind(roots), name + " hang still without any air");
    }
}

}  // namespace

int main() {
    test_flames();
    test_roots();
    return result();
}
