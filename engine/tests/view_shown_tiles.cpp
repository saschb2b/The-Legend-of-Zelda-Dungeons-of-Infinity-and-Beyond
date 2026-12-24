// Which tiles of its drawings a room shows from close by (view/shown_tiles.h). Without a window.
#include "system_checks.h"
#include "view/modeller.h"
#include "view/shown_tiles.h"
#include "view/wall_faces.h"

using namespace beyond;

namespace {

constexpr int kColumns = 6, kRows = 5;
constexpr double kLeft = 80, kTop = 40;

// A face with this part of the picture on it, in tiles of the room
void add(std::vector<Corner>& to, double left, double top, double right, double bottom, float more_u, float more_v) {
    const double across[4] = {right, left, left, right}, down[4] = {top, top, bottom, bottom};
    for (int i = 0; i < 4; i++) {
        Corner corner{};
        corner.u = static_cast<float>(kLeft + across[i] * kTile) + more_u;
        corner.v = static_cast<float>(kTop + down[i] * kTile) + more_v;
        to.push_back(corner);
    }
}

int count(const ShownTiles& shown, Atlas::Place place) {
    int all = 0;
    for (int row = 0; row < kRows; row++) {
        for (int column = 0; column < kColumns; column++) all += shown.has(place, column, row);
    }
    return all;
}

void test_relief() {
    constexpr float kFloor = Matter::kGround * Relief::kMatter, kIron = Matter::kIron * Relief::kMatter;
    Relief relief;
    const auto part = [&](Relief::Pass pass, uint32_t faces) { relief.parts.push_back({pass, Relief::kSteep, static_cast<uint32_t>(relief.corners.size() / 4) - faces, faces, 0, 0}); };
    add(relief.corners, 1, 1, 3, 2, 0, kFloor);                             // two tiles
    add(relief.corners, 0, 3, 1, 4, WallFaces::kPit, kFloor);               // one down in a pit
    part(Relief::kUpper, 2);
    add(relief.corners, 4, 0, 5, 1, WallCourses::kPlain, 0);                // a stone in the colour of one pixel
    add(relief.corners, 5, 0, 6, 1, WallCourses::kPlain + WallFaces::kPit, kIron);
    add(relief.corners, 4, 1, 5, 2, WallFaces::kRoof, 0);                   // the stones on the top of a wall
    part(Relief::kBetween, 3);
    add(relief.corners, 5, 4, 6, 5, 0, kIron);                              // a wall in the corner of the room
    part(Relief::kLower, 1);
    add(relief.corners, 2.2, 2.2, 2.8, 2.8, 0, 0);
    part(Relief::kRoof, 1);
    ShownTiles shown(kColumns, kRows, kLeft, kTop);
    check(count(shown, Atlas::kUpper) == 0, "at first nothing is shown");
    shown.add(relief);
    check(shown.has(Atlas::kUpper, 1, 1) && shown.has(Atlas::kUpper, 2, 1) && shown.has(Atlas::kUpper, 0, 3), "what lies on a face is shown, also down in a pit");
    check(count(shown, Atlas::kUpper) == 3, "but neither what is beside a floor nor what gives only its colour to a stone");
    check(shown.has(Atlas::kLower, 5, 4) && shown.has(Atlas::kLower, 4, 3) && count(shown, Atlas::kLower) == 4, "a wall reads a little of what is beside it, too");
    check(shown.has(Atlas::kRoof, 2, 2) && count(shown, Atlas::kRoof) == 1 && count(shown, Atlas::kHigher) == 0, "every floor has its own picture, and so have the roofs");
    check(!shown.has(Atlas::kUpper, -1, 0) && !shown.has(Atlas::kUpper, 0, kRows), "outside of the room there is nothing");
}

void test_scenery() {
    Props props;
    add(props.corners, 0.1, 0.1, 0.9, 0.9, 0, 0);
    add(props.corners, 2.1, 0, 2.9, 2, Props::kOverhead, 0);
    add(props.corners, 4, 4, 5, 5, 0, static_cast<float>(Modeller::kPlain));  // a body in the colour of one pixel
    add(props.corners, 5, 4, 6, 5, Props::kOnCanvas, 0);                      // and one with a colour of this view
    add(props.corners, -9, 4, -8, 5, 0, 0);                                   // beside the room
    ShownTiles shown(kColumns, kRows, kLeft, kTop);
    shown.add(props);
    check(shown.has(Atlas::kScenery, 0, 0) && count(shown, Atlas::kScenery) == 1, "scenery with a picture on it shows that");
    check(shown.has(Atlas::kOverhead, 2, 0) && shown.has(Atlas::kOverhead, 2, 1) && count(shown, Atlas::kOverhead) == 3, "and so does what lies over the player");
}

}  // namespace

int main() {
    test_relief();
    test_scenery();
    return result();
}
