// The eye behind the player (view/follower.h) in a few rooms that are written down here: it stays in a closed room, or over walls that lean back for it, goes
// right behind him through a door, and nowhere does it jump.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/follower.h"

using namespace beyond;

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180, kPace = 1.94, kAspect = 16.0 / 9;

struct Box {
    double left = 0, top = 0, right = 0, bottom = 0;
    bool has(double x, double y) const { return x >= left && x < right && y >= top && y < bottom; }
};

// Two halls with a door between them, and one with a corner that reaches into it. Walls are 40 pixels thick.
class Halls : public EyeRooms {
public:
    static constexpr int kWest = 1, kCornered = 3;
    static constexpr Box kAll[] = {{0, 0, 256, 224}, {256, 0, 512, 224}, {600, 0, 856, 256}}, kFree[] = {{40, 40, 216, 184}, {296, 40, 472, 184}, {640, 40, 816, 216}};
    static constexpr Box kCorner = {640, 128, 728, 216};

    explicit Halls(bool vaulted = false) {
        Door east, west;
        east.x = 216, east.y = 96, east.across = 1;
        west.x = 296 - Door::kDeep, west.y = 96, west.across = -1;
        east.vaulted = west.vaulted = vaulted;
        doors_ = {east, west};
    }
    int room_at(double x, double y) const override {
        for (int room = kWest; room <= kCornered; room++) {
            if (kAll[room - 1].has(x, y)) return room;
        }
        return kNone;
    }
    bool is_closed(int) const override { return true; }
    double foot_of(int) const override { return 0; }
    bool is_free(int room, double x, double y) const override { return kFree[room - 1].has(x, y) && !(room == kCornered && kCorner.has(x, y)); }
    double top_at(double, double) const override { return 0; }
    double floor_at(double, double) const override { return 0; }
    const std::vector<Door>& doors() const override { return doors_; }
    Edges edges() const override { return {0, 0, 856, 256}; }

private:
    std::vector<Door> doors_;
};

// A field with a cliff in the south, as high as a house
class Field : public EyeRooms {
public:
    static constexpr double kCliff = 150, kHigh = 60;
    int room_at(double, double) const override { return 0; }
    bool is_closed(int) const override { return false; }
    double foot_of(int) const override { return 0; }
    bool is_free(int, double, double) const override { return true; }
    double top_at(double, double y) const override { return y > kCliff ? kHigh : 0; }
    double floor_at(double, double) const override { return 0; }
    const std::vector<Door>& doors() const override { return none_; }
    Edges edges() const override { return {0, 0, 512, 512}; }

private:
    std::vector<Door> none_;
};

// A hall with a higher floor in its east, over whose edge the eye looks at him there
class Ledge : public EyeRooms {
public:
    static constexpr double kEdge = 128, kHigh = 22;
    static constexpr Box kFree = {40, 40, 296, 184};
    int room_at(double, double) const override { return 1; }
    bool is_closed(int) const override { return true; }
    double foot_of(int) const override { return 0; }
    bool is_free(int, double x, double y) const override { return kFree.has(x, y); }
    double top_at(double x, double) const override { return floor_at(x, 0); }
    double floor_at(double x, double) const override { return x > kEdge ? kHigh : 0; }
    const std::vector<Door>& doors() const override { return none_; }
    Edges edges() const override { return {0, 0, 336, 224}; }

private:
    std::vector<Door> none_;
};

struct Place {
    double x = 0, y = 0, z = 0;
    double to(const Place& other) const { return std::hypot(x - other.x, y - other.y, z - other.z); }
};

Place place_of(const TiltedCamera::Follow& eye) {
    const double level = eye.away * std::cos(eye.down * kDegree);
    return {eye.x - std::sin(eye.turn * kDegree) * level, eye.y + std::cos(eye.turn * kDegree) * level, eye.z + eye.away * std::sin(eye.down * kDegree)};
}

// How far a place is behind the faces of the walls that lean, and how high these are there
double height_there(const Leaning& walls, const Place& at) {
    const auto height_of = [&](int side) {
        const double beyond = walls.past_side(side, at.x, at.y);
        if (beyond <= 0) return 0.0;
        const double low = Leaning::kBack * walls.sides[side] * walls.high();
        if (beyond < low) return beyond / (Leaning::kBack * walls.sides[side]);
        if (walls.above[side] <= 0) return 1e6;
        return walls.high() + (beyond - low) / std::tan(Leaning::kFlat * walls.above[side]);
    };
    const double across = std::max(height_of(Leaning::kWest), height_of(Leaning::kEast));
    const double down = std::max(height_of(Leaning::kNorth), height_of(Leaning::kSouth));
    return walls.corner ? std::min(across, down) : std::max(across, down);
}
// So far a place in the air is behind them there. One sees through the back of a wall, so a pixel or two do no harm.
double out_there(const Leaning& walls, const Place& at) {
    const double low = std::clamp(at.z - walls.foot, 0.0, walls.high()), over = std::max(at.z - walls.foot - low, 0.0);
    const auto out_of = [&](int side) {
        return walls.past_side(side, at.x, at.y) - Leaning::kBack * walls.sides[side] * low - std::tan(Leaning::kFlat * walls.above[side]) * over;
    };
    const double across = std::max(out_of(Leaning::kWest), out_of(Leaning::kEast));
    const double down = std::max(out_of(Leaning::kNorth), out_of(Leaning::kSouth));
    return walls.corner ? std::min(across, down) : std::max(across, down);
}

// Somebody walks through rooms with the eye behind him. It keeps the worst of all that must not be.
struct Walk {
    const EyeRooms& rooms;
    Follower follower{};
    Follower::Wish wish{};
    double x = 0, y = 0;
    Place eye{};
    bool begun = false;
    double furthest_out = 0, longest_jump = 0, nearest = 1e6, steepest = 0;
    int hidden = 0, longest_hidden = 0;

    explicit Walk(const EyeRooms& where) : rooms(where) { wish.down = 12, wish.away = 88; }

