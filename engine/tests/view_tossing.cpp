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
#include "tests/model_pack.h"
#include "view/all_around.h"
#include "view/figures.h"
#include "view/forms.h"
#include "view/pots.h"
#include "view/pumpkins.h"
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
        thing.lifting = lifting;
        thing.lifting.x = static_cast<int8_t>(way.x), thing.lifting.y = static_cast<int8_t>(way.y);
        const Vector there = SolidThings::seen_at(thing, camera);
        tossing.move(stands, camera, passed, crowns);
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
        lifting = {static_cast<float>(picture), false, static_cast<int8_t>(side.x), static_cast<int8_t>(side.y)};
        return at_place(shown, passed);
    }
    // And here he puts it down. False after the last one, when the game lays it on the floor.
    bool puts_down(int number) {
        constexpr double kPictures = 20.0 / 60, kFirst = 5.99;
        const double picture = kFirst - number * kPictures;
        if (picture < 1) return false;
        lifting = {static_cast<float>(picture), true, static_cast<int8_t>(side.x), static_cast<int8_t>(side.y)};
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
    void look(const Vector& to) { way = side = to; }
    // An eye that goes around him looks this way and so far down, in degrees. It sees another side of him: to the right and before him in its picture.
    void look(const Vector& to, double turn, double down) {
        TiltedCamera::Follow eye;
        eye.x = him.x, eye.y = him.y;
        eye.turn = turn, eye.down = down;
        camera.take(eye);
        const Vector shown = from_eye(him + to) - him;
        way = to;
        side = std::fabs(shown.x) > std::fabs(shown.y) ? Vector{shown.x > 0 ? 1.0 : -1.0, 0, 0} : Vector{0, shown.y > 0 ? 1.0 : -1.0, 0};
    }
    // The room turned around him until that eye looks north, as today's camera does
    Vector from_eye(const Vector& place) const {
        const Vector off = place - him;
        const double east = static_cast<double>(camera.ahead().x), north = -static_cast<double>(camera.ahead().y);
        return him + Vector{north * off.x + east * off.y, north * off.y - east * off.x, off.z};
    }

    Vector way{1, 0, 0}, side{1, 0, 0};  // where he looks to, and stands before the pot, and how his drawing has that
    TiltedCamera camera;
    Tossing tossing;
    Tossing::Crowns crowns{};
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

constexpr double kMiddle = -3.9;  // of the pot, from its foot in the south

// Where a place of the room is in the picture, counted from his feet, in pixels of the game as they are there
Vector shown_at(const Room& room, const Vector& at) {
    const Stand& hero = room.stands[0];
    const TiltedCamera::Point place = room.camera.project(at.x, at.y, at.z), feet = room.camera.project(hero.middle, hero.spot.y, 0);
    return {(place.x - feet.x) / feet.size, (place.y - feet.y) / feet.size, 0};
}
// And one in his drawing, so far to the right of him and so many rows below his place. It stands before the eye, wherever that is.
Vector in_drawing(const Room& room, double right, double row) {
    const Stand& hero = room.stands[0];
    const double east = static_cast<double>(room.camera.ahead().x), south = static_cast<double>(room.camera.ahead().y);
    return shown_at(room, Vector{hero.middle - south * right, hero.spot.y + east * right, 0} + SolidThings::leaning(room.camera) * (Room::kFeet - row));
}

// How near one row of a drawing is for the depth of the picture, and how high it is there. What is nearer has more.
Vector row_of(const Room& room, const Stand& stand, double before, double row) {
    const Matrix from = room.camera.standing(stand.spot, stand.middle, before);
    const double far = static_cast<double>(from.at[14]);
    return {0, (static_cast<double>(from.at[5]) * row + static_cast<double>(from.at[13])) / far, (static_cast<double>(from.at[7]) * row + static_cast<double>(from.at[15])) / far};
}
// A gem and a bomb are drawings as he is. By how much the lowest row of one is nearer than that of his which is as high in the picture.
double before_him(const Room& room) {
    const Stand &hero = room.stands[0], &thing = room.stands[1];
    const Vector its = row_of(room, thing, Figures::kBefore + (thing.behind_him ? 0 : Figures::kOverHim * thing.in_hands), thing.top + thing.form->rows());
    const Vector feet = row_of(room, hero, Figures::kBefore, hero.spot.foot), above = row_of(room, hero, Figures::kBefore, hero.spot.foot - 1);
    return its.z - feet.z - (above.z - feet.z) * (its.y - feet.y) / (above.y - feet.y);
}

// The corners of its faces as one sees them, four for each
std::vector<std::array<double, 2>> shown_corners(const Room& room, const ShapeFaces& shape) {
    const Vector middle{8, kMiddle, 5.8}, held = SolidThings::in_hands(room.seen(), kMiddle, room.camera);
    std::vector<std::array<double, 2>> corners;
    for (const auto& seen : shape.seen) {
        const Vector corner{static_cast<double>(seen.x), static_cast<double>(seen.y), static_cast<double>(seen.z)};
        const Vector at = shown_at(room, room.at + held + middle + turned(corner - middle, room.seen().turn));
        corners.push_back({at.x, at.y});
    }
    return corners;
}

// How far it is from there to the nearest place of the pot, as one sees both.
double far_from(const Room& room, const ShapeFaces& shape, const Vector& hand) {
    const Vector from = in_drawing(room, hand.x, hand.y);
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
    double lowest = -1e9;
    for (const auto& [across, down] : shown_corners(room, shape)) lowest = std::max(lowest, down);
    constexpr double kTall = 16;
    return Room::kFeet - lowest / in_drawing(room, 0, Room::kFeet - kTall).y * kTall;
}

// From the floor to over his head, from each of the four sides
void lift() {
    SolidPlace place;
    place.rows = 13;
    ShapeFaces shape;
    add_shape(ThingShape::kPot, place, kFineShapes, shape);
    constexpr double kHand = 1.6;  // from its middle to its edge
    constexpr int kOff = 5, kHas = 6, kHeaves = 13, kArmsUp = 16, kStill = 24;  // steps
    constexpr double kRaised = -14.5, kOverHead = -17.2;  // rows of his drawing: his raised hands, and his cap
    for (const Vector& way : kWays) {
        const std::string name = name_of(way);
        Room room;
        room.look(way);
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
                check(far < 2.1, name + ": his hands are at it, " + std::to_string(far) + step);
                check(low > hands.one.y - kHand, name + ": and it is not ahead of them, " + std::to_string(low) + step);
            }
            if (number > kHas + 1 && number < kHeaves) check(went < 1, name + ": it is heavy" + step);
            if (number == kArmsUp) check(std::fabs(low - kRaised) < 1.5, name + ": when his arms are up it is up, " + std::to_string(low));
            if (number > kArmsUp) check(std::fabs(room.at.x + 8 - 100) < 1e-6 && std::fabs(low - kOverHead) < 1.7, name + ": and over his head, " + std::to_string(low) + step);
            last = room.at;
        }
        check(quick == kArmsUp && quickest < 16, name + ": it goes with his arms, " + std::to_string(quickest) + " in step " + std::to_string(quick));
        check(length(room.lifts(kStill + 1)) == 0 && room.seen().turn.is_none(), name + ": then it is still, where the game has it");
    }
}

