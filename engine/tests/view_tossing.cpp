// What the player lifts, carries and throws (view/tossing.h): it comes up from place to place without a jump and never beyond, begins and ends when the game
// says so, and flies exactly where the game has it. Its faces are in the right order from wherever one sees it (view/shape_maker.h). No game, no window.
#include "view/tossing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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
    explicit Room(const Form& of = pot()) : form(of) {
        link.hero = true;
        clay.weighs = 1;
        camera.aim(1);
    }
    enum State { kStands, kBorne, kFlies };
    // The game has the pot here now, and draws it so far above the place where it would touch the floor. Returns where it is seen, from there.
    Vector step(State state, double x, double y, double above = 0, int passed = 1) {
        stands.assign(2, {});
        Stand &hero = stands[0], &thing = stands[1];
        hero.type = &link;
        hero.instance = 1;
        hero.middle = hero.x = him.x;
        hero.y = him.y;
        hero.spot.y = hero.spot.foot = him.y + kFeet;
        hero.spot.order = him.y;
        hero.level = kLevelUpper;
        hero.lifting = lifting;
        thing.type = &clay;
        thing.instance = 2;
        thing.form = &form;
        thing.x = thing.middle = thing.touch.x = x;
        thing.y = y - above - kLowest;
        thing.left = x - form.width / 2.0;
        thing.spot.y = thing.spot.foot = thing.touch.y = y;
        thing.spot.order = him.y + 20;  // The game draws it over him.
        thing.top = y - form.rows() - above;
        thing.touch.air = above;
        thing.touch.half = 6;
        thing.level = kLevelAboveUpper;
        thing.borne = state == kBorne;
        const Vector there = SolidThings::seen_at(thing, camera);
        tossing.move(stands, camera, passed);
        at = SolidThings::seen_at(thing, camera);
        return at - there;
    }
    // He lifts it, and this is the step of that, from 1 on: the game puts it from place to place, by his drawing. After the last one he carries it.
    Vector lifts(int number, int passed = 1) {
        constexpr double kPictures = 16.0 / 60;
        constexpr int kLast = 5;
        const double picture = (number - 1) * kPictures;
        const int shown = static_cast<int>(picture + 1e-6);
        lifting = {};
        if (shown >= kLast) return step(kBorne, him.x, him.y, kCarried - kLowest, passed);
        lifting = {static_cast<float>(picture), false, static_cast<int8_t>(way.x), static_cast<int8_t>(way.y)};
        return at_place(shown, passed);
    }
    // And here he puts it down. False after the last one, when the game lays it on the floor.
    bool puts_down(int number) {
        constexpr double kPictures = 20.0 / 60, kFirst = 5.99;
        const double picture = kFirst - number * kPictures;
        if (picture < 1) return false;
        lifting = {static_cast<float>(picture), true, static_cast<int8_t>(way.x), static_cast<int8_t>(way.y)};
        at_place(static_cast<int>(picture), 1);
        return true;
    }
    // The game's four places (Link_PickupObjPos in __Link.gml)
    Vector at_place(int picture, int passed) {
        const int which = std::clamp(picture - 2, 0, 2);
        constexpr double kAside[] = {13, 10, 5}, kBeside[] = {10, 13, 16}, kBehind[] = {15, 16, 17}, kBefore[] = {2, 12, 16};
        const double up = way.x != 0 ? kBeside[which] : way.y < 0 ? kBehind[which] : kBefore[which], lowest = him.y - up + kLowest, foot = std::max(lowest, him.y);
        return step(kBorne, him.x + way.x * kAside[which], foot, foot - lowest, passed);
    }
    const Stand& seen() const { return stands[1]; }
    double leans() const { return 2 * std::acos(std::min(seen().turn.w, 1.0)); }
    // How far its lowest corner is over the floor
    double above() const { return seen().spot.foot - seen().top - form.rows(); }

    static constexpr double kLowest = 1, kFeet = 1, kCarried = 18;  // rows of their drawings below their places, and over his head
    ThingType link, clay;
    const Form form;
    std::vector<Stand> stands;
    Stand::Lifting lifting;
    Vector way{1, 0, 0};    // where he looks to, and stands before the pot
    TiltedCamera camera;
    Tossing tossing;
    Vector him{100, 100, 0}, at;
};

const Vector kWays[] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
const char* name_of(const Vector& way) { return way.x > 0 ? "to the right" : way.x < 0 ? "to the left" : way.y > 0 ? "to the front" : "to the back"; }