    void step() {
        follower.update(rooms, x, y, 0, wish, kAspect, !begun, 1);
        const Place now = place_of(follower.eye());
        if (begun) longest_jump = std::max(longest_jump, now.to(eye));
        eye = now;
        begun = true;
        nearest = std::min(nearest, eye.to({x, y, 0}));
        steepest = std::max(steepest, follower.eye().down);
        const int here = rooms.room_at(x, y);
        // The eye is in the room, in the way through a door, or over the leaning wall.
        if (!rooms.is_free(here, eye.x, eye.y) && follower.way().much < 0.5) {
            furthest_out = std::max(furthest_out, out_there(follower.leaning(), eye));
        }
        hidden = is_hidden(here) ? hidden + 1 : 0;
        longest_hidden = std::max(longest_hidden, hidden);
    }
    bool is_hidden(int here, double foot_z = 12) const {
        for (double part = 0.1; part < 1; part += 0.02) {
            const Place at{x + (eye.x - x) * part, y + (eye.y - y) * part, foot_z + (eye.z - foot_z) * part};
            if (follower.way().much < 0.5 && !rooms.is_free(here, at.x, at.y) && at.z < height_there(follower.leaning(), at) - 1) return true;
        }
        return false;
    }
    void go(double to_x, double to_y, double turns = 0) {
        while (std::hypot(to_x - x, to_y - y) > 0.01) {
            const double far = std::hypot(to_x - x, to_y - y), part = std::min(kPace / far, 1.0);
            x += (to_x - x) * part;
            y += (to_y - y) * part;
            wish.turn = std::fmod(wish.turn + turns + 360, 360);
            step();
        }
    }
    void stand(int steps, double turns = 0) {
        for (int i = 0; i < steps; i++) {
            wish.turn = std::fmod(wish.turn + turns + 360, 360);
            step();
        }
    }
};

std::string say(double number) { return std::to_string(static_cast<int>(std::lround(number * 10))) + " tenths"; }

void test_leaning() {
    Leaning walls;
    walls.west = 40, walls.north = 40, walls.east = 216, walls.south = 184;
    const Leaning::Point still = walls.at(30, 100, 20);
    check(still.x == 30 && still.y == 100 && still.z == 20, "walls that do not lean stay where they are");
    walls.sides[Leaning::kWest] = walls.above[Leaning::kWest] = 1;
    check(walls.at(128, 112, 30).x == 128 && walls.at(128, 112, 30).y == 112, "nothing in the middle of the room leans");
    check(walls.at(216, 112, 30).x == 216 && walls.at(128, 40, 30).y == 40 && walls.at(128, 184, 30).y == 184, "walls whose side is 0 stay upright");
    const Leaning::Point top = walls.at(40, 100, walls.high());
    check(std::fabs(top.x - (40 - Leaning::kBack * walls.high())) < 1e-6 && std::fabs(top.z - walls.high()) < 1e-6, "a wall leans back by a part of its height, and stays as high");
    check(walls.at(40, 100, 0).x == 40, "and its foot stays");
    const Leaning::Point stones = walls.at(40, 100, walls.high() + 80);
    check(stones.x < top.x - 70 && stones.z < walls.high() + 10, "what is above it lies down behind it");
    check(walls.at(40 - Leaning::kEnds - 1, 100, 30).x == 40 - Leaning::kEnds - 1, "and the next room does not know of it");
    // An eye that flies in over one wall, high above and far behind (HdView::look_from_behind)
    check(walls.needed_above(walls.beyond(128, 112), 200, 0) == 0, "for an eye in the room no wall has to lean");
    bool are_enough = true, are_few = true;
    double before = 0;
    for (double beyond = 2; beyond < 260; beyond += 6) {
        walls.sides[Leaning::kWest] = walls.needed_low(beyond, 40 + beyond);
        walls.above[Leaning::kWest] = walls.needed_above(beyond, 40 + beyond, walls.sides[Leaning::kWest]);
        const Place eye{40 - beyond, 100, 40 + beyond};
        are_enough = are_enough && out_there(walls, eye) < 0.01;
        are_few = are_few && walls.above[Leaning::kWest] >= before - 0.01 && walls.above[Leaning::kWest] < 0.9;
        before = walls.above[Leaning::kWest];
    }
    check(are_enough && are_few, "and one that is behind a wall is before it again once it leans as far as that needs, and no further");
}

// A 64-pixel-wide passage
class Passage : public EyeRooms {
public:
    static constexpr Box kFree = {40, 40, 104, 240};
    int room_at(double x, double y) const override { return x >= 0 && x < 144 && y >= 0 && y < 280 ? 1 : kNone; }
    bool is_closed(int) const override { return true; }
    double foot_of(int) const override { return 0; }
    bool is_free(int, double x, double y) const override { return kFree.has(x, y); }
    double top_at(double, double) const override { return 0; }
    double floor_at(double, double) const override { return 0; }
    const std::vector<Door>& doors() const override { return none_; }
    Edges edges() const override { return {0, 0, 144, 280}; }

private:
    std::vector<Door> none_;
};

