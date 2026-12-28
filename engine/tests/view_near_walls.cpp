// What the walls of a room hide from the eye behind the player, and which of them end low when that stands high over him (view/near_walls.h).
#include <string>

#include "system_checks.h"
#include "view/closed_walls.h"
#include "view/near_walls.h"

using namespace beyond;

namespace {

// He stands at 128, 120, and the eye is behind him in the south.
TiltedCamera behind(double away, double down) {
    TiltedCamera::Follow eye;
    eye.x = 128, eye.y = 120, eye.z = 30;
    eye.away = away, eye.down = down, eye.turn = 0;
    TiltedCamera camera;
    camera.take(eye);
    return camera;
}

// Whether a thing in the north is hidden by stone of one kind between two rows
bool hides(const TiltedCamera& camera, double from, double to, NearWalls::Stone stone, double z = 8) {
    const NearWalls walls(camera, 128, 120);
    return walls.hide(camera.eye(), camera.leaning(), 128, 60, z, [&](double, double y) { return y >= from && y < to ? stone : NearWalls::kNone; });
}

void test_hiding() {
    const TiltedCamera usual = behind(88, 12);
    check(!hides(usual, 0, 0, NearWalls::kWall), "nothing hides it in an open room");
    check(hides(usual, 80, 96, NearWalls::kWall), "the wall between him and it does");
    check(!hides(usual, 20, 50, NearWalls::kWall), "and not one behind it");
    check(!hides(usual, 80, 96, NearWalls::kLedge), "one looks over the edge of a floor");
    check(hides(usual, 64, 70, NearWalls::kLedge, -14), "but not at what lies right behind it on the lower one");
    check(!hides(usual, 100, 400, NearWalls::kWall), "from behind a wall is not there, for an eye that got into it");
    const double eye = static_cast<double>(usual.eye().y);
    check(hides(usual, 100, eye - 2, NearWalls::kWall), "but right before its face it is");
}

void test_near_walls() {
    const TiltedCamera high = behind(128, 52), low = behind(88, 12);
    const NearWalls over(high, 128, 120), usual(low, 128, 120);
    check(usual.ends_at(128, 190) > ClosedWalls::kNight - 1 && usual.ends_at(128, 40) > ClosedWalls::kNight - 1, "for a low eye all walls go up into the dark");
    check(over.ends_at(128, 190) < 60, "beside one that stands high over him they end low");
    check(over.ends_at(128, 40) > ClosedWalls::kNight - 1, "and further on than he is they do not");
    check(!hides(high, 150, 170, NearWalls::kWall), "so it looks over a near one");
    check(hides(high, 70, 90, NearWalls::kWall), "and not over one before the thing");
    check(!hides(high, 80, 400, NearWalls::kWall), "it sees through one over which it stands");
}

}  // namespace

int main() {
    test_hiding();
    test_near_walls();
    return result();
}
