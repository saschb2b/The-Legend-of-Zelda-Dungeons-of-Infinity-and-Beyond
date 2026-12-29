// What grows and lies on grounds without a lawn, in the village and below: where a path meets the soil, along cobbles, at the foot of walls and
// fences. All of it is lower than a knee, and most of the ground stays bare: a few places have much of it and long stretches nothing at all.
#include <algorithm>
#include <cmath>

#include "view/matter.h"
#include "view/meadow_builder.h"
#include "view/own_chance.h"
#include "view/pieces.h"
#include "view/plants.h"
#include "view/season_meadow.h"
#include "view/village_models.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;

struct Way {
    int column, row;
};
// To the sides of a tile. What stands north of it is seen down to its foot, so that comes first.
constexpr Way kWays[] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}};

// What grows needs earth, or the joints between stones.
bool is_soft(uint8_t matter) { return matter == Matter::kEarth || matter == Matter::kSand; }
bool is_stone(uint8_t matter) { return matter == Matter::kStone || matter == Matter::kRough || matter == Matter::kWet; }

}  // namespace

// From 0 where nothing grows to 1 where much does. The same for a few tiles around.
double MeadowBuilder::wild_at(double x, double y) const {
    const double patch = patches_.at(std::fmod(std::fabs(x * 1.7 + 40), 256), std::fmod(std::fabs(y * 1.7), 256));
    const double part = std::clamp((patch - 0.44) / 0.24, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// A light on the wall in the south leans out over the floor before it. What grew there would be drawn over its flame.
bool MeadowBuilder::is_before_light(double x, double y) const {
    constexpr double kDeep = 2 * kTile;
    return std::any_of(hung_.begin(), hung_.end(), [&](const Rectangle& light) { return x > light.left && x < light.right && y > light.top - kDeep && y < light.bottom; });
}

// Whoever sits there has his feet before it.
bool MeadowBuilder::is_seat(int column, int row) const {
    for (const Props::Plane plane : {Props::kLower, Props::kUpper}) {
        const Prop& prop = props_.cell(plane, column, row).prop;
        const VillageBody* const body = prop.piece ? find_village_body(kPieceTable[prop.piece - 1].left, kPieceTable[prop.piece - 1].top) : nullptr;
        if (body && body->seat) return true;
    }
    return false;
}

bool MeadowBuilder::is_at_door(double x, double y) const {
    return std::any_of(doors_.begin(), doors_.end(), [&](const Door& door) { return door.is_bare(x, y); });
}

void MeadowBuilder::grow_wayside(int column, int row) {
    const Ground& here = ground(column, row);
    if (wayside_.much <= 0 || !here.free || here.shut || column < 0 || column >= props_.width) return;
    const double left = props_.x + column * kTile, top = props_.y + row * kTile, middle = kTile / 2.0;
    const Own own(left, top);
    const double wild = wild_at(left + middle, top + middle);
    planter_.go_to(here.lower ? Meadow::kOnLower : Meadow::kOnUpper, here.lower ? kLowerFloor : 0);
    // Where a sandy path joins a street, its old fringe no longer runs across the way. What grows follows the shoulders instead.
    for (const GroundPlan::End& end : ends_[!here.lower]) {
        const float x = static_cast<float>(column * kTile + kTile / 2), y = static_cast<float>(row * kTile + kTile / 2);
        const float out = end.along(x, y), side = std::fabs(end.across(x, y));
        if (out < -12 || out > 28 || side > end.half) continue;
        if (side < 10) return;
        if (out >= 16 && own(31) < 0.36 + 0.28 * wild) {
            const double at_x = left + own.between(32, 1, 7), at_y = top + own.between(33, 1, 7);
            grow_something(at_x, at_y, Matter::kEarth, false, own(34));
        }
        return;
    }
    if (here.grows == kGrowsStone) planter_.add_pebble(left + 4, top + 5, 4.0, Planter::kOchre);
    if (here.grows == kGrowsPebble) planter_.add_pebble(left + 4, top + 4.2, 2.4, Planter::kOchre);
    if (const GrowthLine* const line = line_of(here.grows)) {
        grow_fringe(*line, left, top, wild);
        return;
    }
    const bool soft = is_soft(here.matter);
    if (here.grows != kGrowsNothing || (!soft && !is_stone(here.matter))) return;

    for (const Way& way : kWays) {
        const int across = column + way.column, down = row + way.row;
        if (across < 0 || across >= props_.width || down < 0 || down >= props_.height) continue;
        const Ground& there = ground(across, down);
        const bool other = there.free && !there.shut && is_soft(there.matter) != soft;
        if (!there.shut && !other) continue;
        const int which = 10 * (way.column + 2) + 40 * (way.row + 2);
        if (own(which) > wayside_.much * (soft ? 0.09 + 0.42 * wild : 0.03 + 0.24 * wild)) continue;
        // Somewhere along that side, and close to it
        const double along = own.between(which + 1, 0.5, kTile - 0.5), away = middle - own.between(which + 2, 0.4, 1.8);
        const double x = left + (way.column ? middle + way.column * away : along), y = top + (way.row ? middle + way.row * away : along);
        if (way.row > 0 && is_before_light(x, y)) return;
        if (way.row < 0 && props_.season.is(Season::kSummer) && is_seat(across, down)) return;
        grow_something(x, y, here.matter, there.shut, own(which + 3));
        return;
    }
    if (wayside_.leaves && own(5) < (soft ? 0.004 : 0.012)) planter_.add_fallen(left + own(6) * kTile, top + own(7) * kTile);
    if (own(1) < wayside_.much * (soft ? 0.006 + 0.030 * wild : wayside_.cracks ? 0.002 + 0.040 * wild : 0)) grow_something(left + own(2) * kTile, top + own(3) * kTile, here.matter, false, own(4));
}

// A few petals have fallen from every bush in blossom, most of them on the side from where one sees it. In spring and in autumn the ground shows more of them (ground_leaves.h).
void MeadowBuilder::drop_petals(int column, int row) {
    if (props_.snows || props_.season.is(Season::kSpring) || props_.season.is(Season::kAutumn)) return;
    for (const Props::Plane plane : {Props::kLower, Props::kUpper}) {
        const Prop& prop = props_.cell(plane, column, row).prop;
        if (!prop.piece || prop.at) continue;
        const Piece& piece = kPieceTable[prop.piece - 1];
        const Tree* const tree = find_tree(piece.left, piece.top);
        if (!tree || !tree->blooms) continue;
        const bool lower = plane == Props::kLower;
        const double x = props_.x + column * kTile + tree->middle, y = props_.y + (row + piece.height) * kTile - 1.6 * tree->tub * 0.5;
        const Own own(x, y);
        planter_.go_to(lower ? Meadow::kOnLower : Meadow::kOnUpper, lower ? kLowerFloor : 0);
        for (int i = 0; i < 5; i++) {
            const double turn = own.between(60 + i, -0.12, 1.12) * kPi, far = tree->radius * own.between(70 + i, 0.72, 1.42);
            const double there_x = x + std::cos(turn) * far, there_y = y + std::sin(turn) * far * 0.62;
            const int across = static_cast<int>(std::floor((there_x - props_.x) / kTile)), down = static_cast<int>(std::floor((there_y - props_.y) / kTile));
            if (across < 0 || across >= props_.width || down < 0 || down >= props_.height) continue;
            const Ground& there = ground(across, down);
            if (!there.free || there.lower != lower) continue;
            planter_.add_petal(there_x, there_y, own.between(80 + i, 0.8, 1.15), tree->blossoms == kYellowColours ? Planter::kGolden : Planter::kRosy);
        }
    }
}

// One of the things that are found there. In the shelter of a wall there is more grass, and it is higher. In the desert no season brings anything else.
void MeadowBuilder::grow_something(double x, double y, uint8_t matter, bool sheltered, double which) {
    if (is_at_door(x, y)) return;
    const bool soft = is_soft(matter);
    if (matter != Matter::kSand && grow_in(props_.season, planter_, x, y, soft, sheltered)) return;
    const Own own(x, y);
    const bool grass = soft || wayside_.cracks;
    const double part = sheltered ? 1 : 0.7, straw = grass ? wayside_.straw * part : 0, green = straw + (grass ? wayside_.green * part : 0);
    const double moss = green + wayside_.moss * part + (grass ? 0 : wayside_.straw + wayside_.green) * part, high = (sheltered ? 1.36 : 1) * (soft ? 1 : 0.8);
    if (which < green) {
        planter_.add_tuft(x, y, own.between(1, 1.5, 2.5), 3 + static_cast<int>(3 * own(2)), own.between(3, 2.5, 4.0) * high, which < straw ? Planter::kStraw : Planter::kGreen);
    } else if (which < moss) {
        const double wide = soft ? 1 : 0.7;
        planter_.add_moss(x, y, own.between(0, 1.3, 2.7) * wide, wayside_.tone);
        if (own(4) < 0.5) planter_.add_moss(x + own.between(5, 1.6, 2.6) * wide, y + own.between(6, -0.8, 1.2), own.between(7, 0.7, 1.3) * wide, wayside_.tone);
    } else if (wayside_.stones && soft) {
        // A few of them, the largest first
        const int count = 1 + static_cast<int>(3 * own(8));
        for (int i = 0; i < count; i++) {
            const double turn = own(9 + i) * 2 * kPi, far = i * own.between(12 + i, 0.9, 1.5);
            planter_.add_pebble(x + std::cos(turn) * far, y + std::sin(turn) * far * 0.8, own.between(16, 0.7, 1.5) * (1 - 0.24 * i), own(20) < 0.6 ? Planter::kOchre : Planter::kGrey);
        }
    } else if (wayside_.stones) {
        planter_.add_pebble(x, y, own.between(0, 0.5, 0.9), Planter::kMint);
    }
}

// Where a path meets the soil: dry grass in small groups, and stones that feet have moved there.
void MeadowBuilder::grow_fringe(const GrowthLine& line, double left, double top, double wild) {
    for (int part = 0; part + 1 < line.count; part++) {
        const Own own(left + part * 3, top);
        const GrowthLine::Point &from = line.points[part], &to = line.points[part + 1];
        const auto at = [&](double along, double out) {
            return Placing{left + (from.x + (to.x - from.x) * along) / 2.0 - line.path_x * out, top + (from.y + (to.y - from.y) * along) / 2.0 - line.path_y * out};
        };
        if (own(0) < 0.10 + 0.42 * wild) {
            const Placing root = at(own(1), own.between(2, 0.2, 0.9));
            const Planter::Grass grass = own(3) < 0.7 ? Planter::kStraw : Planter::kGreen;
            planter_.add_tuft(root.x, root.y, own.between(4, 1.4, 2.6), 3 + static_cast<int>(3 * own(5)), own.between(6, 2.2, 4.6), grass);
            if (own(7) < 0.4) planter_.add_blade(root.x + own.between(8, -2.5, 2.5), root.y + 0.4, own.between(9, 2.0, 4.0), (own(10) - 0.5) * 3, 0.5, grass);
        }
        const int stones = own(11) < 0.16 + 0.34 * wild ? 1 + static_cast<int>(2.6 * own(12)) : 0;
        for (int i = 0; i < stones; i++) {
            const Placing place = at(own(13 + i), own.between(16 + i, -0.8, 0.8));
            planter_.add_pebble(place.x, place.y, own.between(19 + i, 0.45, 1.25), own(22 + i) < 0.72 ? Planter::kOchre : Planter::kGrey);
        }
    }
}

}  // namespace beyond
