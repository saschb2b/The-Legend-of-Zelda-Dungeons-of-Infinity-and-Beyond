#include "view/wall_lights.h"

#include "view/carvings.h"
#include "view/paint_box.h"
#include "view/pilasters.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kWide = 32, kMiddle = 16, kFromMiddle = 4.9;  // of the bowls
constexpr double kPier = 12;                                  // from the middle to that of a pier
constexpr int kSkipped = 8;                                   // rows of the wall over the game's drawing
constexpr double kDim = 0.50;                                 // of the light on its pale stones, as kQuiet in carvings.h. The flames are what shines here

struct Tones {
    Paint light, mid, dark, back, iron, front;  // the last one is that of stones past which the light of the flames only grazes
};
Paint pixel(int along, int row, Matter::Kind matter, double light) { return {static_cast<double>(along), static_cast<double>(kSkipped + row), matter, light}; }

// Pixels that stay the same in all pictures of the drawing: pale stones, the niche between them, and the iron of the bowls. The flames are so near
// that these get less of their light, else they would be as bright.
Tones tones_of(bool lit) {
    const double dim = lit ? 0.38 : kDim;
    const Paint pale = pixel(3, 2, Matter::kStone, dim);
    return {pale, pale, pixel(15, 9, Matter::kStone, dim), pixel(15, 9, Matter::kPlaster, dim), pixel(9, 9, Matter::kIron, lit ? 0.55 : 1), pale};
}
constexpr int kCatacombs = 3, kCaves = 5, kMines = 9, kMoldorm = 10;
// In a dungeon its stones are those of the wall, and behind the flames is a cream plate. In the mines the lightest tone is that of another stone.
Tones tones_of_wall(int kind, bool lit) {
    const double dim = lit ? 0.44 : kDim;
    const int light = kind == kMines ? 3 : 4;
    // On these floors no other light shows them.
    const bool is_dark = kind == kCatacombs || kind == kMines || kind == kMoldorm;
    return {wall_paint(kind, light, dim), wall_paint(kind, light - 1, dim), wall_paint(kind, 1, dim), lit ? pixel(16, 4, Matter::kPlaster, dim) : wall_paint(kind, 2, dim), pixel(12, 11, Matter::kSteel, lit ? 0.7 : 0.9),
            is_dark ? wall_paint(kind, light, 0.8) : wall_paint(kind, light - 1, dim * 1.3)};
}

bool is_aside(const WallFrame& frame) { return frame.side() == WallFrame::kWest || frame.side() == WallFrame::kEast; }

// Where a bowl stands: how far out, and how high its foot is.
struct Stand {
    double out, foot;
};
Stand stand_of(const WallFrame& frame) {
    // On a low wall they stand in the middle of its steps, as in the drawing. On its rim they would burn below the picture where a room is as high as
    // that, and further north before the feet of whoever stands there. More is seen of the wall of a lower floor. Over a door they stand behind its
    // lintel, on the roof of the way out, so that they burn below the arrow on it and not before the steps.
    constexpr double kBehindDoor = 11;
    const double behind = frame.is_standing() ? 14.5 : 12.5, step = Walls::kLowRise * behind / (Walls::kDeep * kTile);
    if (frame.is_over_door()) return {-kBehindDoor, 0};
    if (frame.is_standing()) return {(Walls::kLowRows - 0.5) * kTile - behind, step - Walls::kLowRise};
    if (frame.side() == WallFrame::kSouth) return {-behind, step};
    // At the side they hang further up, where the wall leans back, so that no bowl is over the floor.
    if (is_aside(frame)) return {1.7, 11};
    return {4.8, 4.4};
}
constexpr double kBowlHigh = 5.6;