// Where the middles of his hands are in the game's drawings of him, from his place: to the right and down. Seen from behind they are before him, and his
// elbows say how low.
struct Hands {
    Vector one, other;
};
Hands hands_of(const Vector& way) {
    if (way.x != 0) return {{way.x * 6, -1, 0}, {way.x * 6, -1, 0}};
    const double row = way.y > 0 ? -4.5 : -7;
    return {{-6, row, 0}, {6, row, 0}};
}

// The corners of its faces as one sees them, four for each
std::vector<std::array<double, 2>> shown_corners(const Room& room, const ShapeFaces& shape) {
    const Vector middle{8, -3.9, 5.8};
    std::vector<std::array<double, 2>> corners;
    for (const auto& seen : shape.seen) {
        const Vector corner{static_cast<double>(seen.x), static_cast<double>(seen.y), static_cast<double>(seen.z)};
        const Vector at = room.at + middle + turned(corner - middle, room.seen().turn);
        corners.push_back({at.x, at.y * room.camera.cosine() - at.z * room.camera.sine()});
    }
    return corners;
}

// How far it is from there to the nearest place of the pot, as one sees both.
double far_from(const Room& room, const ShapeFaces& shape, const Vector& hand) {
    const Stand& hero = room.stands[0];
    const Vector from{hero.middle + hand.x, hero.spot.y * room.camera.cosine() + (hand.y - Room::kFeet) * room.camera.upright(), 0};
    const std::vector<std::array<double, 2>> shown = shown_corners(room, shape);
    double nearest = 1e9;
    for (size_t i = 0; i + 3 < shown.size(); i += 4) {
        Vector corners[4];
        for (size_t k = 0; k < 4; k++) corners[k] = Vector{shown[i + (k ^ k >> 1)][0], shown[i + (k ^ k >> 1)][1], 0} - from;
        bool left = false, right = false;
        for (size_t k = 0; k < 4; k++) {
            const Vector &a = corners[k], along = corners[(k + 1) % 4] - a;
            const double side = along.x * a.y - along.y * a.x, whole = dot(along, along);
            (side > 0 ? left : right) = true;
            nearest = std::min(nearest, length(a + along * std::clamp(whole > 0 ? -dot(a, along) / whole : 0.0, 0.0, 1.0)));
        }
        if (left != right) return 0;
    }
    return nearest;
}

// The lowest place of the pot that one sees, in the rows of his drawing
double lowest_of(const Room& room, const ShapeFaces& shape) {
    const Stand& hero = room.stands[0];
    double lowest = -1e9;
    for (const auto& [across, down] : shown_corners(room, shape)) lowest = std::max(lowest, down);
    return (lowest - hero.spot.y * room.camera.cosine()) / room.camera.upright() + Room::kFeet;
}

// From the floor to over his head, from each of the four sides
void lift() {
    SolidPlace place;
    place.rows = 13;
    ShapeFaces shape;
    add_shape(ThingShape::kPot, place, kFineShapes, shape);
    constexpr double kHand = 1.5;  // from its middle to its edge
    constexpr int kOff = 5, kHas = 6, kHeaves = 13, kArmsUp = 16, kStill = 24;  // steps
    constexpr double kRaised = -14.5, kOverHead = -17.2;  // rows of his drawing: his raised hands, and his cap
    for (const Vector& way : kWays) {
        const std::string name = name_of(way);
        Room room;
        room.way = way;
        const Hands hands = hands_of(way);
        check(length(room.step(Room::kStands, 100 + 16 * way.x, 100 + 16 * way.y + Room::kLowest)) == 0 && room.seen().turn.is_none(), name + ": what stands does not move");
        const Vector stood = room.at;
        Vector last = room.at;
        double quickest = 0;
        int quick = 0;
        for (int number = 1; number <= kStill; number++) {
            room.lifts(number);
            const std::string step = ", step " + std::to_string(number);
            const double went = length(room.at - last), far = std::min(far_from(room, shape, hands.one), far_from(room, shape, hands.other)) - kHand, low = lowest_of(room, shape);
            if (std::getenv("TELL")) std::printf("%-12s %2d  at %6.2f %6.2f %5.2f  above %5.2f leans %5.1f  far %5.2f low %6.2f  went %5.2f\n", name.c_str(), number, room.at.x - 100, room.at.y - 100, room.at.z, room.above(), room.leans() * 57.3, far, low, went);
            if (went > quickest) quickest = went, quick = number;
            if (number < kOff) check(room.above() < 0.6 && length(room.at - stood) < 1.5 && room.leans() > 0.04 && room.leans() < 0.18, name + ": while he grips it it only tips" + step);
            if (number >= kHas && number < kArmsUp) {
                check(far < 2, name + ": his hands are at it, " + std::to_string(far) + step);
                check(low > hands.one.y - kHand, name + ": and it is not ahead of them, " + std::to_string(low) + step);
            }
            if (number > kHas + 1 && number < kHeaves) check(went < 1, name + ": it is heavy" + step);
            if (number == kArmsUp) check(std::fabs(low - kRaised) < 1.5, name + ": when his arms are up it is up, " + std::to_string(low));
            if (number > kArmsUp) check(std::fabs(room.at.x + 8 - 100) < 1e-6 && std::fabs(low - kOverHead) < 1.6, name + ": and over his head, " + std::to_string(low) + step);
            last = room.at;
        }
        check(quick == kArmsUp && quickest < 16, name + ": it goes with his arms, " + std::to_string(quickest) + " in step " + std::to_string(quick));
        check(length(room.lifts(kStill + 1)) == 0 && room.seen().turn.is_none(), name + ": then it is still, where the game has it");
    }
}