// In a hall, a passage of 64 pixels, a corner and beside a door, for every fifth degree and for 12, 30 and 50 degrees down:
// a wall over which the eye is not leans by 0; the one below it lets one see him down to his feet; nothing jumps.
void test_upright_walls() {
    const Halls halls;
    const Passage passage;
    struct Spot {
        const char* name;
        const EyeRooms& rooms;
        double x, y;
    };
    const Spot spots[] = {
        {"hall", halls, 52, 112},
        {"passage", passage, 72, 140},
        {"corner", halls, 744, 144},
        {"beside door", halls, 202, 112},
    };
    for (const Spot& spot : spots) {
        for (const double down : {12.0, 30.0, 50.0}) {
            Walk walk(spot.rooms);
            walk.wish.down = down;
            walk.x = spot.x, walk.y = spot.y;
            int upright_wrong = 0, feet_hidden = 0;
            std::string first_wrong;
            for (int deg = 0; deg < 360; deg += 5) {
                walk.wish.turn = deg;
                walk.stand(60);
                const Leaning& w = walk.follower.leaning();
                const int here = spot.rooms.room_at(walk.x, walk.y);
                const auto note = [&](int side) {
                    upright_wrong++;
                    if (first_wrong.empty()) {
                        first_wrong = " [deg=" + std::to_string(deg) + " side=" + std::to_string(side) + " corner=" + std::to_string(w.corner) +
                                      " past=" + say(w.past_side(side, walk.eye.x, walk.eye.y)) + " low=" + say(w.sides[side]) + " above=" + say(w.above[side]) + "]";
                    }
                };
                if (!w.corner) {
                    for (int side = 0; side < Leaning::kSides; side++) {
                        if (w.past_side(side, walk.eye.x, walk.eye.y) <= 0 && (w.sides[side] > 0 || w.above[side] > 0)) note(side);
                    }
                } else {
                    const int across_side = walk.eye.x > walk.x ? Leaning::kEast : Leaning::kWest;
                    const int down_side = walk.eye.y > walk.y ? Leaning::kSouth : Leaning::kNorth;
                    for (int side = 0; side < Leaning::kSides; side++) {
                        const bool is_corner_face = side == across_side || side == down_side;
                        const bool over_corner = w.past_side(across_side, walk.eye.x, walk.eye.y) > 0 && w.past_side(down_side, walk.eye.x, walk.eye.y) > 0;
                        if ((!is_corner_face || !over_corner) && (w.sides[side] > 0 || w.above[side] > 0)) note(side);
                    }
                }
                if (walk.is_hidden(here, 0)) feet_hidden++;
            }
            const std::string label = std::string(spot.name) + " at " + std::to_string(static_cast<int>(down)) + " deg";
            check(upright_wrong == 0, label + ": walls over which the eye is not lean by 0 (" + std::to_string(upright_wrong) + " leaned)" + first_wrong);
            check(feet_hidden == 0, label + ": eye sees him down to his feet (" + std::to_string(feet_hidden) + " hidden)");
            check(walk.longest_jump < 16, label + ": no jump (" + say(walk.longest_jump) + ")");
        }
    }
}

// He walks along all four walls and into all corners while a hand turns the eye all the time.
void test_room() {
    const Halls halls;
    for (const double turns : {3.0, -3.0, 1.1, 5.0}) {
        Walk walk(halls);
        walk.x = 128, walk.y = 84;
        walk.stand(60);
        check(std::fabs(walk.eye.to({128, 84, walk.follower.eye().z}) - walk.wish.away) < 3, "with room behind him it is as far away as it wants to be");
        for (int round = 0; round < 3; round++) {
            for (const auto& [x, y] : {std::pair{48.0, 180.0}, {48.0, 44.0}, {208.0, 44.0}, {208.0, 180.0}}) walk.go(x, y, turns), walk.stand(40, turns);
        }
        const std::string how = " (" + say(turns) + " of a degree in a step)";
        check(walk.furthest_out < 1.5, "the eye is never in a wall" + how + ": " + say(walk.furthest_out));
        check(walk.nearest > 62, "and always far enough away" + how + ": " + say(walk.nearest));
        check(walk.steepest < 60, "it looks no further down than today's view" + how + ": " + say(walk.steepest));
        check(walk.longest_jump < 16, "and never jumps" + how + ": " + say(walk.longest_jump));
        check(walk.longest_hidden < 6, "no wall hides him for long" + how + ": " + std::to_string(walk.longest_hidden));
    }
}

void test_corner() {
    const Halls halls;
    for (const double turns : {6.0, -6.0, 3.0}) {
        for (const auto& [x, y] : {std::pair{744.0, 144.0}, {712.0, 112.0}, {744.0, 112.0}}) {
            Walk walk(halls);
            walk.x = x, walk.y = y;
            walk.stand(40);
            walk.stand(static_cast<int>(720 / std::fabs(turns)), turns);
            const std::string where = " (" + std::to_string(static_cast<int>(x)) + ", " + std::to_string(static_cast<int>(y)) + ", " + say(turns) + ")";
            check(walk.longest_hidden < 8, "a quick hand around a corner hides him for a moment only" + where + ": " + std::to_string(walk.longest_hidden));
            check(walk.furthest_out < 1.5, "and the eye is over that corner or before it" + where + ": " + say(walk.furthest_out));
        }
    }
}

void test_vault() {
    const Halls halls(true);
    for (const int out : {-1, 1}) {
        Walk walk(halls);
        walk.x = 256 - out * 120, walk.y = 112, walk.wish.turn = out > 0 ? 90 : 270;
        walk.stand(60);
        double waits = 0, crosses = 0;
        for (int step = -80; step <= 180; step++) {
            walk.wish.door = step >= -28 && step < 100 ? walk.wish.turn : -1;
            walk.x = 256 + out * (step - 40);
            walk.step();
            const double deep = out * (walk.eye.x - 256) + 40;
            if (step == 0) waits = deep;
            if (step == 12) check(deep < -55 && std::fabs(deep - waits) < 6, "waits outside while he steps through");
            if (deep >= 0 && deep < 80) {
                check(std::fabs(walk.eye.y - 112) < 2 && walk.eye.z < 41, "under both heads, between the posts");
                crosses++;
            }
        }
        check(crosses > 36 && walk.longest_jump < 7, "the way through is one glide: " + say(walk.longest_jump));

        // The game brings him from the middle of the opening back into his lane on the last few steps.
        Walk turn(halls);
        turn.x = 256 - out * 110, turn.y = 112, turn.wish.turn = walk.wish.turn;
        turn.stand(60);
        bool clear = true;
        for (int step = -150; step <= 135; step++) {
            turn.wish.door = step >= -108 && step < 8 ? walk.wish.turn : -1;
            turn.wish.turn = walk.wish.turn + std::clamp(step - 10, 0, 90);
            turn.x = 256 + out * (40 + std::min(step, 58));
            turn.y = 112 + std::clamp(step, 0, 6);
            turn.step();
            if (out * (turn.eye.x - 256) < 40 && step >= 0) clear &= turn.eye.z < 41 && std::fabs(turn.eye.y - 112) < 9;
        }
        check(clear && turn.longest_jump < 8, "turns in the room, never through the arch: " + say(turn.longest_jump));
    }
}

// How much of the picture's width a block beside his way takes, from its left edge
double covered(const TiltedCamera::Follow& eye, const Box& block) {
    const Place from = place_of(eye);
    const double wide = std::tan(eye.view / 2 * kDegree) * eye.aspect;
    int stone = 0;
    constexpr int kColumns = 100;
    for (int column = 0; column < kColumns; column++) {
        const double aside = (2 * (column + 0.5) / kColumns - 1) * wide, across = std::sin(eye.turn * kDegree) + std::cos(eye.turn * kDegree) * aside, down = std::sin(eye.turn * kDegree) * aside - std::cos(eye.turn * kDegree);
        for (double far = 0; far < 160; far++) {
            if (!block.has(from.x + across * far, from.y + down * far)) continue;
            stone++;
            break;
        }
    }
    return static_cast<double>(stone) / kColumns;
}