void add_bowl(Modeller& to, const Tones& tones, double x, const Stand& stand, bool lit) {
    const double y = stand.out, z = stand.foot;
    to.turned(x, y, {{1.9, z}, {1.7, z + 0.7}, {0.9, z + 1.3}, {1, z + 2}, {2.8, z + 3}, {3.9, z + 4.5}, {4.2, z + kBowlHigh}, {3.4, z + kBowlHigh + 0.1}, {3.2, z + kBowlHigh - 0.7}}, tones.iron);
    to.turned(x, y, {{4.3, z + kBowlHigh - 0.9}, {4.5, z + kBowlHigh - 0.3}, {4.3, z + kBowlHigh + 0.2}, {3.5, z + kBowlHigh + 0.2}}, tones.iron);
    Paint inside = lit ? Paint{x, kSkipped + 9.5, Matter::kFire} : tones.dark;
    inside.foot = 1;
    if (!lit) inside.matter = Matter::kEarth;
    to.turned(x, y, {{3.3, z + kBowlHigh - 0.6}, {0.1, z + kBowlHigh - 0.3}}, inside);
}

// Three stones and a wider one below them
void add_pier(Modeller& to, const Tones& tones, double middle) {
    const auto stone = [&](double half, double out, double low, double high, const Paint& paint) { to.block({middle - half, -3, low}, {middle + half, out, high}, 0.9, paint); };
    stone(4.2, 4.4, 0, 3.6, tones.mid);
    stone(3.4, 3.3, 3.4, 9.4, tones.mid);
    stone(3.8, 3.7, 9.2, 15, tones.light);
    stone(3.4, 3.3, 14.8, 20.6, tones.mid);
}

// In a wall that was built there are two stones with pale edges on either side of the plate, which lies deeper below a narrow ledge.
void add_plate(Modeller& flat, Modeller& front, const Tones& tones, double first) {
    const auto beside = [&](double side) {
        const double middle = kMiddle + side * 10.6;
        const auto stone = [&](double half, double out, double low, double high) {
            flat.block({middle - half, -3, low}, {middle + half, out, high}, 0.8, tones.front);
            flat.block({middle - half + 0.3, -3, high - 1.2}, {middle + half - 0.3, out + 0.5, high + 0.1}, 0.5, tones.light);
        };
        stone(3, 2.4, 0, 4.4);
        stone(2.6, 1.8, 4.2, 11.6);
        stone(2.9, 2.2, 11.4, 22.6);
    };
    front.plate(rounded(7.6, -22.4, kWide - 7.6, -2, 0.6), {kMiddle, -12}, -0.6, 0.2, 0.2, tones.dark);
    front.plate(rounded(9.4, -20.2, kWide - 9.4, -7, 0.6), {kMiddle, -14}, 0, 0.6, 0.3, tones.back);
    beside(first);
    flat.block({7.4, -3, 21.8}, {kWide - 7.4, 2.6, 23.4}, 0.6, tones.mid);
    beside(-first);
}
// It holds both bowls.
void add_bent_bar(Modeller& to, const Tones& tones, const Stand& stand) {
    const double y = stand.out + 0.6, z = stand.foot;
    to.rod({{{kMiddle - kFromMiddle, y, z + 0.2}, 0.7}, {{kMiddle - 2.4, y - 2.2, z - 2}, 0.8}, {{kMiddle, y - 3, z - 0.2}, 0.9}, {{kMiddle + 2.4, y - 2.2, z - 2}, 0.8}, {{kMiddle + kFromMiddle, y, z + 0.2}, 0.7}}, tones.iron);
}

// Two long stones, and the one that holds them between
void add_lintel(Modeller& to, const Tones& tones) {
    to.block({-0.2, -3, 20.4}, {kWide + 0.2, 4.2, 22.4}, 0.6, tones.mid);
    to.block({-1, -3, 22}, {kMiddle - 3.2, 4.8, 24.6}, 0.9, tones.mid);
    to.block({kMiddle + 3.2, -3, 22}, {kWide + 1, 4.8, 24.6}, 0.9, tones.mid);
    to.block({kMiddle - 3.4, -3, 21.2}, {kMiddle + 3.4, 5.8, 25.4}, 1, tones.light);
}

}  // namespace

