#include "view/room_picture.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "view/rampart.h"
#include "view/rampart_stones.h"
#include "view/skin_hands.h"
#include "view/wall_stones.h"

namespace beyond {

namespace {

// What lies in each of the flat pictures, in the order in which the game draws it (hd_view.cpp).
struct Layer {
    Atlas::Place place;
    RoomTiles::Map map;
    RoomModels::Share share;
};
constexpr Layer kLayers[] = {
    {Atlas::kLower, RoomTiles::kFloorLower, RoomModels::kRest}, {Atlas::kLower, RoomTiles::kWaterLower, RoomModels::kRest},
    {Atlas::kLower, RoomTiles::kWallsLower, RoomModels::kRest}, {Atlas::kLower, RoomTiles::kDecorLower, RoomModels::kRest},
    {Atlas::kUpper, RoomTiles::kFloor, RoomModels::kRest}, {Atlas::kUpper, RoomTiles::kWater, RoomModels::kRest},
    {Atlas::kUpper, RoomTiles::kStairs, RoomModels::kRest}, {Atlas::kUpper, RoomTiles::kStairsDecor, RoomModels::kRest},
    {Atlas::kUpper, RoomTiles::kWalls, RoomModels::kRest}, {Atlas::kUpper, RoomTiles::kDecor, RoomModels::kRest},
    {Atlas::kUpper, RoomTiles::kHighest, RoomModels::kRest}, {Atlas::kHigher, RoomTiles::kHigher, RoomModels::kRest},
    {Atlas::kRoof, RoomTiles::kHighest, RoomModels::kRest},
};
constexpr uint32_t kFloors = 1u << RoomTiles::kFloorLower | 1u << RoomTiles::kFloor | 1u << RoomTiles::kWaterLower | 1u << RoomTiles::kWater;
constexpr RoomTiles::Map kScenery[] = {RoomTiles::kFloorLower, RoomTiles::kWallsLower, RoomTiles::kDecorLower, RoomTiles::kFloor, RoomTiles::kStairs,
                                       RoomTiles::kStairsDecor, RoomTiles::kWalls, RoomTiles::kDecor, RoomTiles::kHigher, RoomTiles::kHighest,
                                       RoomTiles::kWaterLower, RoomTiles::kWater};

template <typename Visit>
void each_layer(int part, Visit&& visit) {
    if (part == Atlas::kScenery || part == Atlas::kOverhead) {
        for (const RoomTiles::Map map : kScenery) visit(map, part == Atlas::kScenery ? RoomModels::kFirst : RoomModels::kSecond);
        return;
    }
    for (const Layer& layer : kLayers) {
        if (layer.place == part) visit(layer.map, layer.share);
    }
}

// Calls `visit(tile, map, column, row)` for all tiles of a part from below, with those of one more around these.
template <typename Visit>
void each_tile(const RoomModels& rooms, const RoomModel& room, int part, const RoomPicture::Side& side, Visit&& visit) {
    const auto shown = [&](int map, RoomModels::Share share, int column, int row) { return rooms.shown_tile(map, share, room.place.column + column, room.place.row + row); };
    if (part == RoomPicture::kStones) {
        // The tile of the ceiling again and again
        const uint32_t tile = room.roof_row < 0 ? 0 : shown(RoomTiles::kCeiling, RoomModels::kRest, room.roof_column, room.roof_row);
        for (int at = 0; tile && at < (side.columns + 2) * (side.rows + 2); at++) visit(tile, int{RoomTiles::kCeiling}, at % (side.columns + 2) - 1, at / (side.columns + 2) - 1);
        return;
    }
    each_layer(part, [&](RoomTiles::Map map, RoomModels::Share share) {
        for (int row = side.row - 1; row <= side.row + side.rows; row++) {
            for (int column = side.column - 1; column <= side.column + side.columns; column++) {
                if (const uint32_t tile = shown(map, share, column, row)) visit(tile, int{map}, column, row);
            }
        }
    });
}

}  // namespace

RoomPicture::Side RoomPicture::side_of(const RoomModel& room, int part) {
    if (part < Atlas::kPlaces) return {room.place.columns, room.place.rows, 0, 0};
    if (part == kRampart) return (room.rampart || Rampart::is_there(room.props)) ? Side{RampartStones::kWidth / kTile, RampartStones::kHeight / kTile, 0, 0} : Side{};
    return room.relief.meadow ? Side{} : Side{WallStones::kWidth / kTile, WallStones::kHeight / kTile, 0, 0};
}

RoomPicture::Side RoomPicture::side_in(const RoomModel& room, int part, const Rectangle& seen) {
    const Side all = side_of(room, part);
    if (part >= Atlas::kPlaces) return all;
    const auto tiles_to = [](double way) { return static_cast<int>(std::floor(way / kTile)); };
    const int left = std::max(tiles_to(seen.left - room.left) - 1, 0), right = std::min(tiles_to(seen.right - room.left) + 2, all.columns);
    const int top = std::max(tiles_to(seen.top - room.top) - 1, 0), bottom = std::min(tiles_to(seen.bottom - room.top) + 2, all.rows);
    return {std::max(right - left, 0), std::max(bottom - top, 0), left, top};
}

uint64_t RoomPicture::sum_of(const RoomModels& rooms, const RoomModel& room, int part) {
    const Side side = side_of(room, part);
    uint64_t sum = static_cast<uint64_t>(side.columns) << 32 | static_cast<uint64_t>(side.rows) << 1 | 1;
    if (part == kRampart || (part == kStones && (room.stones || !room.stone_picture.rgba.empty()))) return sum;
    each_tile(rooms, room, part, side, [&](uint32_t tile, int map, int column, int row) {
        sum = (sum ^ (static_cast<uint64_t>(tile) << 32 | static_cast<uint32_t>(map << 24 | (row + 1) << 12 | (column + 1)))) * 0x9E3779B97F4A7C15u;
        sum ^= sum >> 29;
    });
    if (part == Atlas::kLower || part == Atlas::kUpper) sum ^= room.ground[part == Atlas::kUpper].sum;
    return sum;
}

uint32_t RoomPicture::maps_of(Atlas::Place place) {
    static_assert(RoomTiles::kMaps <= 32);
    uint32_t maps = 0;
    each_layer(place, [&](RoomTiles::Map map, RoomModels::Share) { maps |= 1u << map; });
    return maps;
}

bool RoomPicture::lay(const RoomModels& rooms, const RoomModel& room, int part, const Side& side) {
    part_ = part;
    room_ = room.index;
    side_ = side;
    if (part == kRampart || (part == kStones && (room.stones || !room.stone_picture.rgba.empty()))) {
        // This view has painted them, without any lines.
        const Pixels picture = part == kRampart ? paint_rampart() : room.stone_picture;
        if (side_.columns == 0 || picture.width == 0) return false;
        begin();
        copy(picture);
        if (part == kStones && room.grid.beam) {
            // But a beam is the game's (wall_beams.h).
            const auto first = hands.begin() + static_cast<ptrdiff_t>(stride_ * static_cast<size_t>(WallStones::kLedge + kTile));
            std::fill(first, first + static_cast<ptrdiff_t>(stride_ * static_cast<size_t>(kTile + 2 * WallStones::kMargin - 1)), hand_of(rooms.sheet(), room.grid.beam));
        }
        return true;
    }
    if (!find_tiles(rooms, room)) return false;
    begin();
    if (has_things()) things_.clear(side_.columns + 2, side_.rows + 2);
    const TilePictures& pictures = rooms.pictures();
    for (const Tile& one : tiles_) {
        const int across = one.column - side_.column, down = one.row - side_.row;
        if (across < -1 || down < -1 || across > side_.columns || down > side_.rows) continue;
        const size_t at = corner(one.column, one.row);
        pictures.lay(one.tile, hand_of(rooms.sheet(), one.tile), static_cast<uint8_t>(one.map), &colours[at], &hands[at], &maps[at], stride_);
        if (has_things()) things_.put(across + 1, down + 1, one.tile);
        if (const uint64_t bands = bands_of(one.tile)) {
            for (size_t i = 0; i < kTile * kTile; i++) {
                if (bands >> i & 1) hands[at + i / kTile * stride_ + i % kTile] = Hand::kBand;
            }
        }
        const bool is_inside = across >= 0 && down >= 0 && across < side_.columns && down < side_.rows;
        if (is_inside && pictures.moves(one.tile)) moving_[static_cast<size_t>(down * side_.columns + across)] = true;
    }
    if (has_things()) things_.find();
    lay_ground(room);
    return true;
}

RoomPicture::Place RoomPicture::place_of(int column, int row) const {
    const int first = has_things() ? things_.first(column - side_.column + 1, row - side_.row + 1) : ThingTiles::kNone;
    if (first == ThingTiles::kNone) return {column, row};
    return {column - side_.column + 1 - first % things_.columns(), row - side_.row + 1 - first / things_.columns()};
}

// All that lie there, and where, with one more around them, because outlines reach a little further. False if there are none.
bool RoomPicture::find_tiles(const RoomModels& rooms, const RoomModel& room) {
    const int first_column = side_.column, first_row = side_.row, last_column = first_column + side_.columns, last_row = first_row + side_.rows;
    int left = last_column, top = last_row, right = first_column, bottom = first_row;
    tiles_.clear();
    each_tile(rooms, room, part_, side_, [&](uint32_t tile, int map, int column, int row) {
        tiles_.push_back({tile, map, column, row});
        if (column < first_column || row < first_row || column >= last_column || row >= last_row) return;
        left = std::min(left, column);
        top = std::min(top, row);
        right = std::max(right, column + 1);
        bottom = std::max(bottom, row + 1);
    });
    if (right <= left) return false;
    left = std::max(left - 1, first_column);
    top = std::max(top - 1, first_row);
    side_ = {std::min(right + 1, last_column) - left, std::min(bottom + 1, last_row) - top, left, top};
    return true;
}

void RoomPicture::begin() {
    stride_ = static_cast<size_t>((side_.columns + 2) * kTile);
    colours.assign(stride_ * static_cast<size_t>((side_.rows + 2) * kTile), 0);
    hands.assign(colours.size(), Matter::kStone);
    maps.assign(colours.size(), 0);
    lines.assign(colours.size(), 0);
    tones.assign(colours.size(), OwnTones::kSame);
    moving_.assign(static_cast<size_t>(side_.columns * side_.rows), false);
}

void RoomPicture::go_on(int step) {
    if (part_ >= kStones) return;  // the game has not drawn those
    const int width = static_cast<int>(stride_);
    switch (step) {
        case kLookAt: outlines_.look_at(colours, width); break;
        case kFindLines: outlines_.find(hands, width); break;
        case kTakeLines: outlines_.take_found(colours, hands, width, lines); break;
        case kFindSeams:
            outlines_.find_seams(width, seams_);
#if defined(__3DS__)
            outlines_.clear();
#endif
            break;
        default: find_tones();
    }
}

void RoomPicture::find_tones() {
    // The stones of floors have their tones from who lays those (ground_painter.h).
    if (part_ == Atlas::kLower || part_ == Atlas::kUpper) {
        for (size_t i = 0; i < seams_.size(); i++) seams_[i] = kFloors >> maps[i] & 1 ? uint8_t{Outlines::kDarkSeam} : seams_[i];
    }
    own_.find(seams_, hands, static_cast<int>(stride_), {room_, side_.column * kTile, side_.row * kTile, has_things() ? &things_ : nullptr}, tones);
#if defined(__3DS__)
    std::vector<uint8_t>().swap(hands);
    std::vector<uint8_t>().swap(maps);
    std::vector<uint8_t>().swap(lines);
    std::vector<uint8_t>().swap(seams_);
    std::vector<Tile>().swap(tiles_);
    std::vector<bool>().swap(moving_);
#endif
}

// Its pictures lie over those of the game's floors, as Scene::lay_ground() lays them. What the other maps have there hides them.
void RoomPicture::lay_ground(const RoomModel& room) {
    if (part_ != Atlas::kLower && part_ != Atlas::kUpper) return;
    const Pixels& picture = room.ground[part_ == Atlas::kUpper].picture;
    if (picture.width != room.place.columns * kTile) return;
    const int left = side_.column * kTile, top = side_.row * kTile, width = side_.columns * kTile;
    for (int at = 0; at < width * side_.rows * kTile; at++) {
        const int x = at % width, y = at / width;
        const uint8_t* const from = &picture.rgba[static_cast<size_t>((top + y) * picture.width + left + x) * 4];
        const size_t to = corner(side_.column, side_.row) + static_cast<size_t>(y) * stride_ + static_cast<size_t>(x);
        if (from[3] != 1 || !(kFloors >> maps[to] & 1)) continue;
        colours[to] = static_cast<uint32_t>(from[0] | from[1] << 8 | from[2] << 16) | 0xff000000;
        hands[to] = Hand::kGround;
    }
}

// Past its edges it goes on with its last pixels.
void RoomPicture::copy(const Pixels& picture) {
    const int width = static_cast<int>(stride_);
    for (int at = 0; at < static_cast<int>(colours.size()); at++) {
        const int x = std::clamp(at % width - kTile, 0, picture.width - 1), y = std::clamp(at / width - kTile, 0, picture.height - 1);
        std::memcpy(&colours[static_cast<size_t>(at)], &picture.rgba[static_cast<size_t>((y * picture.width + x) * 4)], sizeof colours[0]);
    }
}

}  // namespace beyond