// He goes past the end of a wall that stands beside him and beside the way from him to the eye.
void test_beside() {
    const Halls halls;
    for (const double x : {738.0, 746.0, 752.0}) {
        Walk walk(halls);
        walk.x = x, walk.y = 126;
        walk.stand(90);
        const double part = covered(walk.follower.eye(), Halls::kCorner);
        check(part < (x < 740 ? 0.30 : 0.25), "a wall beside its way to him is about a quarter of the picture at most, " + say(x - Halls::kCorner.right) + " pixels from him: " + say(part * 100));
        const double aside = std::fabs(walk.x - walk.eye.x) / walk.wish.away;
        check(aside < 0.26, "and he is not far from the middle: " + say(aside * 100));
        walk.go(x, 60);
        walk.go(x, 126);
        check(walk.longest_jump < 5, "it goes around that without a jolt: " + say(walk.longest_jump));
    }
}

void test_door() {
    const Halls halls;
    Walk walk(halls);
    walk.x = 120, walk.y = 112, walk.wish.turn = 90;
    walk.stand(60);
    double furthest = 0, nearest = 1e6, beside = 0, highest = 0;
    while (walk.x < 420) {
        walk.wish.door = walk.x > 190 && walk.x < 320 ? 90 : -1;
        walk.x += kPace;
        walk.step();
        const double way = walk.x - walk.eye.x;
        if (walk.x > 240 && walk.x < 290) furthest = std::max(furthest, way), nearest = std::min(nearest, way);
        if (walk.eye.x > 216 && walk.eye.x < 296) beside = std::max(beside, std::fabs(walk.eye.y - 112));
        if (walk.eye.x > 216 && walk.eye.x < 260) highest = std::max(highest, walk.eye.z);  // Then he is out of it, and it begins to rise.
    }
    check(nearest > 36 && furthest < 62, "in a door it is close behind him: " + say(nearest) + " to " + say(furthest));
    check(beside < 2, "in the middle of the way: " + say(beside));
    check(highest < 22, "and below its lintel, as long as he is in it: " + say(highest));
    check(walk.longest_jump < 9, "it goes through without a jolt: " + say(walk.longest_jump));
    walk.stand(60);
    check(std::fabs(walk.x - walk.eye.x - walk.wish.away * std::cos(walk.wish.down * kDegree)) < 3, "and is as far away as before in the end");
    check(walk.follower.way().much < 0.02, "the door is forgotten then");
}

// How much of a picture shows what lies further outside than the stones around the room, and where he is in it: from -1 to 1 across and up
struct Shown {
    double outside = 0, across = 0, up = 0;
};
Shown look(const Halls& halls, int room, const TiltedCamera::Follow& eye, double x, double y) {
    constexpr int kAcross = 32, kDown = 18;
    constexpr double kStones = Leaning::kEnds;  // They lie there as high as the walls are.
    const Place from = place_of(eye);
    const double sine = std::sin(eye.turn * kDegree), cosine = std::cos(eye.turn * kDegree), low = std::sin(eye.down * kDegree), level = std::cos(eye.down * kDegree);
    const double half = std::tan(eye.view / 2 * kDegree);
    int outside = 0;
    for (int row = 0; row < kDown; row++) {
        for (int column = 0; column < kAcross; column++) {
            const double right = ((column + 0.5) / kAcross * 2 - 1) * half * eye.aspect, up = (1 - (row + 0.5) / kDown * 2) * half;
            const double ahead = level + up * low, falls = low - up * level;
            const Box& all = Halls::kFree[room - 1];
            const auto is_beyond = [&](double height, double more) {
                const double far = falls > 0.01 ? (from.z - height) / falls : 1e4;
                const double at_x = from.x + (sine * ahead + cosine * right) * far, at_y = from.y + (-cosine * ahead + sine * right) * far;
                return at_x < all.left - more || at_x > all.right + more || at_y < all.top - more || at_y > all.bottom + more;
            };
            outside += is_beyond(0, 0) && is_beyond(kWallHeight, kStones);
        }
    }
    static_cast<void>(halls);
    const double east = x - eye.x, south = y - eye.y, along = east * sine - south * cosine, far = along * level + eye.z * low + eye.away;
    return {static_cast<double>(outside) / (kAcross * kDown), (east * cosine + south * sine) / (far * half * eye.aspect), (along * low - eye.z * level) / (far * half)};
}

// Where the scripts want to look from above the whole room is in the picture, he himself well inside of it, and little of what is outside.
void test_overview() {
    const Halls halls;
    for (const double turns : {0.0, 2.0, -5.0}) {
        for (const double turned : {0.0, 90.0, 180.0, 270.0}) {
            if (turns != 0 && turned != 0) continue;
            Walk walk(halls);
            walk.wish.down = 52, walk.wish.away = 128, walk.wish.turn = turned;
            walk.x = 128, walk.y = 84;
            walk.stand(60);
            double outside = 0, aside = 0, lowest = 0, highest = -1;
            for (const auto& [x, y] : {std::pair{48.0, 180.0}, {48.0, 44.0}, {208.0, 44.0}, {208.0, 180.0}, {48.0, 180.0}}) {
                walk.go(x, y, turns);
                for (int i = 0; i < 60; i++) {
                    walk.stand(1, turns);
                    const Shown shown = look(halls, Halls::kWest, walk.follower.eye(), walk.x, walk.y);
                    outside = std::max(outside, shown.outside), aside = std::max(aside, std::fabs(shown.across)), lowest = std::min(lowest, shown.up), highest = std::max(highest, shown.up);
                }
            }
            const std::string how = " (" + say(turned) + ", " + say(turns) + ")";
            check(outside < (turns < -4 ? 0.3 : 0.2), "from above little of what is outside is in the picture" + how + ": " + say(outside * 100));
            check(aside < 0.8 && lowest > -0.85 && highest < 0.6, "and he is" + how + ": " + say(aside * 10) + ", " + say(lowest * 10) + " to " + say(highest * 10));
            check(walk.longest_jump < 16, "it goes there without a jolt" + how + ": " + say(walk.longest_jump));
            check(walk.longest_hidden < 6, "no wall hides him then" + how + ": " + std::to_string(walk.longest_hidden));
            check(walk.steepest < 58, "and it is no steeper than today's view" + how + ": " + say(walk.steepest));
        }
    }
}

