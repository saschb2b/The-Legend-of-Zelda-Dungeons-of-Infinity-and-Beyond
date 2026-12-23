#include "view/rooms.h"

#include <algorithm>
#include <utility>

#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

// The tile maps that shape a room, in the order of their numbers. Those that may hold scenery come first.
struct Source {
    const char* name;  // the global variable that has the map
    Props::Plane plane;
    Sheet::Use use;
};
constexpr Source kSources[] = {
    {"TMID_Floor_Lower", Props::kLower, Sheet::kFloor},
    {"TMID_Walls_Lower", Props::kLower, Sheet::kWall},
    {"TMID_Decor_Lower", Props::kLower, Sheet::kWall},
    {"TMID_Floor_Upper", Props::kUpper, Sheet::kFloor},
    {"TMID_StairMonuments", Props::kUpper, Sheet::kWall},
    {"TMID_StairMonumentsDecor", Props::kUpper, Sheet::kWall},
    {"TMID_Walls_Upper", Props::kUpper, Sheet::kWall},
    {"TMID_Decor_Upper", Props::kUpper, Sheet::kWall},
    {"TMID_Tiles_Higher", Props::kOver, Sheet::kOverhead},
    {"TMID_Tiles_Highest", Props::kOver, Sheet::kOverhead},
    {"TMID_Tiles_Ceiling", Props::kOver, Sheet::kOverhead},
};

constexpr int kLongestSide = 512;       // tiles. No room of the game is nearly as large
constexpr int kStairsToTheNorth = 8;    // the level's number for these stairs
constexpr int kVillage = 4, kTownOfDwarves = 5, kHouse = 1;  // and for kinds of rooms
constexpr double kPictureWidth = 256, kPictureHeight = 224;
constexpr double kAhead = 96;           // pixels around the picture in which rooms are built before they can be seen

}  // namespace

RoomModels::Known::Known(Names& names)
    : current_room(names.number("CurrentRoomIndex")), next_room(names.number("TransitionRoomIndex")), level(names.number("Level")),
      index(names.number("Index")), rooms(names.number("Rooms")), x(names.number("x")), y(names.number("y")), column(names.number("TileX")),
      row(names.number("TileY")), columns(names.number("TileW")), height_in_tiles(names.number("TileH")), layout(names.number("Template")),
      stairs(names.number("Stairs")), height(names.number("height")), number(names.number("gid")), width(names.number("W")),
      kind(names.number("TemplateClass")), sort(names.number("TemplateSubClass")) {
    for (int map = 0; map < kMaps; map++) maps[map] = names.number(kSources[map].name);
}

RoomModels::RoomModels(World& world, Graphics& graphics)
    : world_(world), graphics_(graphics), known_(world.memory.names), waterfall_(find_object(world.game, "oWaterfall")) {
    for (int number = 0; number < kPropMaps; number++) layers_[number] = {this, number};
}

// --- The game's level data -------------------------------------------------------------------------------------------

const Value* RoomModels::global(Name name) const { return world_.scripts.globals().find(name); }
int RoomModels::current_index() const { return read_whole(global(known_.current_room), -1); }
int RoomModels::next_index() const { return read_whole(global(known_.next_room), -1); }
int RoomModels::current_floor() const { return read_whole(read_member(global(known_.level), known_.index), -1); }

bool RoomModels::find_place(int room, Place& place) const {
    const Value* const data = read_item(read_member(global(known_.level), known_.rooms), room);
    const auto whole = [&](Name name) { return read_whole(read_member(data, name), 0); };
    place.x = read_number(read_member(data, known_.x), 0);
    place.y = read_number(read_member(data, known_.y), 0);
    place.column = whole(known_.column);
    place.row = whole(known_.row);
    place.columns = whole(known_.columns);
    place.rows = whole(known_.height_in_tiles);
    place.stairs = read_member(read_member(data, known_.layout), known_.stairs);
    const int kind = whole(known_.kind);
    place.is_house = (kind == kVillage || kind == kTownOfDwarves) && whole(known_.sort) == kHouse;
    return place.columns > 0 && place.rows > 0 && place.columns <= kLongestSide && place.rows <= kLongestSide;
}

uint32_t RoomModels::tile(int map, int column, int row) const {
    if (!maps_[map]) return 0;
    const TileMap& tiles = maps_[map]->map;
    if (column < 0 || row < 0 || column >= tiles.columns() || row >= tiles.rows()) return 0;
    return tiles.tiles()[static_cast<size_t>(row) * static_cast<size_t>(tiles.columns()) + static_cast<size_t>(column)];
}