void wait() {
    Room room;
    room.step(Room::kStands, 116, 101);
    for (int number = 1; number <= 14; number++) room.lifts(number);
    const Vector there = room.at;
    const Turn turn = room.seen().turn;
    for (int i = 0; i < 5; i++) room.lifts(14, 0);
    const Turn& now = room.seen().turn;
    check(length(room.at - there) == 0 && is_same(now.x, turn.x) && is_same(now.y, turn.y) && is_same(now.w, turn.w), "while the game waits nothing moves");
    // A slow device shows every other step, and that is the same way.
    Room other, slow;
    other.step(Room::kStands, 116, 101), slow.step(Room::kStands, 116, 101);
    for (int number = 1; number <= 30; number++) {
        other.lifts(number);
        if (number % 2 == 0) slow.lifts(number, 2);
        if (number % 2 == 0) check(length(other.at - slow.at) < 0.1, "two steps at once: " + std::to_string(length(other.at - slow.at)) + " in step " + std::to_string(number));
    }
}

// Somebody hits him while he has it before him. Then it flies out of his hands, and in the game it does so from over his head on.
void drop() {
    for (const int number : {3, 9, 14, 17}) {
        Room room;
        room.step(Room::kStands, 116, 101);
        for (int i = 1; i <= number; i++) room.lifts(i);
        room.lifting = {};
        Vector last = room.at;
        for (int i = 0; i < 25; i++) {
            const Vector left = room.step(Room::kFlies, 100 + 4 * i, 100, 18);
            check(length(room.at - last) < 9, "it comes out of his hands without a jump: " + std::to_string(length(room.at - last)) + " in step " + std::to_string(number) + " + " + std::to_string(i));
            if (i == 24) check(length(left) < 0.1, "and flies where the game has it: " + std::to_string(length(left)));
            last = room.at;
        }
    }
}

// The same way back, to the floor before him
void put_down() {
    for (const Vector& way : kWays) {
        Room room;
        room.way = way;
        const std::string name = name_of(way);
        room.step(Room::kStands, 100 + 16 * way.x, 100 + 16 * way.y + Room::kLowest);
        const Vector stood = room.at;
        for (int number = 1; number <= 40; number++) room.lifts(number);
        Vector last = room.at;
        for (int number = 0; room.puts_down(number); number++) {
            check(length(room.at - last) < 15, name + ": it goes down without a jump: " + std::to_string(length(room.at - last)));
            last = room.at;
        }
        check(length(room.at - stood) < 0.5, name + ": and touches the floor when he lets it go: " + std::to_string(length(room.at - stood)));
    }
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

// He looks north and lifts it over his head. The game draws it over him at once.
void hide() {
    Room room;
    room.way = {0, -1, 0};
    room.step(Room::kStands, 100, 85);
    bool is_over = false;
    for (int number = 1; number <= 30; number++) {
        room.lifts(number);
        const bool is_now = room.seen().level == kLevelAboveUpper;
        check(is_now || (room.seen().level == kLevelUpper && room.seen().spot.order < room.him.y), "what was behind him is still there");
        check(is_now || !is_over, "it comes before him once");
        check(is_now == number >= 16, "when his arms go up, step " + std::to_string(number));
        is_over = is_now;
    }
    for (int number = 0; room.puts_down(number); number++) {
        const bool is_now = room.seen().level == kLevelAboveUpper;
        check(is_over || !is_now, "and goes behind him once");
        is_over = is_now;
    }
    check(!is_over, "before it touches the floor");
    Room other;
    other.step(Room::kStands, 116, 101);
    for (int number = 1; number <= 30; number++) {
        other.lifts(number);
        check(other.seen().level == kLevelAboveUpper, "what was beside him never is behind him");
    }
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
    drop();
    put_down();
    carry();
    fly();
    hide();
    turn();
    return result();
}