// So many degrees over the middle of the picture is a place that high, on the floor so far before the one the eye looks at.
double over_middle(const Follower& follower, double before, double high) {
    const TiltedCamera::Follow& eye = follower.eye();
    const Place from = place_of(eye), at{128 + std::sin(eye.turn * kDegree) * before, 0, high};
    const double level = (at.x - from.x) * std::sin(eye.turn * kDegree) - (170 - std::cos(eye.turn * kDegree) * before - from.y) * std::cos(eye.turn * kDegree);
    return eye.down - std::atan2(from.z - high, level) / kDegree;
}

// Whoever talks with him is in the picture with his face, also when a wall right behind him has sent the eye up: one who stands near below the words, and a queen on
// the other side of her pond at least below the edge of the picture.
void test_talk() {
    constexpr double kFace = 24, kHis = 20, kHalf = 26.5, kWords = 8;  // degrees from the middle to the edge, and to where the words end
    const Halls halls;
    for (const double far : {18.0, 28.0, 60.0, 110.0}) {
        Walk walk(halls);
        walk.wish.down = 9, walk.wish.away = 62, walk.x = 128, walk.y = 170;
        walk.stand(60);
        const double before = over_middle(walk.follower, far, kFace);
        walk.wish.talks = far;
        walk.stand(60);
        const double face = over_middle(walk.follower, far, kFace), his = over_middle(walk.follower, 0, kHis);
        const std::string how = " (" + say(far) + "): " + say(before) + " to " + say(face) + ", " + say(his);
        check(face < (far < 50 ? kWords : kHalf - 8) && face <= before + 0.1, "with a wall behind him the face of who talks is in the picture" + how);
        check(his > -kHalf + 2, "and so is his own head" + how);
        check(walk.longest_jump < 16, "and it goes there without a jolt" + how);
    }
    Walk walk(halls);
    walk.wish.down = 9, walk.wish.away = 62, walk.wish.talks = 20, walk.x = 128, walk.y = 90;
    walk.stand(60);
    check(std::fabs(walk.follower.eye().down - 9) < 1, "where there is room it stays low behind his shoulder: " + say(walk.follower.eye().down));
}

// The edge of a higher floor hides no more of him than his shoes, however near to it he stands.
void test_ledge() {
    constexpr double kShoes = 4.5;
    for (const double away : {9.0, 12.0, 16.0, 24.0, 40.0, 64.0}) {
        const Ledge ledge;
        Walk walk(ledge);
        walk.wish.turn = 270;
        walk.x = Ledge::kEdge - away, walk.y = 112;
        walk.stand(90);
        const double hidden = Ledge::kHigh - (walk.eye.z - Ledge::kHigh) * away / (walk.eye.x - Ledge::kEdge);
        check(walk.eye.x <= Ledge::kEdge || hidden < kShoes, "a higher floor " + say(away) + " behind him hides his shoes at most: " + say(hidden) + ", looking down " + say(walk.follower.eye().down));
    }
}

// Whoever has fallen into a pit is put back somewhere else in the same room. The first picture of him there is that in which the eye stays.
void test_put_back() {
    constexpr double kPlaces[][2] = {{128, 172}, {128, 52}, {52, 112}, {60, 170}};
    for (const auto& place : kPlaces) {
        const Halls halls;
        Walk walk(halls);
        walk.wish.turn = 60;
        walk.x = 190, walk.y = 60;
        walk.stand(90);
        walk.wish.turn = 0;
        walk.x = place[0], walk.y = place[1];
        walk.step();
        const Place first = walk.eye;
        walk.stand(120);
        check(first.to(walk.eye) < 3, "put back to " + say(place[0]) + ", " + say(place[1]) + " he is seen from the right place at once: " + say(first.to(walk.eye)) + " away from it");
    }
}

void test_cliff() {
    const Field field;
    Walk walk(field);
    walk.wish.down = 7, walk.wish.away = 78;
    walk.x = 128, walk.y = 40;
    walk.stand(60);
    check(std::fabs(walk.follower.eye().down - 7) < 0.5, "in the open it stays low");
    walk.go(128, 140);
    walk.stand(60);
    check(walk.eye.z > Field::kHigh || walk.eye.y < Field::kCliff || walk.follower.in_wall() > 0.9, "before a cliff it goes over that, stays before it, or opens it");
    check(walk.nearest > 60, "and is never too near: " + say(walk.nearest));
    check(walk.longest_jump < 9, "nor does it jump: " + say(walk.longest_jump));
}

// What is upright and reaches below its foot is where it was in the picture, and there as far away as the floor in the same row.
void test_on_floor(const TiltedCamera& camera, double height) {
    const Spot spot{140, height, 140, 140};
    const Matrix view = camera.standing(spot, 128);
    const auto seen = [&](const Matrix& projection, float x, float y, double (&at)[3]) {
        const Matrix all = view * projection;
        float to[4];
        for (size_t row = 0; row < 4; row++) to[row] = all.at[row] * x + all.at[4 + row] * y + all.at[12 + row];
        for (size_t row = 0; row < 3; row++) at[row] = static_cast<double>(to[row]) / static_cast<double>(to[3]);
    };
    const TiltedCamera::FloorDepths depths = camera.depths_of_floor(height);
    double aside = 0, apart = 0;
    for (float x = 100; x <= 160; x += 20) {
        for (float y = 140; y <= 200; y += 10) {
            double upright[3], lies[3];
            seen(camera.projection(), x, y, upright);
            seen(camera.on_floor(height), x, y, lies);
            aside = std::max({aside, std::fabs(upright[0] - lies[0]), std::fabs(upright[1] - lies[1])});
            apart = std::max(apart, std::fabs((lies[2] + 1) / 2 - depths.at[0] - depths.at[1] * camera.height() / 2 * (1 + lies[1])));
        }
    }
    check(aside == 0 && apart < 1e-5, "what reaches below its foot is as far away as the floor there: " + say(apart * 1e6) + " millionths");
    const float wide = static_cast<float>(camera.width()), high = static_cast<float>(camera.height());
    Matrix flat = projection_matrix(wide, high, false);
    camera.put_on_floor(flat, height);
    const Matrix all = view_matrix(0, 0, wide, high) * flat;
    apart = 0;
    for (float row = 0; row <= high; row += high / 8) {
        apart = std::max(apart, std::fabs((static_cast<double>(all.at[6] * row + all.at[14]) + 1) / 2 - depths.at[0] - depths.at[1] * static_cast<double>(row)));
    }
    check(apart < 1e-5, "so is what is drawn flat over the picture, like the light of a bomb: " + say(apart * 1e6) + " millionths");
}

