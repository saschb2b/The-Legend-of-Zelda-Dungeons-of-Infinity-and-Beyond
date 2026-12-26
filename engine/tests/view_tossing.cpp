// What the player lifts, carries and throws (view/tossing.h): it comes up from place to place without a jump and never beyond, begins and ends when the game
// says so, and flies exactly where the game has it. Its faces are in the right order from wherever one sees it (view/shape_maker.h). No game, no window.
#include "view/tossing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

#include "tests/system_checks.h"
#include "view/forms.h"
#include "view/solid_things.h"
#include "view/thing_shapes.h"

using namespace beyond;

namespace {

bool is_same(double a, double b) { return std::fabs(a - b) < 1e-6; }

const Form& pot() {
    return *std::find_if(std::begin(kFormTable), std::end(kFormTable), [](const Form& form) { return form.shape == ThingShape::kPot; });
}

// A room with the player and a pot, step after step
struct Room {
    Room() {
        link.hero = true;
        clay.lifted = true;
        camera.aim(1);
    }
    enum State { kStands, kBorne, kFlies };
    // The game has the pot here now, and draws it so far above the place where it would touch the floor. Returns where it is seen, from there.
    Vector step(State state, double x, double y, double above = 0, int passed = 1) {
        stands.assign(2, {});
        Stand &hero = stands[0], &thing = stands[1];
        hero.type = &link;
        hero.instance = 1;
        hero.middle = him.x;
        hero.spot.y = hero.spot.foot = hero.spot.order = him.y;
        hero.level = kLevelUpper;
        thing.type = &clay;
        thing.instance = 2;
        thing.form = &pot();
        thing.middle = x;
        thing.left = x - thing.form->width / 2.0;
        thing.spot.y = thing.spot.foot = y;
        thing.spot.order = him.y + 20;  // The game draws it over him.
        thing.top = y - thing.form->rows() - above;
        thing.level = kLevelAboveUpper;
        thing.borne = state == kBorne;
        const Vector there = SolidThings::seen_at(thing, camera);
        tossing.move(stands, camera, passed);
        at = SolidThings::seen_at(thing, camera);
        return at - there;
    }
    const Stand& seen() const { return stands[1]; }
    double leans() const { return 2 * std::acos(std::min(seen().turn.w, 1.0)); }

