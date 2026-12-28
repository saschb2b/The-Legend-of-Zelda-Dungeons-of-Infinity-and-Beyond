// Where the flat pictures of a room's floors lie on their canvas, for today's eye and for the one behind the player, and which part of the room they show
// (view/atlas.h).
#include "system_checks.h"
#include "view/atlas.h"
#include "view/cells.h"

using namespace beyond;

namespace {

constexpr int kAround = Atlas::around(true);

bool overlap(const Area& one, const Area& other) {
    return one.x < other.x + other.width && other.x < one.x + one.width && one.y < other.y + other.height && other.y < one.y + one.height;
}

// None of them covers another one, the edge of the canvas, or what lies between them.
void test_places(const Atlas& atlas, const char* what) {
    bool fits = true;
    for (int place = 0; place < Atlas::kPlaces; place++) {
        const Area area = atlas.area(static_cast<Atlas::Place>(place));
        const int bottom = area.y + area.height;
        fits = fits && area.width == atlas.part.width && area.height == atlas.part.height && area.x >= 0 && area.x + area.width <= atlas.canvas_width() && area.y >= 0;
        fits = fits && (bottom <= Atlas::kRoofsTop || (area.y >= Atlas::kCanvasHeight && bottom <= atlas.canvas_height()));
        for (int other = 0; other < place; other++) fits = fits && !overlap(area, atlas.area(static_cast<Atlas::Place>(other)));
    }
    check(fits, what);
}

void test_sizes() {
    Atlas atlas;
    test_places(atlas, "today's eye: six pictures side by side");
    check(!atlas.is_around && atlas.canvas_width() == Atlas::kCanvasWidth && atlas.canvas_height() == Atlas::kCanvasHeight, "on a canvas that has nothing below the others");
    atlas.show_around({kAround, kAround});
    test_places(atlas, "the eye behind him: six larger ones");
    check(atlas.is_around && !atlas.is_tall() && atlas.beyond == TiltedCamera::Sides(), "of which none is a whole floor of the game");
    atlas.show_around({608, 368});
    test_places(atlas, "in a house those that it needs there");
    atlas.show_beside({64, 0, 64, 0});
    test_places(atlas, "today's eye in a wide window");
    check(!atlas.is_around && atlas.part.width > Atlas::kWidth && atlas.part.height == Atlas::kHeight, "for which they are wider, but no higher");
    atlas.show_beside({});
    test_places(atlas, "and in one that shows the game's picture");
    check(!atlas.is_around && atlas.part == Size{Atlas::kWidth, Atlas::kHeight} && atlas.left == Atlas::kLeft && atlas.top == Atlas::kTop, "as large as before");
}

// It shows all of a room and what lies around it, or as much as it can around him.
void test_shown() {
    Atlas atlas;
    atlas.show_around({kAround, kAround});
    atlas.show({256, 224, 768, 672}, 300, 600);
    check(atlas.x <= 256 - Atlas::kLeft && atlas.x + kAround >= 768 + Atlas::kLeft && atlas.y <= 224 - Atlas::kTop && atlas.y + kAround >= 672 + Atlas::kTop, "a room with its margins");
    const float x = atlas.x, y = atlas.y;
    atlas.show({256, 224, 768, 672}, 700, 240);
    check(atlas.x == x && atlas.y == y, "wherever he is in it");

    constexpr float kLong = 3000, kFar = 200;
    bool is_there = true;
    int moves = 0;
    float last = -1;
    for (float at = 0; at <= kLong; at += 2) {
        atlas.show({0, 0, kLong, 224}, at, 100);
        const float right = atlas.x + kAround;
        is_there = is_there && at - atlas.x >= Atlas::kLeft && right - at >= Atlas::kLeft && (at - atlas.x >= kFar || atlas.x <= 0) && (right - at >= kFar || right >= kLong);
        moves += atlas.x != last;
        last = atlas.x;
    }
    check(is_there, "in a long one he has room on both sides, on all of his way through it");
    check(moves > 2 && moves < 20, "and it goes along in a few steps, since everything on it is drawn anew each time");
}

// Much of that lies behind the eye or beside its picture. This is not drawn, but nothing is missing that it sees.
void test_drawn() {
    constexpr int kSide = 704;
    constexpr double kStep = 48;
    const auto is_whole = [](const Atlas& all) { return all.drawn.x == 0 && all.drawn.y == 0 && all.drawn.width == kSide && all.drawn.height == kSide; };
    Atlas atlas;
    atlas.show_around({kSide, kSide});
    atlas.show({0, 0, 608, 592}, 300, 300);
    check(is_whole(atlas), "as long as nobody knows where it looks they are drawn as a whole");
    const Area there{200, 30, kSide / 2, kSide / 2};
    const auto holds = [](const Area& area, double x, double y) { return x >= area.x && x <= area.x + area.width && y >= area.y && y <= area.y + area.height; };
    TiltedCamera camera;
    int missing = 0, off = 0, count = 0;
    double part = 0;
    for (int look = 0; look < 24 * 3 * 4; look++) {
        TiltedCamera::Follow eye;
        eye.x = 100 + look / 4 % 3 * 200, eye.y = 120 + look % 4 * 120, eye.z = 30;
        eye.turn = look % 24 * 15, eye.down = look % 3 * 24 + 7, eye.away = 78;
        camera.take(eye);
        atlas.see(camera.floor_seen(kLowerFloor, atlas.above));
        const Area on = FloorPair::seen(camera, atlas.above, there, 0);
        off += atlas.drawn.x < 0 || atlas.drawn.y < 0 || atlas.drawn.x + atlas.drawn.width > kSide || atlas.drawn.y + atlas.drawn.height > kSide || on.x < there.x || on.y < there.y ||
               on.x + on.width > there.x + there.width || on.y + on.height > there.y + there.height;
        part += static_cast<double>(atlas.drawn.width * atlas.drawn.height) / (kSide * kSide), count++;
        for (double x = 4; x < kSide; x += kStep) {
            for (double y = 4; y < kSide; y += kStep) {
                for (const double height : {static_cast<double>(kLowerFloor), 0.0, 20.0, 60.0, 110.0}) {
                    const float left = atlas.x + static_cast<float>(x), top = atlas.y + static_cast<float>(y);
                    if (camera.sees({left, top, left + 0.5f, top + 0.5f}, height, height + 0.5) && (!holds(atlas.drawn, x, y) || !holds(on, there.x + x / 2, there.y + y / 2))) missing++;
                }
            }
        }
    }
    check(missing == 0, "all that an eye behind him sees of a room is drawn, on its floors and over them, but for " + std::to_string(missing) + " places");
    check(off == 0, "and nothing beside its picture");
    check(part / count < 0.62, "Much of the rest is not: " + std::to_string(part / count) + " of it is there");
    atlas.show({0, 0, 608, 592}, 300, 300);
    check(is_whole(atlas), "the next picture begins with everything again");
}

}  // namespace

int main() {
    test_sizes();
    test_shown();
    test_drawn();
    return result();
}