// One plane says for each row of the picture how far away the floor is there, and what lies on it is drawn with that (afloat.h).
void test_floor_depths() {
    constexpr double kFloor = -22, kBefore = 12;
    for (const double down : {7.0, 25.0, 56.0}) {
        for (const double turn : {0.0, 70.0, 215.0}) {
            TiltedCamera::Follow follow;
            follow.x = 128, follow.y = 112, follow.down = down, follow.turn = turn;
            TiltedCamera camera;
            camera.take(follow);
            test_on_floor(camera, kFloor);
            const TiltedCamera::FloorDepths depths = camera.depths_of_floor(kFloor);
            double worst = 0;
            int places = 0;
            for (double x = -200; x < 460; x += 30) {
                for (double y = -200; y < 460; y += 30) {
                    if (camera.far_of(x, y, kFloor) < kBefore) continue;
                    places++;
                    worst = std::max(worst, std::fabs(camera.depth_of(x, y, kFloor) - depths.at[0] - depths.at[1] * camera.project(x, y, kFloor).y));
                }
            }
            check(places > 50 && worst < 1e-7, "looking " + say(down) + " down and " + say(turn) + " around, the floor's depth goes evenly from row to row: " + say(worst * 1e6) + " millionths beside it");
        }
    }
}

// A flame on a wall turns to the eye, and comes just as far before that wall as one side of it would be in there.
void test_on_wall() {
    constexpr double kHalf = 8, kOut = 4;
    TiltedCamera camera;
    check(camera.clear_of_wall(kHalf, kOut, 0, 1) == 0, "from above it stays where it is");
    for (const double turn : {0.0, 25.0, -45.0, 60.0}) {
        TiltedCamera::Follow follow;
        follow.x = 128, follow.y = 112, follow.down = 7, follow.turn = turn;
        camera.take(follow);
        const double before = camera.clear_of_wall(kHalf, kOut, 0, 1), aside = std::fabs(std::sin(turn * 3.14159265358979 / 180)), straight = std::cos(turn * 3.14159265358979 / 180);
        check(kOut + before * straight - kHalf * aside > -1e-6 && before < kHalf, "a flame is not in the wall behind it at " + say(turn) + ": " + say(before));
        check(turn != 0 || before == 0, "and right before the eye it needs nothing of that");
    }
}

// Turning horizontally near walls, in a corner or in a narrow passage avoids repeated pitch/zoom pumping and bounce-back during reversal,
// while intentional vertical tilt and open-room views respond normally.
void test_steady_near_walls() {
    const Halls halls;
    const Passage passage;
    struct Spot {
        const char* name;
        const EyeRooms& rooms;
        double x, y, from, to, max_down, max_rev_drop;
    };
    const Spot spots[] = {
        {"near wall", halls, 58, 158, -65, 65, 42.0, 1.5},
        {"corner", halls, 744, 144, 140, 260, 42.0, 1.5},
        {"passage", passage, 72, 140, -65, 65, 42.0, 1.0},
    };
    for (const Spot& spot : spots) {
        Walk walk(spot.rooms);
        walk.x = spot.x, walk.y = spot.y;
        walk.wish.down = 12, walk.wish.away = 88;
        walk.wish.turn = spot.from;
        walk.stand(90);
        double high_down = -1e9, low_rev = 1e9, high_rev = -1e9;
        int hidden = 0;
        const int here = spot.rooms.room_at(walk.x, walk.y);
        const auto sweep = [&](double start, double end, bool track_rev) {
            const int steps = static_cast<int>(std::fabs(end - start));
            for (int i = 0; i <= steps; i++) {
                walk.wish.turn = start + (end - start) * i / std::max(steps, 1);
                walk.step();
                const TiltedCamera::Follow& eye = walk.follower.eye();
                high_down = std::max(high_down, eye.down);
                if (track_rev) low_rev = std::min(low_rev, eye.down), high_rev = std::max(high_rev, eye.down);
                if (walk.is_hidden(here, 0)) hidden++;
            }
        };
        sweep(spot.from, spot.to, false);
        const double at_turn = walk.follower.eye().down;
        sweep(spot.to, spot.from, true);  // slow reversal at the wall must not bounce back down
        const std::string name = std::string(spot.name);
        check(high_down < spot.max_down, name + ": horizontal turning keeps pitch bounded (" + say(high_down) + ")");
        check(at_turn - low_rev < spot.max_rev_drop && high_rev - low_rev < spot.max_rev_drop, name + ": slow reversal does not bounce pitch back (" + say(low_rev) + " to " + say(high_rev) + ")");
        check(hidden == 0, name + ": Link stays visible down to his feet (" + std::to_string(hidden) + " hidden)");
        check(walk.longest_jump < 16, name + ": no jump during turn or reversal (" + say(walk.longest_jump) + ")");
    }
    // Intentional vertical camera input is respected near a wall, and open rooms keep the low default pose.
    Walk steep(halls);
    steep.x = 58, steep.y = 158;
    steep.wish.down = 45, steep.wish.away = 88;
    steep.stand(60);
    check(steep.follower.eye().down > 43, "intentional steep pitch near a wall is respected: " + say(steep.follower.eye().down));
    Walk open(halls);
    open.x = 128, open.y = 84;
    open.wish.down = 12, open.wish.away = 88;
    open.stand(60);
    check(open.follower.eye().down < 13 && open.follower.eye().away > 85, "open room keeps low default pose: down=" + say(open.follower.eye().down) + " away=" + say(open.follower.eye().away));
}