    ThingType link, clay;
    std::vector<Stand> stands;
    TiltedCamera camera;
    Tossing tossing;
    Vector him{100, 100, 0}, at;
};

// From the right of him to over his head, in the game's four places
void lift() {
    Room room;
    check(length(room.step(Room::kStands, 113, 92)) == 0 && room.seen().turn.is_none(), "what stands does not move");
    constexpr double kPlaces[][3] = {{113, 100, 10}, {110, 100, 13}, {105, 100, 16}, {100, 100, 18}};
    Vector last = room.at;
    double most = 0, quickest = 0, leans = 0;
    for (const auto& place : kPlaces) {
        for (int i = 0; i < 5; i++) {
            const Vector left = room.step(Room::kBorne, place[0], place[1], place[2]), went = room.at - last;
            most = std::max(most, length(left));
            quickest = std::max(quickest, length(went));
            leans = std::max(leans, room.leans());
            check(went.x < 1e-6 && went.z > -1e-6, "it comes to him and up, and never goes back");
            last = room.at;
        }
    }
    check(most > 5 && quickest < 5, "no step is a jump: " + std::to_string(most) + " to go, " + std::to_string(quickest) + " at once");
    check(leans > 0.03 && leans < 0.4, "it leans against him: " + std::to_string(leans));
    for (int i = 0; i < 7; i++) room.step(Room::kBorne, 100, 100, 18);
    const double left = length(room.step(Room::kBorne, 100, 100, 18));
    check(left < 0.25, "a fifth of a second after the last one it is there: " + std::to_string(left));
    for (int i = 0; i < 50; i++) room.step(Room::kBorne, 100, 100, 18);
    check(length(room.step(Room::kBorne, 100, 100, 18)) == 0 && room.seen().turn.is_none(), "and then it stands still over his head");
}

void wait() {
    Room room;
    room.step(Room::kStands, 113, 92);
    for (int i = 0; i < 3; i++) room.step(Room::kBorne, 113, 100, 10);
    const Vector there = room.at;
    const Turn turn = room.seen().turn;
    for (int i = 0; i < 5; i++) room.step(Room::kBorne, 113, 100, 10, 0);
    const Turn& now = room.seen().turn;
    check(length(room.at - there) == 0 && is_same(now.x, turn.x) && is_same(now.y, turn.y) && is_same(now.w, turn.w), "while the game waits nothing moves");
    // A slow device shows every other step, and that is the same way.
    Room other, slow;
    other.step(Room::kStands, 113, 92), slow.step(Room::kStands, 113, 92);
    for (int i = 0; i < 4; i++) other.step(Room::kBorne, 113, 100, 10);
    for (int i = 0; i < 2; i++) slow.step(Room::kBorne, 113, 100, 10, 2);
    check(length(other.at - slow.at) < 0.8, "two steps at once: " + std::to_string(length(other.at - slow.at)));
}

void carry() {
    Room room;
    room.step(Room::kStands, 100, 104);
    for (int i = 0; i < 40; i++) room.step(Room::kBorne, 100, 100, 18);
    double leans = 0;
    for (int i = 0; i < 30; i++) {
        room.him.x += 1.5;
        check(length(room.step(Room::kBorne, room.him.x, 100, 18)) == 0, "it goes with him");
        leans = std::max(leans, room.leans());
        if (i == 3) check(turned(Vector{0, 0, 1}, room.seen().turn).x < 0, "and its top is late when he starts");
    }
    check(leans > 0.01 && leans < 0.15, "it leans a little: " + std::to_string(leans));
    // Through a door he is somewhere else at once.
    room.him = {400, 300, 0};
    check(length(room.step(Room::kBorne, 400, 300, 18)) == 0, "it is with him wherever he comes to");
}

void fly() {
    Room room;
    room.step(Room::kStands, 100, 104);
    for (int i = 0; i < 40; i++) room.step(Room::kBorne, 100, 100, 18);
    Vector over;
    for (int i = 0; i <= 16; i++) {
        const double x = 100 + 4 * i;
        check(length(room.step(Room::kFlies, x, 99, 18 - 0.05 * i * i)) < (i < 12 ? 1.0 : 1e-6), "it flies where the game has it");
        over = turned(Vector{0, 0, 1}, room.seen().turn);
        if (i == 5) check(over.x > 0.3 && std::fabs(over.y) < 0.1, "and falls over to where it flies");
    }
    const Vector flight = room.tossing.flight_at(100 + 4 * 16, 99);
    check(is_same(flight.x, 4), "its pieces go on like that: " + std::to_string(flight.x));
    check(length(room.tossing.flight_at(100, 160)) == 0, "and those of another one do not");
    room.tossing.clear();
    check(length(room.tossing.flight_at(100 + 4 * 16, 99)) == 0, "nothing flies in another room");
}

// He stands before it and lifts it over his head. The game draws it over him at once.
void hide() {
    Room room;
    room.step(Room::kStands, 100, 88);
    room.step(Room::kBorne, 100, 100, 15);
    check(room.seen().level == kLevelUpper && room.seen().spot.order < room.him.y, "what was behind him is still there");
    bool is_over = false;
    for (int i = 0; i < 20; i++) {
        room.step(Room::kBorne, 100, 100, 18);
        const bool is_now = room.seen().level == kLevelAboveUpper;
        check(!is_over || is_now, "it comes before him once");
        is_over = is_now;
    }
    check(is_over, "and then it is over his head");
    Room other;
    other.step(Room::kStands, 113, 92);
    other.step(Room::kBorne, 113, 100, 10);
    check(other.seen().level == kLevelAboveUpper, "what was beside him never is behind him");
}

// From wherever one looks at it, the nearest face at a place is the last one that is drawn there.
void turn() {
    for (const ThingShape shape : {ThingShape::kPot, ThingShape::kSkull}) {
        for (int number = 0; number < 27; number++) {
            if (number == 13) continue;
            const Vector eye = unit({static_cast<double>(number / 9 - 1), static_cast<double>(number / 3 % 3 - 1), static_cast<double>(number % 3 - 1)});
            SolidPlace place;
            place.rows = 16;
            place.eye[0] = eye.x, place.eye[1] = eye.y, place.eye[2] = eye.z;
            ShapeFaces shown;
            add_shape(shape, place, kFineShapes, shown);
            check(shown.behind.empty() && shown.mirrored.empty() && !shown.seen.empty(), "there is one order of all faces");
            const Vector right = unit(std::fabs(eye.z) > 0.9 ? Vector{1, 0, 0} : cross({0, 0, 1}, eye)), up = cross(eye, right);
            int places = 0, wrong = 0;
            constexpr double kAround = 7, kEach = 0.5, kThin = 1.2;
            for (double a = -kAround; a <= kAround; a += kEach) {
                for (double b = -kAround; b <= kAround; b += kEach) {
                    // The middle of the thing is where this looks at.
                    const Vector from = Vector{8, -4, 6} + right * a + up * b;
                    double nearest = -1e9, last = -1e9;
                    for (size_t i = 0; i + 3 < shown.seen.size(); i += 4) {
                        Vector corner[4];
                        for (size_t k = 0; k < 4; k++) corner[k] = Vector{static_cast<double>(shown.seen[i + k].x), static_cast<double>(shown.seen[i + k].y), static_cast<double>(shown.seen[i + k].z)} - from;
                        for (const auto& [p, q, r] : {std::array<size_t, 3>{0, 1, 2}, std::array<size_t, 3>{1, 3, 2}}) {
                            const auto flat = [&](const Vector& way) { return std::array<double, 2>{dot(way, right), dot(way, up)}; };
                            const auto one = flat(corner[p]), two = flat(corner[q]), three = flat(corner[r]);
                            const double whole = (two[0] - one[0]) * (three[1] - one[1]) - (two[1] - one[1]) * (three[0] - one[0]);
                            if (std::fabs(whole) < 1e-9) continue;
                            const double t = (-one[0] * (three[1] - one[1]) + one[1] * (three[0] - one[0])) / whole, s = (-(two[0] - one[0]) * one[1] + (two[1] - one[1]) * one[0]) / whole;
                            if (t < 0 || s < 0 || t + s > 1) continue;
                            last = dot(corner[p] + (corner[q] - corner[p]) * t + (corner[r] - corner[p]) * s, eye);
                            nearest = std::max(nearest, last);
                        }
                    }
                    if (nearest < -1e8) continue;
                    places++;
                    wrong += last < nearest - kThin;
                }
            }
            check(places > 200 && wrong * 50 < places, "way " + std::to_string(number) + ": " + std::to_string(wrong) + " of " + std::to_string(places) + " places show something behind it");
        }
    }
}

}  // namespace

int main() {
    lift();
    wait();
    carry();
    fly();
    hide();
    turn();
    return result();
}
