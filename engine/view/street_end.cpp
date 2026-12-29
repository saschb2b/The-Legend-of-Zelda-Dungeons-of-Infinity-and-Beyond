// Where a street runs out into the open, feet carry the last stones into the earth and wear a way between them.
#include "view/ground_reader.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/chance.h"
#include "view/growth.h"

namespace beyond {

namespace {

using Style = GroundStyle;
using End = GroundPlan::End;
using Stone = GroundPlan::Stone;
constexpr int kKerb = 80 * Sheet::kColumns + 32;  // the small stones laid around a street
constexpr int kReach = 4;                         // tiles of open ground beyond its last row
constexpr int kWorn = 104;                        // pixels back into the street

// A row across the end has pavement behind it, between two kerbs, and open earth before it. A bridge, a doorstep or
// a stand of trees closes the way. Read a few tiles beyond the room too, for one street can end on both sides of a border.
void find_ends(const RoomTiles& tiles, GroundPlan& ground) {
    const auto floor = ground.lower ? RoomTiles::kFloorLower : RoomTiles::kFloor, water = ground.lower ? RoomTiles::kWaterLower : RoomTiles::kWater;
    const auto walls = ground.lower ? RoomTiles::kWallsLower : RoomTiles::kWalls, decor = ground.lower ? RoomTiles::kDecorLower : RoomTiles::kDecor;
    const auto kerb = [&](int x, int y) { return tiles.at(water, x, y) == kKerb; };
    const auto paved = [&](int x, int y) { return ground_tile(tiles.at(floor, x, y)).ground == Style::kPavement; };
    const auto open = [&](int x, int y) {
        const uint32_t over = ground_below(tiles.at(water, x, y));
        return ground_tile(tiles.at(floor, x, y)).ground == Style::kClay && (!over || ground_tile(over).ground == Style::kTrodden) &&
               !tiles.at(walls, x, y) && !tiles.at(decor, x, y) && !tiles.at(RoomTiles::kStairs, x, y);
    };
    constexpr std::pair<int, int> kWays[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int y = -kReach; y < tiles.rows + kReach; y++) {
        for (int x = -kReach; x < tiles.columns + kReach; x++) {
            if (!kerb(x, y)) continue;
            for (const auto& [dx, dy] : kWays) {
                if (!paved(x - dx, y - dy) || paved(x - dx + dy, y - dy - dx)) continue;
                int width = 0;
                for (int u = x, v = y; kerb(u, v) && paved(u - dx, v - dy); u -= dy, v += dx) width++;
                if (width < 4) continue;
                const int mid_x = x - dy * (width / 2), mid_y = y + dx * (width / 2);
                // Across the street behind this row, a kerb to either hand.
                if (!kerb(x - 3 * dx + dy, y - 3 * dy - dx) || !kerb(x - 3 * dx - width * dy, y - 3 * dy + width * dx)) continue;
                bool clear = true;
                for (int i = 1; i <= kReach; i++) {
                    if (!open(mid_x + i * dx, mid_y + i * dy) || !open(mid_x + i * dx + dy, mid_y + i * dy - dx)) clear = false;
                }
                if (!clear) continue;
                ground.ends.push_back({static_cast<float>((2 * x + 1 - (width - 1) * dy) * kTile / 2), static_cast<float>((2 * y + 1 + (width - 1) * dx) * kTile / 2),
                                       static_cast<float>(dx), static_cast<float>(dy), static_cast<float>(width * kTile / 2)});
            }
        }
    }
}

// Where the soil comes furthest in among them. On the trodden strip more of them have gone.
float edge(float side) { return -7 - 10 * soft_step(15, 2, std::fabs(side)) + 4 * std::sin(side * 0.28f) - 3 * std::cos(side * 0.52f); }

// Where feet have brought sand back into the joints. At its widest, half the street. The two sides wear at different rates.
float in_way(const End& end, float along, float side) {
    const float worn = unit(1 + along / kWorn);
    const float middle = 1.6f * std::sin(0.083f * along) - 0.9f * std::cos(0.15f * along);
    const float half = std::min(end.half / 2, 0.5f + 11.5f * worn + 1.3f * std::sin(0.18f * along));
    return half - std::fabs(side - middle);
}

// Keep the centres on the whole map even for a stone seen across the border, where its local coordinate can be negative.
bool lost(Stone& stone, const End& end, const GroundPlan& ground, const RoomTiles& tiles) {
    const float along = end.along(stone.x, stone.y), side = end.across(stone.x, stone.y);
    if (along < -kWorn || along > 4 || std::fabs(side) > end.half + kTile) return false;
    const int column = static_cast<int>(std::floor(stone.x)), row = static_cast<int>(std::floor(stone.y));
    const auto roll = [&](int which) { return static_cast<float>(chance(ground.left + column, ground.top + row, which)); };
    if (stone.ground == Style::kSteps) {
        const int u = static_cast<int>(std::floor(stone.x / kTile)), v = static_cast<int>(std::floor(stone.y / kTile));
        if (tiles.at(ground.lower ? RoomTiles::kWaterLower : RoomTiles::kWater, u, v) != kKerb) return false;
        if (along < -4) {
            if (along < -100) return false;
            if (roll(71) < (along > -22 ? 0.42f : 0.14f)) return true;
            if (roll(73) > 0.60f) stone.buried = 0.28f + 0.40f * roll(72);
            return false;
        }
        if (roll(71) < 0.32f) return true;
        // The middle ones have been kicked furthest, to either side of the way.
        const bool middle = std::fabs(side) < 8;
        const float far = middle ? 30 + 20 * roll(78) : -1 + 24 * roll(78);
        const float aside = middle ? std::copysign(12 + 5 * roll(73), side) : 7 * roll(73) - 3.5f, size = 0.66f + 0.32f * roll(74);
        const float x = stone.x + far * end.right - aside * end.down, y = stone.y + far * end.down + aside * end.right;
        for (int i = 0; i < stone.corners; i++) {
            stone.corner_x[i] = x + (stone.corner_x[i] - stone.x) * size;
            stone.corner_y[i] = y + (stone.corner_y[i] - stone.y) * size;
        }
        stone.x = x, stone.y = y;
        stone.buried = 0.36f + 0.50f * roll(75);
    } else if (stone.ground == Style::kPavement || stone.ground == Style::kCobbled) {
        const float in = in_way(end, along, side), worn = unit(1 + along / kWorn);
        const float wear = soft_step(-14, 8, along - edge(side));
        if (roll(76) < std::max(wear * 0.66f, soft_step(-75, -10, along) * soft_step(-2, 6, in) * 0.84f)) return true;
        const float washed = worn * (0.37f + 0.68f * soft_step(-9, 3, in));
        stone.buried = (0.65f + 0.35f * roll(77)) * std::max({wear, soft_step(-32, -4, along), washed});
    }
    return false;
}

// Change the two outlines that GroundFields softens, in the drawing alone. The narrow worn strip flares out into the old path.
// Through the room border it runs straight for a few pixels, so both sides see the same width.
void wear_away(GroundPlan& ground, const End& end) {
    constexpr int kFar = kReach * kTile;
    for (int along = -kWorn; along < kFar; along++) {
        const float out = static_cast<float>(along) + 0.5f;
        const float half = 11 + 5 * soft_step(15, 29, out);
        for (int side = -static_cast<int>(end.half); side < static_cast<int>(end.half); side++) {
            const float across = static_cast<float>(side) + 0.5f;
            const int x = static_cast<int>(std::floor(end.x + out * end.right - across * end.down)), y = static_cast<int>(std::floor(end.y + out * end.down + across * end.right));
            const uint8_t kind = ground.ground(x, y);
            if (kind != Style::kPavement && kind != Style::kCobbled && kind != Style::kGarden && kind != Style::kTrodden) continue;
            const bool path = out < 0 ? in_way(end, out, across) > 0 : std::fabs(across) < half;
            if (out < edge(across) && (!path || (kind != Style::kPavement && kind != Style::kCobbled))) continue;
            if (kind == Style::kTrodden && out > 22 + 4 * std::sin(0.34f * across) + 3 * std::cos(0.72f * across)) continue;
            const uint8_t to = path ? Style::kTrodden : Style::kGarden;
            ground.grounds[static_cast<size_t>(y * ground.width() + x)] = to;
            ground.kinds[to].is_there = true;
        }
    }
}

}  // namespace

void fray_streets(const RoomTiles& tiles, GroundPlan& ground) {
    find_ends(tiles, ground);
    for (const End& end : ground.ends) {
        auto& stones = ground.stones;
        size_t kept = 0;
        for (size_t i = 0; i < stones.size(); i++) {
            if (lost(stones[i], end, ground, tiles)) continue;
            if (i != kept) stones[kept] = stones[i];
            kept++;
        }
        stones.resize(kept);
        wear_away(ground, end);
    }
}

}  // namespace beyond