// Running toward a looked-at wall, parallel to a side wall, reversing near a wall, entering/leaving corners, and running+panning into a tight corner
// never glide up walls in front or beside Link, hold steady height without quick bounce-back, and avoid deep wall folds or window-seam intrusion.
void test_steady_while_running() {
    const Halls halls;
    // 1. Running perpendicular toward the looked-at north wall (open behind) does not climb or fold walls.
    {
        Walk walk(halls);
        walk.x = 128, walk.y = 94, walk.wish.turn = 0;
        walk.stand(90);
        double max_down = 0, max_lean = 0;
        for (int i = 0; i < 30; i++) {
            walk.y = std::max(walk.y - kPace, 46.0);
            walk.step();
            max_down = std::max(max_down, walk.follower.eye().down);
            max_lean = std::max(max_lean, walk.follower.leaning().most());
        }
        check(max_down < 13.0, "running toward a looked-at wall does not lift the camera: " + say(max_down));
        check(max_lean < 0.01, "and leaves walls upright: " + say(max_lean * 100));
    }
    // 2. Running parallel and reversing near a side wall (open behind) keeps pitch steady and walls upright.
    {
        Walk walk(halls);
        walk.x = 110, walk.y = 90, walk.wish.turn = 0;
        walk.stand(90);
        double min_down = 1e9, max_down = 0, max_lean = 0;
        const auto run_to = [&](double tx, double ty) {
            while (std::hypot(tx - walk.x, ty - walk.y) > 0.01) {
                const double d = std::hypot(tx - walk.x, ty - walk.y), p = std::min(kPace / d, 1.0);
                walk.x += (tx - walk.x) * p, walk.y += (ty - walk.y) * p;
                walk.step();
                min_down = std::min(min_down, walk.follower.eye().down);
                max_down = std::max(max_down, walk.follower.eye().down);
                max_lean = std::max(max_lean, walk.follower.leaning().most());
            }
        };
        run_to(48, 90);
        run_to(48, 52);
        run_to(110, 74);
        run_to(48, 90);
        run_to(110, 90);
        check(max_down - min_down < 3.5, "running parallel and reversing near a side wall stays steady: " + say(min_down) + " to " + say(max_down));
        check(max_lean < 0.01, "side-wall running keeps walls upright: " + say(max_lean * 100));
    }
    // 3. Backing toward a wall behind the camera climbs smoothly, holds height briefly on reversal, and recovers in open floor.
    {
        Walk walk(halls);
        walk.x = 128, walk.y = 84, walk.wish.turn = 0;
        walk.stand(90);
        walk.go(128, 176);
        const double climbed_down = walk.follower.eye().down;
        walk.go(128, 150);  // brief step forward: should hold steady rather than immediately bouncing down
        const double after_step = walk.follower.eye().down;
        walk.go(128, 60);
        walk.stand(90);
        const double open_down = walk.follower.eye().down;
        check(climbed_down > 28 && climbed_down < 42, "backing into a wall climbs to a moderate steady angle: " + say(climbed_down));
        check(climbed_down - after_step < 2.0, "brief pull-away holds height without quick bounce-back: " + say(climbed_down) + " to " + say(after_step));
        check(open_down < 14.0, "walking into open room recovers cleanly: " + say(open_down));
        check(walk.longest_hidden == 0 && walk.furthest_out < 1.5, "backing into a wall never hides Link or clips: hid=" + std::to_string(walk.longest_hidden));
    }
    // 4. Run + pan into a tight corner (alcove corner geometry) avoids deep wall penetration, dual-wall upper folds, and hidden feet.
    {
        class Alcove : public EyeRooms {
        public:
            int room_at(double, double) const override { return 1; }
            bool is_closed(int) const override { return true; }
            double foot_of(int) const override { return 0; }
            bool is_free(int, double x, double y) const override {
                if (x < 40 || x >= 216 || y < 40 || y >= 216) return false;
                if (x < 88 && y < 160) return false;
                if (x >= 160 && y >= 168) return false;
                return true;
            }
            double top_at(double, double) const override { return 0; }
            double floor_at(double, double) const override { return 0; }
            const std::vector<Door>& doors() const override { return none_; }
            Edges edges() const override { return {0, 0, 256, 256}; }
            std::vector<Door> none_;
        } alcove;
        Walk walk(alcove);
        walk.x = 124, walk.y = 196, walk.wish.turn = 180;
        walk.stand(60);
        struct Waypoint { double x, y, turn; };
        const Waypoint path[] = {{124,196,180},{109,196,175.6},{95,198,165.5},{81,202,154.9},{69,210,144.2},{58,214,133.5},{49,214,122.8},{48,214,126.5},{54,208,136.7},{65,199,147.3}};
        double max_penetration = 0, mid_above = 0;
        int dual_fold = 0, hidden = 0;
        for (size_t k = 0; k + 1 < std::size(path); k++) {
            for (int s = 0; s < 10; s++) {
                const double t = (s + 1) / 10.0;
                walk.x = path[k].x + (path[k + 1].x - path[k].x) * t;
                walk.y = path[k].y + (path[k + 1].y - path[k].y) * t;
                walk.wish.turn = path[k].turn + (path[k + 1].turn - path[k].turn) * t;
                walk.step();
                const Leaning& l = walk.follower.leaning();
                max_penetration = std::max(max_penetration, l.beyond(walk.eye.x, walk.eye.y));
                int folded = 0;
                for (int side = 0; side < Leaning::kSides; side++) folded += l.above[side] > 0.35;
                if (folded >= 2) dual_fold++;
                if (k == 3 && s == 9) mid_above = l.most_above();  // f300 approach point
                if (walk.is_hidden(1, 0)) hidden++;
            }
        }
        check(mid_above < 0.25, "corner approach keeps upper walls un-folded: " + say(mid_above * 100));
        check(dual_fold == 0, "run+pan into a corner never folds two upper walls at once: " + std::to_string(dual_fold));
        check(max_penetration < 33.0, "eye stays shallow behind corner walls (no window-seam gap): " + say(max_penetration));
        check(walk.longest_hidden == 0 && hidden <= 4 && walk.furthest_out < 1.5, "run+pan into a corner keeps Link clear of walls: body=" + std::to_string(walk.longest_hidden) + " feet=" + std::to_string(hidden));
    }
}