// The game cuts two rows out of the ceiling above a waterfall. The wall still goes on behind the water.
bool RoomModels::is_waterfall(double x, double y) const {
    bool found = false;
    world_.lists.each(waterfall_, [&](Instance& fall) {
        const double across = x - fall.x, down = y - fall.y;
        found = found || (across >= 0 && across < read_number(fall.find(known_.width), 0) && down >= 0 && down < 2 * kTile);
    });
    return found;
}

void RoomModels::read_props(const Place& place, std::vector<PropCell>& props) const {
    props.assign(static_cast<size_t>(place.columns * place.rows * Props::kPlanes), {});
    for (int row = 0; row < place.rows; row++) {
        for (int column = 0; column < place.columns; column++) {
            const int x = place.column + column, y = place.row + row;
            const auto cell = [&](int plane) -> PropCell& {
                return props[static_cast<size_t>((plane * place.rows + row) * place.columns + column)];
            };
            const bool cover = tile(kFloor, x, y) || tile(kWalls, x, y) || tile(kCeiling, x, y);
            for (int plane = 0; plane < Props::kPlanes; plane++) cell(plane).cover = cover;
            for (int map = 0; map < kPropMaps; map++) {
                PropCell& here = cell(kSources[map].plane);
                if (here.prop.shape != Prop::kFlat || (cover && kSources[map].plane == Props::kLower)) continue;
                here.prop = sheet_.prop(tile(map, x, y), kSources[map].use);
                here.first = static_cast<uint8_t>(map);
            }
        }
    }
}

RoomModels::Cells RoomModels::read_cells(const Place& place) const {
    Cells cells;
    read_props(place, cells.props);
    const int width = place.columns + 2 * kRim, height = place.rows + 2 * kRim;
    cells.relief.reserve(static_cast<size_t>(width * height));
    for (int row = -kRim; row < place.rows + kRim; row++) {
        for (int column = -kRim; column < place.columns + kRim; column++) {
            // The rim goes on with the tiles of the room's edge.
            const int across = std::clamp(column, 0, place.columns - 1), down = std::clamp(row, 0, place.rows - 1);
            const int x = place.column + across, y = place.row + down;
            const PropCell& over = cells.props[static_cast<size_t>((Props::kOver * place.rows + down) * place.columns + across)];
            const bool roof = tile(kCeiling, x, y) != 0;
            const bool wall = roof || Sheet::is_wall(tile(kWalls, x, y)) || is_waterfall(place.x + across * kTile, place.y + down * kTile);
            uint8_t cell = 0;
            if (roof) cell |= kCellRoof;
            if (wall) cell |= kCellWall;
            if (roof || (over.prop.shape == Prop::kFlat && tile(kHighest, x, y))) cell |= kCellAbove;
            if (over.prop.shape == Prop::kFlat && tile(kHigher, x, y)) cell |= kCellHigher;
            if (over.cover) cell |= kCellCover;
            if (wall || Sheet::is_wall(tile(kWallsLower, x, y)) || Sheet::is_doorway(tile(kDecorLower, x, y))) cell |= kCellUnder;
            if (across == column && down == row) cell |= kCellInner;
            cells.relief.push_back(cell);
        }
    }
    return cells;
}

// --- The models ------------------------------------------------------------------------------------------------------

void RoomModels::update(double x, double y) {
    x_ = x;
    y_ = y;
    uint32_t changes = 0;
    for (int map = 0; map < kMaps; map++) {
        maps_[map] = world_.layers.find_tile_map(read_whole(global(known_.maps[map]), -1));
        if (maps_[map]) changes += maps_[map]->map.changes();
    }
    const bool tiles_changed = changes != changes_;
    changes_ = changes;
    const int here = current_index(), next = next_index();
    for (size_t place = models_.size(); place-- > 0;) {
        const RoomModel& model = models_[place];
        const bool needed = model.index == here || model.index == next || is_near(model.left, model.top, model.right, model.bottom, 2 * kAhead);
        if (!needed || !is_same(model, tiles_changed)) drop(place);
    }
    bool built = want(here);
    built = want(next) || built;
    // At most one of those that only come near, so that no picture takes long.
    const int rooms = read_length(read_member(global(known_.level), known_.rooms));
    for (int index = 0; index < rooms; index++) {
        Place place;
        if (find(index) || !find_place(index, place)) continue;
        const double right = place.x + place.columns * kTile, bottom = place.y + place.rows * kTile;
        if (is_near(place.x, place.y, right, bottom, 0) || (!built && is_near(place.x, place.y, right, bottom, kAhead))) {
            build(index, place);
            built = true;
        }
    }
    for (RoomModel& model : models_) {
        model.shown = model.index == here || model.index == next || is_near(model.left, model.top, model.right, model.bottom, 0);
    }
}

