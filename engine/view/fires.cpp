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
    {9.5f, 10.5f, Shape::kInFront}, {5.5f, 3.6f, Shape::kInFront}, {4.5f, 4.5f, Shape::kLevel}, {12.5f, 3.8f, Shape::kLevel}, {4, 5, Shape::kUpright}, {5.5f, 8.5f, Shape::kUpright},
    {0, 0, Shape::kLevel}, {0, 0, Shape::kLevel}, {0, 0, Shape::kLevel},
};

// How it lights the room: from so far before it and above it, and how much it moves.
struct Shine {
    Colour colour;
    float reach, halo, before, above, restless;
};
constexpr Shine kShines[RoomFire::kKinds] = {
    {{1.80f, 1.10f, 0.50f}, 100, 0.30f, 12, -4, 1.0f},
    {{1.20f, 0.56f, 0.21f}, 58, 0.18f, 9, 0, 0.5f},
    {{0.40f, 0.12f, 0.05f}, 34, 0.05f, 0, 9, 0.2f},
    {{1.60f, 0.86f, 0.36f}, 78, 0.22f, 4, 12, 0.3f},
    {{1.26f, 0.78f, 0.36f}, 62, 0.28f, 3, 9, 0.6f},
    {{1.50f, 0.96f, 0.46f}, 76, 0.30f, 3, 13, 0.3f},
    {{0.96f, 0.44f, 0.15f}, 62, 0.16f, 0, 6, 0},
    {{2.10f, 1.05f, 0.40f}, 96, 0.30f, 0, 0, 0.6f},
    {{0.90f, 0.48f, 0.15f}, 54, 0.14f, 14, 0, 0},
};

// The counter of a shop goes around a corner. There is room for a lamp, two tiles wide and deep, or if something else stands there, at the end of
// its level part.
void find_on_counters(const RoomTiles& tiles, const Props& props, std::vector<RoomFire>& fires) {
    constexpr int kLeft = 80, kTop = 80, kColumns = 6, kRows = 3;  // the tiles of all counters
    constexpr int kAcross = 1, kDown = 2;                          // the four at the inner side of that corner: left and right, above and below
    const auto is_counter = [&](int column, int row) {
        const int number = static_cast<int>(tiles.at(RoomTiles::kWalls, column, row) & kTileNumber);
        const int right = number % Sheet::kColumns - kLeft, below = number / Sheet::kColumns - kTop;
        return right >= 0 && right < kColumns && below >= 0 && below < kRows;
    };
    const auto is_free = [&](int column, int row) {
        for (int down = -1; down <= 1; down++) {
            for (int across = -2; across <= 1; across++) {
                if (props.cell(Props::kUpper, column + across, row + down).upon) return false;
            }
        }
        return true;
    };
    for (int row = 1; row < tiles.rows - 1; row++) {
        for (int column = 1; column < tiles.columns - 1; column++) {
            const int number = static_cast<int>(tiles.at(RoomTiles::kWalls, column, row) & kTileNumber);
            const int right = number % Sheet::kColumns - kLeft, below = number / Sheet::kColumns - kTop;
            if ((right != 0 && right != kAcross) || (below != 0 && below != kDown)) continue;
            int first = column + (right ? 0 : -1);
            const int upper = row + (below ? 0 : -1);
            if (!is_free(first, upper)) {
                const int way = right ? -1 : 1, next = right ? -1 : 2;
                while (is_counter(first + next, upper)) first += way;
            }
            const double x = props.x + (first + 1) * kTile, y = props.y + (upper + 1) * kTile;
            Spot spot;
            if (!is_free(first, upper) || !props.find_spot(x, y, false, spot)) continue;
            RoomFire lamp;
            lamp.kind = RoomFire::kLamp;
            lamp.x = x;
            lamp.y = spot.y + 1;
            lamp.z = spot.z;
            lamp.order = spot.order;
            fires.push_back(lamp);
        }
    }
}

}  // namespace

const RoomFire::Shape& RoomFire::shape() const { return kShapes[kind]; }

Lamp RoomFire::lamp(float time) const {
    const Shine& shine = kShines[kind];
    const float own = static_cast<float>(std::fmod(x * 0.37 + y * 0.11, 40));
    const float flicker = 1 + shine.restless * (0.05f * std::sin(time * 0.17f + own) + 0.03f * std::sin(time * 0.43f + own * 1.7f));
    Lamp lamp;
    lamp.x = static_cast<float>(x);
    lamp.y = static_cast<float>(y) + shine.before;
    lamp.z = static_cast<float>(z) + shine.above;
    lamp.reach = shine.reach;
    lamp.colour = shine.colour * flicker;
    lamp.halo = shine.halo;
    lamp.flame = kind == kHearth || kind == kForge || kind == kLava;
    lamp.on_scenery = true;
    lamp.fixed = true;
    return lamp;
}

std::vector<RoomFire> find_fires(const RoomTiles& tiles, const Props& props) {
    std::vector<RoomFire> fires;
    for (const Props::Fire& fire : props.fires) fires.push_back({static_cast<RoomFire::Kind>(fire.kind), fire.lower, fire.x, fire.y, fire.z, fire.order});
    find_on_counters(tiles, props, fires);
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
        for (const int across : house.windows) fires.push_back({RoomFire::kPane, house.lower, house.x + across, house.y + house.deep(), house.z + kMiddle, 0});
    }
}

}  // namespace beyond