// Moving from a low near-wall pose into a wide Z-locked boss fight / overview (35..52 deg, 126..166 px) while continuously turning under lock
// never stalls behind back_hold_: both the hero near the room corner and a high locked boss head stay inside the frame.
void test_boss_lock_overview_framing() {
    class BossRoom : public EyeRooms {
    public:
        int room_at(double, double) const override { return 1; }
        bool is_closed(int) const override { return true; }
        double foot_of(int) const override { return 0; }
        bool is_free(int, double x, double y) const override { return x >= 40 && x < 216 && y >= 40 && y < 216; }
        double top_at(double, double) const override { return 0; }
        double floor_at(double, double) const override { return 0; }
        const std::vector<Door>& doors() const override { return none_; }
        Edges edges() const override { return {0, 0, 256, 256}; }
        std::vector<Door> none_;
    } boss;
    const auto hero_up = [](const TiltedCamera::Follow& eye, double x, double y) {
        const double s = std::sin(eye.turn * kDegree), c = std::cos(eye.turn * kDegree);
        const double lo = std::sin(eye.down * kDegree), lv = std::cos(eye.down * kDegree), hf = std::tan(eye.view / 2 * kDegree);
        const double e = x - eye.x, so = y - eye.y, al = e * s - so * c, far = al * lv + eye.z * lo + eye.away;
        return (al * lo - eye.z * lv) / (far * hf);
    };
    const auto head_up = [](const TiltedCamera::Follow& eye, double x, double y, double holds, double z) {
        const double s = std::sin(eye.turn * kDegree), c = std::cos(eye.turn * kDegree);
        const double lo = std::sin(eye.down * kDegree), lv = std::cos(eye.down * kDegree), hf = std::tan(eye.view / 2 * kDegree);
        const Place from = place_of(eye);
        const double ex = (x + s * holds) - from.x, ey = (y - c * holds) - from.y, ez = z - from.z;
        const double al = ex * s - ey * c, depth = al * lv - ez * lo;
        return (al * lo + ez * lv) / std::max(depth * hf, 1.0);
    };
    // 1. Corner overview under continuous Z-lock (combined1walk/shot_930 regression)
    {
        Walk walk(boss);
        walk.x = 128, walk.y = 200, walk.wish.down = 12, walk.wish.away = 88, walk.wish.turn = 0;
        walk.stand(60);
        double lowest_hero = 1.0, highest_head = -1.0;
        for (int step = 0; step < 260; step++) {
            const double tx = 200, ty = 204, dx = tx - walk.x, dy = ty - walk.y, d = std::hypot(dx, dy);
            if (d > 0.1) walk.x += dx / d * std::min(kPace, d), walk.y += dy / d * std::min(kPace, d);
            walk.wish.turn = std::fmod(330.0 + 25.0 * std::sin(step * 0.05) + 360.0, 360.0);
            const double radius = std::hypot(walk.x - 128.0, walk.y - 128.0);
            const double across = std::clamp((radius - 32.0) / 55.0, 0.0, 1.0);
            walk.wish.down += (35.0 + 17.0 * across - walk.wish.down) * 0.08;
            walk.wish.away += (126.0 + 40.0 * across - walk.wish.away) * 0.08;
            walk.wish.holds = 75.0 + 55.0 * across;
            walk.step();
            if (step < 50) continue;
            lowest_hero = std::min(lowest_hero, hero_up(walk.follower.eye(), walk.x, walk.y));
            highest_head = std::max(highest_head, head_up(walk.follower.eye(), walk.x, walk.y, walk.wish.holds, 44.0));
        }
        check(walk.follower.eye().away > 155.0, "overview under continuous Z-lock reaches full wide distance: " + say(walk.follower.eye().away));
        check(lowest_hero > -0.88, "hero stays inside the bottom of the frame in corner overview: " + say(lowest_hero * 100));
        check(highest_head < 0.85, "high locked boss head stays inside the top of the frame in corner overview: " + say(highest_head * 100));
    }
    // 2. Mid-arena 36 deg / 128 px boss lock after wall compression while turning continuously (combined3walk/shot_660 regression)
    {
        Walk walk(boss);
        walk.x = 128, walk.y = 196, walk.wish.down = 12, walk.wish.away = 88, walk.wish.turn = 0;
        walk.stand(60);
        double lowest_hero = 1.0, highest_head = -1.0;
        for (int step = 0; step < 180; step++) {
            const double tx = 128, ty = 128, dx = tx - walk.x, dy = ty - walk.y, d = std::hypot(dx, dy);
            if (d > 0.1) walk.x += dx / d * std::min(kPace, d), walk.y += dy / d * std::min(kPace, d);
            walk.wish.turn = std::fmod(285.0 + step * 0.4 + 360.0, 360.0);
            walk.wish.down += (36.0 - walk.wish.down) * 0.08;
            walk.wish.away += (128.0 - walk.wish.away) * 0.08;
            walk.wish.holds = step % 50 < 10 ? 0.0 : 56.0;  // includes brief dive with holds=0
            walk.step();
            if (step < 60) continue;
            lowest_hero = std::min(lowest_hero, hero_up(walk.follower.eye(), walk.x, walk.y));
            if (walk.wish.holds > 0) highest_head = std::max(highest_head, head_up(walk.follower.eye(), walk.x, walk.y, walk.wish.holds, 48.0));
        }
        check(walk.follower.eye().away > 100.0, "mid-arena boss lock recovers wide distance under continuous turn: " + say(walk.follower.eye().away));
        check(lowest_hero > -0.88, "hero stays framed during mid-arena boss lock: " + say(lowest_hero * 100));
        check(highest_head < 0.85, "marked boss head stays below top edge during mid-arena lock: " + say(highest_head * 100));
    }
}

}  // namespace

int main() {
    test_leaning();
    test_upright_walls();
    test_steady_near_walls();
    test_steady_while_running();
    test_boss_lock_overview_framing();
    test_room();
    test_corner();
    test_beside();
    test_door();
    test_vault();
    test_overview();
    test_talk();
    test_ledge();
    test_put_back();
    test_cliff();
    test_floor_depths();
    test_on_wall();
    return result();
}