// Whether a room lies in the picture or less than `margin` beside it.
bool RoomModels::is_near(double left, double top, double right, double bottom, double margin) const {
    return left < x_ + kPictureWidth + margin && right > x_ - margin && top < y_ + kPictureHeight + margin && bottom > y_ - margin;
}

// Most changes of tiles do not change the shape of a room.
bool RoomModels::is_same(const RoomModel& model, bool tiles_changed) const {
    Place place;
    if (model.floor != current_floor() || !find_place(model.index, place)) return false;
    if (place.x != model.left || place.y != model.top || place.column != model.column || place.row != model.row ||
        place.x + place.columns * kTile != model.right || place.y + place.rows * kTile != model.bottom) {
        return false;
    }
    if (!tiles_changed) return true;
    const Cells cells = read_cells(place);
    return cells.relief == model.cells && cells.props == model.props.cells;
}

// Whether it had to be built.
bool RoomModels::want(int index) {
    Place place;
    if (index < 0 || find(index) || !find_place(index, place)) return false;
    build(index, place);
    return true;
}

void RoomModels::build(int index, const Place& place) {
    std::vector<Stairs> stairs;
    for (int i = 0; i < read_length(place.stairs); i++) {
        const Value* const data = read_item(place.stairs, i);
        const auto whole = [&](Name name) { return read_whole(read_member(data, name), 0); };
        stairs.push_back({whole(known_.x), whole(known_.y), whole(known_.height), whole(known_.number) == kStairsToTheNorth});
    }
    Cells cells = read_cells(place);
    RoomModel model;
    model.index = index;
    model.floor = current_floor();
    model.left = place.x;
    model.top = place.y;
    model.right = place.x + place.columns * kTile;
    model.bottom = place.y + place.rows * kTile;
    model.column = place.column;
    model.row = place.row;
    model.relief = build_relief(cells.relief.data(), place.columns + 2 * kRim, place.rows + 2 * kRim,
                                static_cast<float>(place.x) - kRim * kTile, static_cast<float>(place.y) - kRim * kTile, std::move(stairs));
    model.props = build_props(std::move(cells.props), place.columns, place.rows, place.x, place.y);
    model.cells = std::move(cells.relief);
    model.is_house = place.is_house && model.relief.indoors;
    find_door(model);
    model.relief_mesh = graphics_.add_mesh(model.relief.corners.data(), model.relief.corners.size() / 4);
    model.props_mesh = graphics_.add_mesh(model.props.corners.data(), model.props.corners.size() / 4);
    model.relief.corners = {};
    model.props.corners = {};
    models_.push_back(std::move(model));
    version_++;
}

// The first gap in the walls near the southern edge. A wide one is no door.
void RoomModels::find_door(RoomModel& model) {
    const int width = model.relief.width, last = model.relief.height - kRim - 1;
    for (int row = last; row > std::max(last - 7, 0) && !model.has_door; row--) {
        int first = -1, end = -1;
        for (int column = kRim; column < width - kRim; column++) {
            if (model.cells[static_cast<size_t>(row * width + column)] & kCellWall) continue;
            if (first < 0) first = column;
            end = column;
        }
        if (first < 0) continue;
        if (end - first > 7) return;
        model.has_door = true;
        model.door_x = model.relief.x + (first + end + 1) * kTile / 2.0;
        model.door_y = model.relief.y + (row - 1.0) * kTile;
    }
}

void RoomModels::drop(size_t place) {
    graphics_.remove_block(models_[place].relief_mesh);
    graphics_.remove_block(models_[place].props_mesh);
    models_.erase(models_.begin() + static_cast<ptrdiff_t>(place));
    version_++;
}

void RoomModels::clear() {
    while (!models_.empty()) drop(models_.size() - 1);
}

void RoomModels::draw_props(Props::Group group, double from, double to, int texture) const {
    for (const RoomModel& model : models_) {
        const Props::Range range = model.props.between(group, from, to);
        if (model.shown) graphics_.draw_mesh(model.props_mesh, range.first, range.count, texture);
    }
}

bool RoomModels::has_props(Props::Group group, double from, double to) const {
    return std::any_of(models_.begin(), models_.end(), [&](const RoomModel& model) { return model.shown && model.props.between(group, from, to).count > 0; });
}

// --- Questions -------------------------------------------------------------------------------------------------------

const RoomModel* RoomModels::find(int index) const {
    const int floor = current_floor();
    for (const RoomModel& model : models_) {
        if (model.index == index && model.floor == floor) return &model;
    }
    return nullptr;
}

