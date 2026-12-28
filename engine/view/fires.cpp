#include "view/fires.h"

#include <algorithm>
#include <cmath>

#include "draw/tiles.h"
#include "view/cells.h"
#include "view/houses.h"
#include "view/sheet.h"

namespace beyond {

namespace {

using Shape = RoomFire::Shape;
constexpr Shape kShapes[RoomFire::kKinds] = {
    {9.5f, 10.5f, Shape::kInFront}, {5.5f, 3.6f, Shape::kInFront}, {4.5f, 4.5f, Shape::kLevel}, {12.5f, 3.8f, Shape::kLevel}, {4, 5, Shape::kUpright},
    {0, 0, Shape::kLevel}, {0, 0, Shape::kLevel}, {0, 0, Shape::kLevel}, {0, 0, Shape::kLevel}, {0, 0, Shape::kLevel}, {0, 0, Shape::kLevel},
};

// How it lights the room: from so far before it and above it, and how it burns.
struct Shine {
    Colour colour;
    float reach, halo, before, above;
    Burning::Kind burns;
};
constexpr Shine kShines[RoomFire::kKinds] = {
    {{1.80f, 1.10f, 0.50f}, 100, 0.30f, 6, -4, Burning::kHearth},
    {{1.20f, 0.56f, 0.21f}, 58, 0.18f, 9, 0, Burning::kStove},
    {{0.40f, 0.12f, 0.05f}, 34, 0.05f, 0, 9, Burning::kPlate},
    {{1.60f, 0.86f, 0.36f}, 78, 0.22f, 4, 12, Burning::kForge},
    {{1.26f, 0.78f, 0.36f}, 62, 0.28f, 3, 9, Burning::kCandle},
    {{0.96f, 0.44f, 0.15f}, 62, 0.16f, 0, 6, Burning::kKinds},
    {{2.10f, 1.05f, 0.40f}, 96, 0.30f, 0, 0, Burning::kLava},
    {{0.90f, 0.48f, 0.15f}, 54, 0.14f, 14, 0, Burning::kBehindGlass},
    {{0.60f, 0.54f, 0.43f}, 110, 0, 0, 60, Burning::kKinds},
    {{1.20f, 0.62f, 0.20f}, 62, 0.16f, 14, 0, Burning::kBehindGlass},
    {{0.84f, 0.54f, 0.09f}, 72, 0.10f, 0, -8, Burning::kBehindGlass},
};

constexpr float kHalfHearth = 19;  // half as wide as the hearths and stoves are, and a little more

}  // namespace

const RoomFire::Shape& RoomFire::shape() const { return kShapes[kind]; }

Burning::Kind RoomFire::burns() const { return kShines[kind].burns; }

Lamp RoomFire::lamp(const Burning::Moment& now) const {
    const Shine& shine = kShines[kind];
    Lamp lamp;
    lamp.x = static_cast<float>(x);
    lamp.y = static_cast<float>(y) + shine.before;
    lamp.before = shine.before;
    lamp.z = static_cast<float>(z) + shine.above;
    lamp.reach = shine.reach;
    lamp.colour = shine.colour;
    lamp.halo = shine.halo;
    lamp.flame = kind == kHearth || kind == kForge || kind == kLava;
    lamp.smokes = kind == kHearth || kind == kStove || kind == kCandle;
    lamp.on_scenery = true;
    lamp.fixed = true;
    lamp.own = own();
    lamp.burns = now.light;
    lamp.wander(now.across, now.down, now.up);
    lamp.around = kind == kHearth || kind == kStove ? kHalfHearth : 0;
    lamp.unseen = kind == kStall;
    return lamp;
}

std::vector<RoomFire> find_fires(const Props& props) {
    std::vector<RoomFire> fires;
    for (const Props::Fire& fire : props.fires) fires.push_back({static_cast<RoomFire::Kind>(fire.kind), fire.lower, fire.x, fire.y, fire.z, fire.order, fire.sleeps});
    return fires;
}

void light_by_lava(const Rectangle& lava, std::vector<RoomFire>& fires) {
    constexpr double kApart = 88, kOver = 16;
    const double wide = lava.right - lava.left, deep = lava.bottom - lava.top;
    if (wide <= 0) return;
    const int columns = static_cast<int>(std::ceil(wide / kApart)), rows = static_cast<int>(std::ceil(deep / kApart));
    for (int at = 0; at < columns * rows; at++) {
        fires.push_back({RoomFire::kLava, true, lava.left + (at % columns + 0.5) * wide / columns, lava.top + (at / columns + 0.5) * deep / rows, kLowerFloor + kOver, 0});
    }
}

void light_by_windows(const Props& props, std::vector<RoomFire>& fires) {
    constexpr double kMiddle = 13;  // of the pane over the ground
    for (const House& house : find_houses(props)) {
        for (size_t i = 0; i < house.windows.size(); i++) {
            fires.push_back({props.evening ? RoomFire::kLitPane : RoomFire::kPane, house.lower, house.x + house.windows[i], house.y + house.deep(), house.z + kMiddle * House::tall(), 0, house.sleeps(i)});
        }
    }
}

void light_stalls(const std::vector<Rectangle>& rugs, const CellGrid& grid, std::vector<RoomFire>& fires) {
    constexpr double kReaches = 120;  // so wide a rug has enough of one
    for (const Rectangle& rug : rugs) {
        const double wide = rug.right - rug.left, y = (rug.top + rug.bottom) / 2;
        const int many = static_cast<int>(std::ceil(wide / kReaches)), row = static_cast<int>(std::floor((y - grid.y) / kTile));
        for (int i = 0; i < many; i++) {
            const double x = rug.left + (i + 0.5) * wide / many;
            const int column = static_cast<int>(std::floor((x - grid.x) / kTile));
            if (!grid.has(column, row)) continue;
            const bool lower = !(grid.cell(column, row) & kCellCover);
            fires.push_back({RoomFire::kStall, lower, x, y, lower ? kLowerFloor : 0.0, 0});
        }
    }
}

}  // namespace beyond