ModelSpace light_space(const WallFrame& frame) {
    if (!frame.is_standing()) return space_before_wall(frame);
    // Without a wall behind them they stand upright.
    constexpr double kFoot = 23.6;  // the row of the drawing with their foot
    const auto vector = [](const WallFrame::Place& place) { return Vector{place.x, place.y, place.z}; };
    ModelSpace space;
    space.corner = vector(frame.at(0, kFoot, 0));
    space.right = vector(frame.at(1, kFoot, 0)) - space.corner;
    space.out = {0, 0, 1};
    space.down = cross(space.out, space.right);
    const WallFrame::Shown corner = frame.shown(0, 0), right = frame.shown(1, 0), down = frame.shown(0, 1);
    space.u = corner.u;
    space.v = corner.v;
    space.right_u = right.u - corner.u;
    space.right_v = right.v - corner.v;
    space.down_u = down.u - corner.u;
    space.down_v = down.v - corner.v;
    return space;
}

void build_wall_light(Modeller& to, const WallFrame& frame, bool lit, int kind) {
    const bool built = kind >= 0 && kind != kCaves;
    const Tones tones = built ? tones_of_wall(kind, lit) : tones_of(lit);
    const Stand stand = stand_of(frame);
    // From the north to the south
    const double first = frame.side() == WallFrame::kWest ? 1 : -1;
    if (frame.is_standing()) {
        for (const double side : {first, -first}) add_bowl(to, tones, kMiddle + side * kFromMiddle, stand, lit);
        return;
    }
    if (frame.side() == WallFrame::kSouth) {
        Modeller lying = laid_on_steps(to, 1, 1);
        Modeller front = lying.laid({0, 0.7, 0}, {0, 0, -1}, {0, 1, 0});
        add_plate(lying, front, tones, first);
        for (const double side : {first, -first}) add_bowl(to, tones, kMiddle + side * kFromMiddle, stand, lit);
        return;
    }
    // One looks along a wall at a side. What stands out far there would hide the niche.
    Modeller flat = to.laid({0, 0, 0}, {0, is_aside(frame) ? 0.6 : 1, 0}, {0, 0, 1});
    Modeller front = flat.laid({0, 0.7, 0}, {0, 0, -1}, {0, 1, 0});
    if (built) {
        add_plate(flat, front, tones, first);
        add_bent_bar(to, tones, stand);
        for (const double side : {first, -first}) add_bowl(to, tones, kMiddle + side * kFromMiddle, stand, lit);
        return;
    }
    flat.block({7.6, -1, 0}, {kWide - 7.6, 0.6, 21}, 0.3, tones.dark);
    front.plate(rounded(8.4, -20.4, kWide - 8.4, -5, 2.4), {kMiddle, -12}, 0, 0.5, 0.3, tones.back);
    add_pier(flat, tones, kMiddle + first * kPier);
    constexpr double kShelf = 3;  // so thick is the stone below the bowls
    flat.block({7.8, -1, stand.foot - kShelf}, {kWide - 7.8, is_aside(frame) ? 6.4 : 7, stand.foot}, 0.8, tones.mid);
    for (const double side : {first, -first}) add_bowl(to, tones, kMiddle + side * kFromMiddle, stand, lit);
    add_pier(flat, tones, kMiddle - first * kPier);
    add_lintel(flat, tones);
}

// Those in the south are nearer to the eye, and as large as the others in the picture.
double height_of_flame(const WallFrame& frame) { return frame.is_near() ? 12 : 14; }

Vector place_of_flame(const WallFrame& frame, int number) {
    const Stand stand = stand_of(frame);
    return light_space(frame).place({kMiddle + (number ? kFromMiddle : -kFromMiddle), stand.out, stand.foot + kBowlHigh - 0.4});
}

}  // namespace beyond