const RoomModel* RoomModels::room_at(double x, double y) const {
    for (const RoomModel& model : models_) {
        if (x >= model.left && y >= model.top && x < model.right && y < model.bottom) return &model;
    }
    return nullptr;
}

double RoomModels::height_at(double x, double y, bool lower) const {
    const RoomModel* const model = room_at(x, y);
    if (!model) return lower ? kLowerFloor : 0;
    return model->relief.height_at(static_cast<float>(x), static_cast<float>(y), lower);
}

uint8_t RoomModels::cell_at(double x, double y) const {
    const RoomModel* const model = room_at(x, y);
    if (!model) return 0;
    const int column = static_cast<int>((x - model->relief.x) / kTile), row = static_cast<int>((y - model->relief.y) / kTile);
    return model->cells[static_cast<size_t>(row * model->relief.width + column)];
}

uint32_t RoomModels::tile_at(int map, double x, double y) const {
    const RoomModel* const model = room_at(x, y);
    return model ? tile(map, model->column + static_cast<int>((x - model->left) / kTile), model->row + static_cast<int>((y - model->top) / kTile)) : 0;
}

bool RoomModels::has_floor(double x, double y) const { return tile_at(kFloor, x, y) != 0 || tile_at(kFloorLower, x, y) != 0; }
bool RoomModels::is_low(double x, double y) const { return tile_at(kFloor, x, y) == 0 && tile_at(kFloorLower, x, y) != 0; }

bool RoomModels::find_opening(uint8_t bits, double x, double y, const Rectangle& thing, Rectangle& opening) const {
    constexpr int kMost = 6, kSides[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    constexpr float kFar = 1e6f, kSize = kTile;
    const float column = std::floor(static_cast<float>(x) / kSize) * kSize, row = std::floor(static_cast<float>(y) / kSize) * kSize;
    int nearest = kMost + 1;
    for (const int(&side)[2] : kSides) {
        for (int step = 1; step < nearest; step++) {
            const float left = column + static_cast<float>(side[0] * step) * kSize, top = row + static_cast<float>(side[1] * step) * kSize;
            if (!room_at(left, top) || (cell_at(left, top) & bits)) continue;
            const Rectangle beyond{side[0] > 0 ? left : -kFar, side[1] > 0 ? top : -kFar, side[0] < 0 ? left + kSize : kFar, side[1] < 0 ? top + kSize : kFar};
            if (thing.left < beyond.right && thing.right > beyond.left && thing.top < beyond.bottom && thing.bottom > beyond.top) {
                nearest = step;
                opening = beyond;
            }
            break;
        }
    }
    return nearest <= kMost;
}

bool RoomModels::find_spot(double x, double y, bool lower, Spot& spot) const {
    const RoomModel* const model = room_at(x, y);
    return model && model->props.find_spot(x, y, lower, spot);
}

int RoomModels::prop_map(const TileMapThing& map) const {
    const auto found = std::find(maps_, maps_ + kPropMaps, &map);
    return found == maps_ + kPropMaps ? -1 : static_cast<int>(found - maps_);
}

// Whether this tile of a map is part of scenery.
bool RoomModels::holds_prop(int number, int column, int row) const {
    for (const RoomModel& model : models_) {
        const PropCell& cell = model.props.cell(kSources[number].plane, column - model.column, row - model.row);
        if (cell.prop.shape != Prop::kFlat) return number >= cell.first;
    }
    return false;
}

uint32_t RoomModels::choose_prop(const void* layer, int column, int row, uint32_t tile) {
    const PropLayer& from = *static_cast<const PropLayer*>(layer);
    return from.models->holds_prop(from.number, column, row) ? tile : 0;
}

uint32_t RoomModels::choose_bare(const void* layer, int column, int row, uint32_t tile) {
    const RoomModels& models = *static_cast<const PropLayer*>(layer)->models;
    const int number = static_cast<const PropLayer*>(layer)->number;
    if (!models.holds_prop(number, column, row)) return tile;
    if (kSources[number].use != Sheet::kFloor) return 0;
    // The floor beside it goes on. Two tiles at a time keep to its pattern, and the nearer side comes first.
    const auto is_prop = [&](uint32_t other) { return models.sheet_.prop(other, Sheet::kFloor).shape != Prop::kFlat; };
    const int near = is_prop(models.tile(number, column - 1, row)) ? 1 : -1;
    for (int far = 2; far <= 8; far += 2) {
        for (const int side : {near, -near}) {
            const uint32_t beside = models.tile(number, column + side * far, row);
            if (beside && !is_prop(beside)) return beside;
        }
    }
    return 0;
}

}  // namespace beyond
