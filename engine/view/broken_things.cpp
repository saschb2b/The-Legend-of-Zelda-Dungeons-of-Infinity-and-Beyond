#include "view/broken_things.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <utility>

#include "view/all_around.h"
#include "view/chance.h"

namespace beyond {

namespace {

constexpr double kThin = 0.3;   // What is not higher than that is the floor itself.
constexpr double kAfter = 0.5;  // What lies on something is drawn so soon after it (Breakage::Spot::order), and before whatever stands on that, which has the next row.
constexpr double kStep = 1.5;  // Pieces slide over the edge of a plate, and over nothing that is higher than that.

// So high something stands there on its floor. The crown of a tree and the beam of a gate hang over what falls below them.
double top_at(const HeightMap& map, double x, double y) {
    constexpr int kOver = 10 * HeightMap::kSteps;
    const int column = static_cast<int>(std::floor(x - static_cast<double>(map.x))), row = static_cast<int>(std::floor(y - static_cast<double>(map.y)));
    if (column < 0 || row < 0 || column >= map.width || row >= map.height || map.rises.empty()) return 0;
    const size_t at = static_cast<size_t>(row) * static_cast<size_t>(map.width) + static_cast<size_t>(column);
    if (!map.under.empty() && map.under[at] != HeightMap::kOpen && map.under[at] > kOver) return 0;
    return static_cast<double>(map.rises[at]) / HeightMap::kSteps;
}

// How high it lies between what is on both sides of it, if that is a plate or not much higher: nothing falls into the crack between two of them.
double bridge_at(const HeightMap& map, double x, double y, double aside, double ahead) {
    constexpr double kFlat = 4;
    const double high = std::min(top_at(map, x - aside, y - ahead), top_at(map, x + aside, y + ahead));
    return high < kFlat ? high : 0;
}
constexpr double kCrack = 2.2;  // so far to each side at most

double base_of(bool is_low) { return is_low ? static_cast<double>(kLowerFloor) : 0; }

}  // namespace

bool BrokenThings::Obstacle::has(double at_x, double at_y) const {
    const double across = std::fabs(at_x - x) / wide, down = std::fabs(at_y - y) / deep;
    return is_round ? across * across + down * down < 1 : across < 1 && down < 1;
}

BrokenThings::Room& BrokenThings::room_of(int index) {
    const auto found = std::find_if(kept_.begin(), kept_.end(), [&](const Room& room) { return room.index == index; });
    if (found != kept_.end()) return *found;
    kept_.emplace_back().index = index;
    return kept_.back();
}

// --- What a room answers ---------------------------------------------------------------------------------------------

void BrokenThings::find_obstacles(const RoomModel& room, const std::vector<Stand>& stands) {
    constexpr double kRound = 6.4, kBefore = 3.9, kTall = 11, kDeepest = 16, kFlat = 3;
    obstacles_.clear();
    const auto is_here = [&](double x, double y) { return x >= room.left && y >= room.top && x < room.right && y < room.bottom; };
    for (const Stand& stand : stands) {
        if (!stand.form || stand.whom() >= 0 || stand.touch.air > 1 || stand.is_up() || !is_here(stand.middle, stand.spot.y - 1)) continue;
        Obstacle one;
        one.is_low = stand.low;
        one.x = stand.middle + stand.spot.aside;
        const ThingShape shape = stand.form->shape;
        one.is_round = shape == ThingShape::kPot || shape == ThingShape::kSkull || shape == ThingShape::kTreeGlobe || shape == ThingShape::kSnowmanGlobe;
        one.wide = one.is_round ? kRound : std::max(stand.touch.half - 0.5, 2.0);
        one.deep = one.is_round ? kRound : std::min(one.wide, kDeepest / 2);
        one.y = stand.spot.y - (one.is_round ? kBefore : one.deep - 0.5);
        const double tall = stand.form->rows() - 2 * one.deep * TiltedCamera::kCosine;  // Its picture shows its front above the floor that it stands on.
        one.high = one.is_round ? kTall : shape == ThingShape::kSwitch || tall < kFlat ? 0 : 64;
        if (shape == ThingShape::kKnob) {
            constexpr double kButton = 4.4, kMiddle = 4.5, kRises = 2.9;  // (add_knob)
            one.is_round = true, one.wide = one.deep = kButton, one.y = stand.spot.y - kMiddle, one.high = 0, one.rises = kRises;
        }
        obstacles_.push_back(one);
    }
    for (const Rectangle& part : moving_) {
        const double x = static_cast<double>(part.left + part.right) / 2, y = static_cast<double>(part.top + part.bottom) / 2;
        if (!is_here(x, y)) continue;
        for (const bool is_low : {false, true}) obstacles_.push_back({x, y, static_cast<double>(part.right - part.left) / 2, static_cast<double>(part.bottom - part.top) / 2, 0, false, is_low});
    }
}

// A button has to lie free, and so has what was in the pots. That has a place of its own. The game puts it there in the same step, so it has nearly the same number as what the game shows of the break.
void BrokenThings::find_treasures(Room& kept, const std::vector<Stand>& stands) const {
    constexpr double kHere = 15;  // What goes further away is somebody.
    constexpr int kNear = 12;
    std::vector<int> there;
    std::vector<Vector> places;
    for (const Stand& stand : stands) {
        if (stand.form || !stand.type || stand.type->kind != ThingType::kStanding || stand.whom() >= 0) continue;
        const Vector at{stand.middle + stand.spot.aside, stand.spot.y, 0};
        const auto was_in = [&](const Breakage& broken) {
            return broken.maker != 0 && stand.instance != broken.maker && std::abs(stand.instance - broken.maker) <= kNear && std::hypot(stand.start.x - broken.from.x, stand.start.y - broken.from.y) <= kHere;
        };
        const bool is_known = std::find(kept.treasures.begin(), kept.treasures.end(), stand.instance) != kept.treasures.end();
        if (!is_known && std::none_of(kept.shards.flying().begin(), kept.shards.flying().end(), was_in)) continue;
        if (std::hypot(at.x - stand.start.x, at.y - stand.start.y) > kHere) continue;
        there.push_back(stand.instance);
        places.push_back(at);
    }
    for (const Obstacle& one : obstacles_) {
        if (one.rises > 0) places.push_back({one.x, one.y, 0});
    }
    kept.treasures = std::move(there);
    kept.shards.keep_free(places);
}

// Out of the way through a wall, on the side on which it came in.
void BrokenThings::leave_door(double x, double y, Breakage::Spot& spot) const {
    constexpr double kLeaves = 0.5;
    double deep = 0;
    const Door* const door = rooms_.find_way(x, y, deep);
    if (!door) return;
    spot.push_x = -door->across * kLeaves;
    spot.push_y = -door->down * kLeaves;
}

// It is on it already, and goes to the side that is nearest and has no wall.
void BrokenThings::leave_obstacle(const Obstacle& one, double x, double y, Breakage::Spot& spot) const {
    constexpr double kLeaves = 0.5, kBeyond = 2, kWall = 1000;
    double least = 1e9;
    for (const auto& way : {Vector{0, 1, 0}, Vector{0, -1, 0}, Vector{1, 0, 0}, Vector{-1, 0, 0}}) {
        const double goes = way.x != 0 ? one.wide - (x - one.x) * way.x : one.deep - (y - one.y) * way.y;
        const double far = goes + (rooms_.is_wall(x + way.x * (goes + kBeyond), y + way.y * (goes + kBeyond)) ? kWall : 0);
        if (far >= least) continue;
        least = far;
        spot.push_x = way.x * kLeaves;
        spot.push_y = way.y * kLeaves;
    }
}

void BrokenThings::find_scenery(Room& kept, const RoomModel& room, const FlyingShard& piece, double x, double y, Breakage::Spot& spot) const {
    const HeightMap& heights = spot.is_low ? room.heights.lower : room.heights.upper;
    const double own = std::max(spot.floor - base_of(spot.is_low), 0.0);
    double high = top_at(heights, x, y);
    if (high - own < kThin) high = std::max(bridge_at(heights, x, y, kCrack, 0), bridge_at(heights, x, y, 0, kCrack));
    high -= own;
    if (high < kThin) return;
    if (piece.at.z + kStep < spot.floor + high) {
        spot.kind = Breakage::Spot::kWall;
        if (y < piece.at.y) spot.order = piece.at.y;  // It lies before that.
        return;
    }
    spot.floor += high;
    // The foot of a wall is drawn with that, before all that stands in the room. The map marks what else is there, unless it is as low as a slab. No slab is deeper than two tiles.
    constexpr double kSlab = 5, kBeside = 5, kDeepest = 2 * kTile;
    const bool is_slab = own + high < kSlab;
    const bool is_at_wall = rooms_.is_wall(x - kBeside, y) || rooms_.is_wall(x + kBeside, y) || rooms_.is_wall(x, y - kBeside) || rooms_.is_wall(x, y + kBeside);
    const auto is_scenery = [&](double down) {
        return heights.has_scenery(x, down) || tile_at(kept, room, static_cast<int>(std::floor((x - room.grid.x) / kTile)), static_cast<int>(std::floor((down - room.grid.y) / kTile))).has_bodies;
    };
    if (is_at_wall ? is_slab || !heights.has_scenery(x, y) : !is_scenery(y)) return;
    // It is seen as soon as what it lies on is there, and before whoever stands on that further to the south. That ends at its foot, in a row of tiles.
    constexpr double kFar = 48, kAlike = 0.6;
    const auto is_on = [&](double down) {
        return std::max(top_at(heights, x, down), bridge_at(heights, x, down, kCrack, 0)) - own >= std::max(high * kAlike, kThin) && is_scenery(down);
    };
    double foot = y;
    while (foot < y + kCrack && !is_on(foot)) foot++;
    while (foot < y + kFar && is_on(foot)) foot++;
    if (is_slab && foot > y + kDeepest) return;
    spot.order = std::ceil(foot / kTile) * kTile + kAfter;
}

// The plate on this tile. It lies in the shadows, so the map of heights knows nothing of it.
void BrokenThings::find_plate(const RoomModel& room, double left, double top, Room::Tile& tile) const {
    constexpr struct { ThingShape shape; float high; } kPlates[] = {{ThingShape::kPlate, static_cast<float>(kPlateHigh)}, {ThingShape::kGlobeStand, 2.1f}};
    for (int i = 0; i < 4 && !tile.foot; i++) {
        for (const auto& plate : kPlates) {
            if (!room.props.has_shape(plate.shape, left - i % 2 * kTile, top + (1 + i / 2) * kTile, tile.is_low)) continue;
            tile.aside = static_cast<uint8_t>(i % 2), tile.foot = static_cast<uint8_t>(1 + i / 2);
            tile.high = plate.high;
        }
    }
}

bool BrokenThings::has_bodies(const RoomModel& room, double left, double top, bool is_low) const {
    constexpr double kHalf = kTile / 2.0, kPlate = 8;  // from the middle of a plate to its edge
    const HeightMap& heights = is_low ? room.heights.lower : room.heights.upper;
    const auto to_tile = [](double at, double from) { return from + std::round((at - from) / kTile) * kTile; };
    return std::any_of(heights.feet.begin(), heights.feet.end(), [&](const HeightMap::Foot& foot) {
        const double x = static_cast<double>(heights.x + foot.x), y = static_cast<double>(heights.y + foot.y);
        if (std::fabs(x - left - kHalf) > static_cast<double>(foot.wide) + kHalf || std::fabs(y - top - kHalf) > static_cast<double>(foot.deep) + kHalf) return false;
        const double plate_left = to_tile(x - kPlate, room.props.x), plate_foot = to_tile(y + kPlate, room.props.y);
        return !room.props.has_shape(ThingShape::kPlate, plate_left, plate_foot, is_low) && !room.props.has_shape(ThingShape::kGlobeStand, plate_left, plate_foot, is_low);
    });
}

// On most tiles hardly any of the questions below has to be asked then.
BrokenThings::Room::Tile BrokenThings::find_tile(const RoomModel& room, int column, int row) const {
    constexpr double kFirst = 0.5, kStepAside = 7.0 / 3;
    const double left = room.grid.x + column * kTile, top = room.grid.y + row * kTile, x = left + kTile / 2, y = top + kTile / 2;
    Room::Tile tile;
    tile.kind = Room::Tile::kAnything;
    if (x < room.left || y < room.top || x >= room.right || y >= room.bottom) return tile;
    tile.is_low = rooms_.is_low(x, y);
    find_plate(room, left, top, tile);
    if (rooms_.is_wall(x, y)) {
        // Where a pot stands there is a floor, even if the room has a wall there: before one in the north, and in some corners.
        if (!tile.foot) tile.is_low = !tile.is_low, find_plate(room, left, top, tile);
        if (tile.foot) tile.kind = Room::Tile::kPlate;
        return tile;
    }
    if (rooms_.has_liquid(x, y) || !rooms_.has_floor(x, y)) return tile;
    tile.has_bodies = has_bodies(room, left, top, tile.is_low);
    const HeightMap& heights = tile.is_low ? room.heights.lower : room.heights.upper;
    double deep = 0;
    for (int i = 0; i < 16; i++) {
        const double there_x = left + kFirst + i % 4 * kStepAside, there_y = top + kFirst + i / 4 * kStepAside;
        if (rooms_.is_on_stairs(there_x, there_y) || rooms_.find_way(there_x, there_y, deep)) return tile;
        if (std::fabs(rooms_.height_at(there_x, there_y, tile.is_low) + rooms_.ground_at(there_x, there_y, tile.is_low) - base_of(tile.is_low)) > 0.01) return tile;
    }
    tile.kind = tile.foot ? Room::Tile::kPlate : Room::Tile::kFloor;
    for (int i = 0; i < kTile * kTile; i++) {
        if (top_at(heights, left + i % kTile + 0.5, top + i / kTile + 0.5) >= kThin) tile.kind = Room::Tile::kThings;
    }
    return tile;
}

BrokenThings::Room::Tile& BrokenThings::tile_at(Room& kept, const RoomModel& room, int column, int row) const {
    if (!room.grid.has(column, row)) {
        kept.beyond.kind = Room::Tile::kAnything;
        return kept.beyond;
    }
    if (kept.serial != room.serial || kept.tiles.empty()) {
        kept.serial = room.serial;
        kept.tiles.assign(static_cast<size_t>(room.grid.width) * static_cast<size_t>(room.grid.height), {});
    }
    Room::Tile& known = kept.tiles[room.grid.at(column, row)];
    if (known.kind == Room::Tile::kUnknown) known = find_tile(room, column, row);
    return known;
}

// So far around a place on nothing but floor there is all the same.
double BrokenThings::find_room(Room& kept, const RoomModel& room, double x, double y) const {
    constexpr int kMost = 2;  // tiles to each side
    const double across = (x - room.grid.x) / kTile, down = (y - room.grid.y) / kTile;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    Room::Tile& here = tile_at(kept, room, column, row);
    if (here.rings == Room::Tile::kNotAsked) {
        const auto is_same = [&](int a, int b) { return here.is_like(tile_at(kept, room, column + a, row + b)); };
        here.rings = 0;
        for (bool goes_on = true; goes_on && here.rings < kMost;) {
            const int far = here.rings + 1;
            for (int i = -far; i <= far && goes_on; i++) goes_on = is_same(i, -far) && is_same(i, far) && is_same(-far, i) && is_same(far, i);
            if (goes_on) here.rings = static_cast<uint8_t>(far);
        }
    }
    const double aside = across - column, ahead = down - row;
    return (here.rings + std::min({aside, 1 - aside, ahead, 1 - ahead})) * kTile;
}

Breakage::Spot BrokenThings::answer(Room& kept, const RoomModel& room, const FlyingShard& piece, double x, double y) const {
    constexpr double kDown = 0.5, kNear = 3;
    Breakage::Spot spot;
    spot.kind = Breakage::Spot::kWall;
    if (x < room.left || y < room.top || x >= room.right || y >= room.bottom) return spot;
    const int column = static_cast<int>(std::floor((x - room.grid.x) / kTile)), row = static_cast<int>(std::floor((y - room.grid.y) / kTile));
    const Room::Tile tile = tile_at(kept, room, column, row);
    const bool is_plain = tile.kind != Room::Tile::kAnything;
    if (!is_plain && rooms_.is_wall(x, y)) return spot;
    spot.is_low = is_plain ? tile.is_low : rooms_.is_low(x, y);
    // From below nothing gets onto the upper floor, unless it is as high as that already.
    if (!spot.is_low && piece.is_low && piece.at.z < -kStep) return spot;
    spot.kind = Breakage::Spot::kFree;
    if (is_plain) {
        spot.floor = base_of(spot.is_low);
        if (tile.kind == Room::Tile::kFloor) spot.around = find_room(kept, room, x, y);
    } else if (rooms_.has_liquid(x, y) || !rooms_.has_floor(x, y)) {
        spot.kind = Breakage::Spot::kGone;
        spot.is_wet = rooms_.has_liquid(x, y);
        return spot;
    } else {
        spot.floor = rooms_.height_at(x, y, spot.is_low) + rooms_.ground_at(x, y, spot.is_low);
        if (rooms_.is_on_stairs(x, y)) {
            // Down there
            spot.push_y = rooms_.height_at(x, y - kNear, spot.is_low) > rooms_.height_at(x, y + kNear, spot.is_low) ? kDown : -kDown;
            return spot;
        }
        leave_door(x, y, spot);
    }
    if (tile.kind != Room::Tile::kFloor && tile.kind != Room::Tile::kPlate) find_scenery(kept, room, piece, x, y, spot);
    if (spot.kind == Breakage::Spot::kWall) return spot;
    const double plate = base_of(spot.is_low) + static_cast<double>(tile.high);
    if (tile.foot && tile.is_low == spot.is_low) {
        // Two of them side by side have only a crack between them, and there it lies on both. The foot of a wall may be higher.
        const double left = room.grid.x + (column - tile.aside) * kTile, foot = room.grid.y + (row + tile.foot) * kTile;
        if (tile.kind == Room::Tile::kPlate) spot.around = std::min({x - left, left + 2 * kTile - x, foot - y, y - foot + 2 * kTile});
        spot.floor = std::max(spot.floor, plate);
        spot.order = std::max(spot.order, foot + kAfter);
    }
    for (const Obstacle& one : obstacles_) {
        if (one.is_low != spot.is_low) continue;
        spot.around = std::min(spot.around, std::max({std::fabs(x - one.x) - one.wide, std::fabs(y - one.y) - one.deep, 0.0}));
        if (!one.has(x, y)) continue;
        if (one.rises > 0) {
            if (!one.has(piece.was.at.x, piece.was.at.y) && piece.at.z + kStep < spot.floor + one.rises) {
                spot.kind = Breakage::Spot::kWall;
                return spot;
            }
            spot.floor += one.rises;
        }
        if (one.high > 0 && !one.has(piece.was.at.x, piece.was.at.y) && piece.at.z < spot.floor + one.high) {
            spot.kind = Breakage::Spot::kWall;
            if (y < piece.at.y) spot.order = piece.at.y;
            return spot;
        }
        leave_obstacle(one, x, y, spot);
        spot.gives_in = one.high > 0;
    }
    return spot;
}

// --- What happens ----------------------------------------------------------------------------------------------------

// Since one has seen it last it flew on, to the floor or to the wall. The game lets it get into that a little before it breaks.
void BrokenThings::go_on(BrokenPot& pot) const {
    constexpr int kParts = 4, kInside = 24;
    constexpr double kWide = 5.6;
    if (pot.blow.kind != PotBlow::kDropped && pot.blow.kind != PotBlow::kThrown) return;
    const Vector& way = pot.blow.way;
    const auto is_wall = [&](const Vector& at) { return rooms_.is_wall(at.x + way.x * kWide, at.y + way.y * kWide); };
    if (is_wall(pot.foot)) {
        Vector back = pot.foot;
        for (int i = 0; i < kInside && is_wall(back); i++) back = back - way;
        if (!is_wall(back)) pot.foot = back;  // Otherwise it stood in a niche.
        return;
    }
    for (int i = 0; i < kParts; i++) {
        Vector next = pot.foot + pot.blow.went * (1.0 / kParts);
        next.z = std::max(next.z, pot.floor);
        const double comes = std::clamp((pot.foot.z - next.z) * pot.slants, 0.0, pot.leans);
        next = next + pot.back * comes;
        if (is_wall(next)) return;
        pot.leans -= comes;
        pot.foot = next;
    }
}

// A step away from its plate, where its pieces come to rest if nothing is there
void BrokenThings::find_ways_out(Room& kept, const RoomModel& room, BrokenPot& pot) const {
    constexpr double kAway = 17;
    FlyingShard piece;
    piece.is_low = pot.is_low;
    piece.at = piece.was.at = {pot.foot.x, pot.foot.y, pot.floor};
    for (int i = 0; i < 8; i++) {
        const Vector there = pot.foot + BrokenPot::way_out(i) * kAway;
        const Breakage::Spot spot = answer(kept, room, piece, there.x, there.y);
        if (spot.kind == Breakage::Spot::kGone) continue;  // What flies there falls, but nothing is sent there.
        const bool is_free = spot.kind == Breakage::Spot::kFree && !spot.pushes() && spot.floor < rooms_.height_at(there.x, there.y, spot.is_low) + rooms_.ground_at(there.x, there.y, spot.is_low) + kThin;
        (is_free ? pot.free : pot.blocked) |= static_cast<uint8_t>(1 << i);
    }
}

void BrokenThings::step(const std::vector<BrokenPot>& pots, const std::vector<Happening>& happenings, const std::vector<Feet>& feet, const std::vector<Stand>& stands, int passed) {
    if (rooms_.floor() != floor_) clear();
    floor_ = rooms_.floor();
    sunk_.clear();
    if (around_ != AllAround::is_on()) {
        around_ = AllAround::is_on();
        for (Room& room : kept_) room.shards.look_again();
    }
    for (Room& room : kept_) {
        for (const Happening& one : happenings) {
            if (one.kind != Happening::kBlast) continue;
            const RoomModel* const there = rooms_.room_at(static_cast<double>(one.x), static_cast<double>(one.y));
            if (there && there->index == room.index) room.shards.blow(static_cast<double>(one.x), static_cast<double>(one.y), static_cast<double>(one.much));
        }
        const auto are_here = [&](const Feet& one) { return one.room == room.index; };
        const bool is_his = std::any_of(feet.begin(), feet.end(), are_here);
        if (passed <= 0 || !(is_his || room.shards.is_busy())) continue;
        // In a room that is not there at the moment they wait.
        const RoomModel* const model = rooms_.find_ready(room.index);
        if (!model || rooms_.room_at((model->left + model->right) / 2, (model->top + model->bottom) / 2) != model) continue;
        bool is_ready = false;
        for (int i = 0; i < passed; i++) {
            for (const Feet& one : feet) {
                if (are_here(one)) room.shards.push(one.x, one.y, one.low);
            }
            if (!room.shards.is_busy()) break;
            if (!is_ready) find_obstacles(*model, stands), find_treasures(room, stands);
            is_ready = true;
            room.shards.step([&, model](const FlyingShard& piece, double x, double y) { return answer(room, *model, piece, x, y); });
            if (is_his && room.shards.landing().hard > landing_.hard) landing_ = room.shards.landing();
            sunk_.insert(sunk_.end(), room.shards.sunk().begin(), room.shards.sunk().end());
        }
    }
    constexpr double kCrash = 3, kFades = 0.82;
    loud_ = pots.empty() ? loud_ * std::pow(kFades, passed) : kCrash;
    since_ += passed;
    for (BrokenPot pot : pots) {
        go_on(pot);
        const RoomModel* const model = rooms_.room_at(pot.foot.x, pot.foot.y);
        if (!model) continue;
        Room& kept = room_of(model->index);
        const bool is_clay = pot.what == Breaks::kClayPot;
        find_obstacles(*model, stands);
        pot.on_button = std::any_of(obstacles_.begin(), obstacles_.end(), [&](const Obstacle& one) { return one.rises > 0 && one.is_low == pot.is_low && one.has(pot.foot.x, pot.foot.y); });
        if (!is_clay) find_ways_out(kept, *model, pot);
        kept.shards.add(break_pot(pot, is_clay ? cuts_.take(pot.form) : bodies_.take(pot.what, pot.which)), fine_);
    }
    if (!feet.empty() && passed > 0) {
        constexpr double kReach = 130;  // so far he throws a bomb
        for (const Stand& stand : stands) {
            Breaks what;
            int which = 0;
            if (!stand.breaks(what, which)) continue;
            double far = kReach;
            for (const Feet& one : feet) far = std::min(far, std::hypot(stand.middle + stand.spot.aside - one.x, stand.spot.y - one.y));
            if (far >= kReach) continue;
            if (what == Breaks::kClayPot) cuts_.expect(*stand.pot, far);
            else bodies_.expect(what, which);
        }
        if (!bodies_.go_on()) cuts_.go_on();
    }
    moving_.clear();
}

// The larger a piece is the deeper it sounds, and no two are quite the same.
bool BrokenThings::hear(Clink& clink) {
    constexpr double kLeast = 0.42, kLoudest = 6, kSoftest = 0.12;
    constexpr double kSizes[] = {45, 24, 3};  // pixels, from one kind to the next
    constexpr int kEvery = 2;
    const KeptShards::Landing one = std::exchange(landing_, {});
    if (one.hard < kLeast + loud_ || since_ < kEvery) return false;
    clink.which = static_cast<int>(std::count_if(std::begin(kSizes), std::end(kSizes), [&](double size) { return one.large < size; }));
    clink.loud = static_cast<float>(kSoftest + (1 - kSoftest) * std::min((one.hard - kLeast) / (kLoudest - kLeast), 1.0));
    clink.pitch = (0.93f + 0.14f * static_cast<float>(chance(heard_++, clink.which, 4300))) * static_cast<float>(one.rings);
    loud_ = one.hard;
    since_ = 0;
    return true;
}

}  // namespace beyond