// The same for an eye behind him: wherever it looks from, the pot is where the drawing that it sees has his hands.
void go_around() {
    SolidPlace place;
    place.rows = 13;
    ShapeFaces shape;
    AllAround::set(true);  // It has another half for him.
    add_shape(ThingShape::kPot, place, kFineShapes, shape);
    AllAround::set(false);
    constexpr int kHas = 6, kArmsUp = 16, kStill = 24;
    for (const double down : {12.0, 50.0}) {
        for (const double turned : {0.0, 30.0, 90.0, 200.0, 250.0}) {
            for (const Vector& way : kWays) {
                Room room;
                room.look(way, turned, down);
                const std::string name = std::string(name_of(way)) + ", from " + std::to_string(static_cast<int>(turned)) + " and " + std::to_string(static_cast<int>(down)) + " down";
                const Hands hands = hands_of(room.side);
                room.step(Room::kStands, 100 + 16 * way.x, 100 + 16 * way.y + Room::kLowest);
                for (int number = 1; number <= kStill; number++) {
                    room.lifts(number);
                    const double far = std::min(far_from(room, shape, hands.one), far_from(room, shape, hands.other)) - 1.5, low = lowest_of(room, shape);
                    if (std::getenv("TELL")) std::printf("%-40s %2d  far %5.2f low %6.2f\n", name.c_str(), number, far, low);
                    if (number >= kHas && number < kArmsUp) check(far < 2.5, name + ": his hands are at it, " + std::to_string(far) + ", step " + std::to_string(number));
                    if (number >= kArmsUp) check(before_him(room) > 0, name + ": and his cap hides nothing of one that is a drawing, step " + std::to_string(number));
                }
                const Vector middle = room.at + Vector{8, kMiddle, 0} + SolidThings::in_hands(room.seen(), kMiddle, room.camera);
                const double aside = shown_at(room, middle).x, low = lowest_of(room, shape);
                check(std::fabs(aside) < 0.1 && std::fabs(low + 17.2) < 1.6, name + ": then it is over his head, " + std::to_string(aside) + " and " + std::to_string(low));
                // For the depth of the picture it is before his cap, which is nearer than his feet.
                constexpr double kCap = 19;
                const Vector feet{room.stands[0].middle, room.stands[0].spot.y, 0}, off = middle - feet;
                const double sine = room.camera.sine(), cosine = room.camera.cosine();
                const double nearer = SolidThings::nearer_in_hands(room.seen(), {8, static_cast<float>(kMiddle), 6, 6, 11.6f}, room.camera)
                    - (off.x * static_cast<double>(room.camera.ahead().x) + off.y * static_cast<double>(room.camera.ahead().y)) * sine + off.z * cosine;
                const double cap = Figures::kBefore + kCap * cosine / std::max(sine, 0.3);
                check(nearer > cap, name + ": and he hides nothing of it, " + std::to_string(nearer) + " and " + std::to_string(cap));
            }
        }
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
        room.look(way);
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

// A load stands by its axis in the hollow, even when the eye circles the player or his feet take uneven steps.
void on_hat() {
    for (const double turn : {-1.0, 0.0, 90.0, 195.0}) {
        Room room;
        if (turn >= 0) room.look({1, 0, 0}, turn, 15);
        for (int step = 1; step <= 40; step++) {
            const double across = std::sin(step * 0.2), up = 19 + std::cos(step * 0.4);
            room.crowns[0] = {across, up, step > 30 ? 90.0 : 0.0};
            if (step > 24) room.him.x += 1.5;
            room.lifts(step);
            if (step < 24) continue;
            check(room.seen().spun == (step > 30 ? 2 : 0), "the painted teeth go round with her");
            const Vector axis = room.at + Vector{kPotX, kPotY, 0} + SolidThings::in_hands(room.seen(), kPotY, room.camera);
            const Vector right{-room.camera.ahead().y, room.camera.ahead().x, 0};
            const Vector seat = room.him + Vector{0, Room::kFeet, 0} + right * across + SolidThings::leaning(room.camera) * up;
            check(room.seen().on_hat && length(axis - seat) < 0.01 && room.seen().turn.is_none(), "the pot stands upright in the hollow");
        }
    }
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

// What it breaks into begins where one saw it in the last picture, turned like that, and goes on like that.
void breaks() {
    constexpr int kPot = 2;
    const auto is_gone = [](int instance) { return instance == kPot; };
    const auto is_there = [](const Room& room, const Tossing::Last& last) {
        const Vector middle{8, -6, 6}, point{3, -2, 11}, corner = SolidThings::seen_at(room.seen(), room.camera) + SolidThings::in_hands(room.seen(), middle.y, room.camera);
        const Vector seen = corner + middle + turned(point - middle, room.seen().turn);
        return length(last.corner_of(middle) + turned(point, last.turn) - seen) < 1e-9;
    };
    Room room;
    room.step(Room::kStands, 100, 104);
    const Tossing::Last* last = room.tossing.last_at(100, 104 - Room::kLowest, is_gone);
    check(last && is_there(room, *last) && last->turn.is_none() && length(last->went) == 0 && last->whirls == 0 && !last->borne && !last->flies, "one that nobody has touched");
    check(!room.tossing.last_at(100, 104 - Room::kLowest, [](int) { return false; }), "but not as long as it is there");
    check(!room.tossing.last_at(130, 104, is_gone), "nor from somewhere else");
    for (int number = 1; number <= 40; number++) {
        room.lifts(number);
        last = room.tossing.last_at(room.seen().x, room.seen().y, is_gone);
        check(last && last->borne && is_there(room, *last), "one in his hands, step " + std::to_string(number));
    }
    for (int i = 0; i <= 16; i++) {
        const Tossing::Last before = *room.tossing.last_at(room.seen().x, room.seen().y, is_gone);
        room.step(Room::kFlies, 100 + 4 * i, 99, 18 - 0.05 * i * i);
        last = room.tossing.last_at(room.seen().x, room.seen().y, is_gone);
        if (!last) return check(false, "it is known in the air");
        check(last->flies && is_there(room, *last) && is_same(last->above, 18 - 0.05 * i * i), "one in the air, step " + std::to_string(i));
        if (i < 14) continue;
        const Vector way = last->corner - before.corner;
        const Turn next = turned(before.turn, turn_around(before.axis, before.whirls));
        check(length(way - last->went) < 1e-6 && last->went.x > 3.9, "it goes on as it went");
        const double off = length(turned(Vector{0, 0, 1}, next) - turned(Vector{0, 0, 1}, last->turn));
        check(off < 0.03 && last->axis.y > 0.9 && last->whirls > 0.1, "and turns on as it turned, " + std::to_string(off) + ", " + std::to_string(last->axis.y) + ", " + std::to_string(last->whirls));
    }
    room.tossing.clear();
    check(!room.tossing.last_at(room.seen().x, room.seen().y, is_gone), "in another room nothing of it is known");
    // An eye that goes around him sees it somewhere else in his hands.
    for (const double turn : {0.0, 70.0, 200.0}) {
        Room around;
        around.look({1, 0, 0}, turn, 30);
        around.step(Room::kStands, 116, 104);
        for (int number = 1; number <= 30; number++) {
            around.lifts(number);
            last = around.tossing.last_at(around.seen().x, around.seen().y, is_gone);
            check(last && is_there(around, *last), "from " + std::to_string(turn) + " degrees, step " + std::to_string(number));
        }
    }
}

// He looks north and lifts it over his head. The game draws it over him at once.
void hide() {
    Room room;
    room.look({0, -1, 0});
    room.step(Room::kStands, 100, 85);
    bool is_over = false;
    for (int number = 1; number <= 30; number++) {
        room.lifts(number);
        const bool is_now = room.seen().level == kLevelAboveUpper;
        check(is_now || (room.seen().level == kLevelUpper && room.seen().spot.order < room.him.y), "what was behind him is still there");
        check(is_now || !is_over, "it comes before him once");
        check(is_now == (number >= 16), "when his arms go up, step " + std::to_string(number));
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
    for (int body = 0; body < 2 + kPumpkins; body++) {
        for (int number = 0; number < 27; number++) {
            if (number == 13) continue;
            const Vector eye = unit({static_cast<double>(number / 9 - 1), static_cast<double>(number / 3 % 3 - 1), static_cast<double>(number % 3 - 1)});
            SolidPlace place;
            place.rows = 16;
            place.eye[0] = eye.x, place.eye[1] = eye.y, place.eye[2] = eye.z;
            ShapeFaces shown;
            if (body < 2) add_shape(body == 0 ? ThingShape::kPot : ThingShape::kSkull, place, kFineShapes, shown);
            else add_pumpkin(body - 2, place, true, shown);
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
                        if ((shown.seen[i].colour >> 24 & 31) == Matter::kShade) continue;  // the light of a candle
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
            check(places > 200 && wrong * 50 < places, "body " + std::to_string(body) + ", way " + std::to_string(number) + ": " + std::to_string(wrong) + " of " + std::to_string(places) + " places show something behind it");
        }
    }
}

}  // namespace

int main() {
    open_models();
    lift();
    go_around();
    wait();
    drop();
    put_down();
    carry();
    on_hat();
    fly();
    breaks();
    hide();
    turn();
    return result();
}
