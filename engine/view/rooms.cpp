#include "view/rooms.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/ground_reader.h"
#include "view/growth.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr double kPictureWidth = 256, kPictureHeight = 224;
constexpr double kAhead = 96;  // pixels around the picture in which rooms are built before they can be seen

// What the game throws on its first floor with dice, or nothing.
bool is_thrown(uint8_t grows) { return grows <= kGrowsFlower || grows == kGrowsStone || grows == kGrowsPebble; }
}  // namespace

RoomModels::RoomModels(World& world, Graphics& graphics, const KeptFloor* kept) : graphics_(graphics), level_(world, kept) {
    for (int map = 0; map < RoomTiles::kMaps; map++) shares_[map] = {this, map};
}

// --- The models ------------------------------------------------------------------------------------------------------

void RoomModels::update(double x, double y) {
    x_ = x;
    y_ = y;
    uint32_t changes = 0;
    for (int map = 0; map < RoomTiles::kMaps; map++) {
        maps_[map] = level_.find_map(map);
        if (maps_[map]) changes += maps_[map]->map.changes();
    }
    read_pictures();
    early_.reset();
    std::vector<Door> doors = level_.doors();
    const bool changed = changes != changes_ || !(doors == doors_);
    changes_ = changes;
    doors_ = std::move(doors);
    holes_ = level_.holes();

    // Which of them are closed changes nothing in the walls.
    for (const std::unique_ptr<RoomModel>& model : models_) {
        for (Doorway& doorway : model->doorways) {
            const auto awake = std::find(doors_.begin(), doors_.end(), doorway.door);
            if (awake != doors_.end()) doorway.door = *awake;
        }
    }

    const int here = level_.here(), next = level_.next(), floor = level_.floor();
    std::vector<std::pair<int, float>> known;  // so that a room that is built anew does not light up again
    for (size_t i = models_.size(); i-- > 0;) {
        RoomModel& model = *models_[i];
        Level::Room place;
        const bool same = model.floor == floor && level_.find_room(model.index, place) && is_same(model, place, changed);
        const bool needed = is_shown(model) || model.present > 0 || is_near(model.left, model.top, model.right, model.bottom, 2 * kAhead);
        if (!same && model.floor == floor) {
            known.push_back({model.index, model.present});
            painted_.push_back({model.index, floor, model.floors, {std::exchange(model.ground[0], {}), std::exchange(model.ground[1], {})}});
        }
        if (!same || !needed) drop(i);
    }
    const auto is_old = [&](const std::unique_ptr<RoomBuilder>& builder) {
        RoomModel& model = builder->model();
        Level::Room place;
        return model.floor != floor || !level_.find_room(model.index, place) || (builder->has_cells() && !is_same(model, place, changed)) ||
            !is_near(model.left, model.top, model.right, model.bottom, 2 * kAhead);
    };
    builders_.erase(std::remove_if(builders_.begin(), builders_.end(), is_old), builders_.end());

    const bool is_first = models_.empty() || is_expected_;
    is_expected_ = false;
    want(here);
    want(next);
    // Of those that are only near, the one that the player comes to first gets a step. What is begun of others stays.
    double at_x = x + kPictureWidth / 2, at_y = y + kPictureHeight / 2, shortest = 0;
    level_.find_player(at_x, at_y);
    int soon = -1;
    Level::Room place_soon;
    for (int index = 0; index < level_.rooms(); index++) {
        Level::Room place;
        if (find(index) || !level_.find_room(index, place)) continue;
        if (is_near(place.x, place.y, place.right(), place.bottom(), 0)) want(index);
        else if (is_near(place.x, place.y, place.right(), place.bottom(), kAhead)) {
            const double way = std::hypot(std::max({place.x - at_x, at_x - place.right(), 0.0}), std::max({place.y - at_y, at_y - place.bottom(), 0.0}));
            if (soon < 0 || way < shortest) soon = index, place_soon = place, shortest = way;
        }
    }
    // Most of the steps are of its ground (GroundPainter::step).
    spent_ = soon < 0 ? 0.0f : leaves_ ? 1500.0f : 400.0f;
    if (soon >= 0 && !builder_of(soon, place_soon).step()) add(finish(soon));
    for (const PaintedGround& one : painted_) {
        for (const GroundModel& ground : one.ground) ground.remove(graphics_);
    }
    painted_.clear();

    constexpr float kComes = 0.1f, kGoes = 0.07f;
    for (const std::unique_ptr<RoomModel>& model : models_) {
        for (const auto& [index, present] : known) {
            if (model->index == index) model->present = std::max(model->present, present);
        }
        if (!is_shown(*model)) model->present = std::max(model->present - kGoes, 0.0f);
        else model->present = is_first ? 1 : std::min(model->present + kComes, 1.0f);
    }
}

bool RoomModels::prepare() {
    for (int map = 0; map < RoomTiles::kMaps; map++) maps_[map] = level_.find_map(map);
    holes_ = level_.holes();
    for (int index = 0; index < level_.rooms(); index++) {
        Level::Room place;
        if (find(index) || !level_.find_room(index, place)) continue;
        if (!read_pictures() && !builder_of(index, place).step()) show(finish(index));
        return true;
    }
    return false;
}

// False if there is nothing to read any more, or not yet.
bool RoomModels::read_pictures() {
    if (!pictures_.empty() || !tile_set()) return false;
    pictures_.read(graphics_, *tile_set());
    return true;
}

bool RoomModels::expect(World& world, const KeptFloor& kept) {
    constexpr int kSouth = 0;
    if (is_expected_) return false;
    if (!expected_) expected_ = std::make_unique<Level>(world, &kept, true);
    for (int map = 0; map < RoomTiles::kMaps; map++) maps_[map] = expected_->find_map(map);
    return build_early(*expected_, kSouth);
}

bool RoomModels::expect_here() {
    const int here = level_.here();
    if (find(here)) return false;
    if (is_expected_ || (early_ && (early_->model().index != here || early_->model().floor != level_.floor()))) clear();
    for (int map = 0; map < RoomTiles::kMaps; map++) maps_[map] = level_.find_map(map);
    return build_early(level_, here);
}

// A portion of a room for a game that has not been drawn yet
bool RoomModels::build_early(const Level& level, int index) {
    Level::Room place;
    if (!level.find_room(index, place)) return false;
    if (read_pictures()) return true;
    if (!early_) early_ = std::make_unique<RoomBuilder>(sheet_, pictures_, grit_, level, graphics_, index, place, leaves_, sight_);
    if (early_->step()) return true;
    add(std::exchange(early_, nullptr)->take());
    is_expected_ = true;
    return true;
}

// Whether a room lies in the picture or less than `margin` beside it.
bool RoomModels::is_near(double left, double top, double right, double bottom, double margin) const {
    return left < x_ + kPictureWidth + margin && right > x_ - margin && top < y_ + kPictureHeight + margin && bottom > y_ - margin;
}

bool RoomModels::is_shown(const RoomModel& model) const {
    if (model.index == level_.here() || model.index == level_.next()) return true;
    // Past the edges of the picture one sees a little more of the lower floor. Under the open sky the land goes on there.
    const RoomModel* const here = current();
    const double more = here && here->relief.meadow && model.relief.meadow ? 1 - kLowerFloor : 0;
    return model.left < x_ + kPictureWidth + more / 2 && model.right > x_ - more / 2 && model.top < y_ + kPictureHeight &&
        model.bottom > y_ - more;
}

// Most changes of tiles do not change the shape of a room. The game throws tufts and pebbles on its first floor with dice. Where the title has
// built the room already, its own stay: nobody should see one come or go.
bool RoomModels::is_same(RoomModel& model, const Level::Room& place, bool changed) const {
    const Level::Room& old = model.place;
    const bool is_there = place.x == old.x && place.y == old.y && place.columns == old.columns && place.rows == old.rows;
    if (is_expected_ && is_there) model.place = place;  // the maps of the title are smaller
    if (!(place == model.place)) return false;
    if (!changed) return true;
    const RoomTiles tiles = RoomBuilder::tiles_of(level_, model.index, place);
    const uint64_t mark = mark_of(tiles);
    if (mark == model.mark) return true;
    const RoomCells cells = read_cells(sheet_, tiles);
    for (size_t i = 0; is_expected_ && i < std::min(cells.props.size(), model.props.cells.size()); i++) {
        if (is_thrown(cells.props[i].grows) && is_thrown(model.props.cells[i].grows)) model.props.cells[i].grows = cells.props[i].grows;
    }
    const bool same_doors = std::equal(cells.doorways.begin(), cells.doorways.end(), model.doorways.begin(), model.doorways.end(),
                                       [](const Doorway& one, const Doorway& other) { return one.is_like(other); });
    if (!same_doors || cells.grid.cells != model.grid.cells || cells.grid.matters != model.grid.matters || cells.props != model.props.cells ||
        !std::equal(std::begin(cells.liquids), std::end(cells.liquids), std::begin(model.liquids)) || mark_of_ground(tiles) != model.floors) return false;
    model.mark = mark;
    return true;
}

RoomBuilder& RoomModels::builder_of(int index, const Level::Room& place) {
    for (const std::unique_ptr<RoomBuilder>& builder : builders_) {
        if (builder->model().index == index) return *builder;
    }
    builders_.push_back(std::make_unique<RoomBuilder>(sheet_, pictures_, grit_, level_, graphics_, index, place, leaves_, sight_));
    const auto old = std::find_if(painted_.begin(), painted_.end(), [&](const PaintedGround& one) { return one.index == index && one.floor == level_.floor(); });
    if (old != painted_.end()) {
        builders_.back()->keep(std::move(*old));
        painted_.erase(old);
    }
    return *builders_.back();
}

// A room that is needed at once.
void RoomModels::want(int index) {
    Level::Room place;
    if (index < 0 || find(index) || !level_.find_room(index, place)) return;
    RoomBuilder& builder = builder_of(index, place);
    while (builder.step()) {}
    add(finish(index));
}

std::unique_ptr<RoomModel> RoomModels::finish(int index) {
    const auto at = std::find_if(builders_.begin(), builders_.end(), [&](const std::unique_ptr<RoomBuilder>& builder) { return builder->model().index == index; });
    std::unique_ptr<RoomModel> model = (*at)->take();
    builders_.erase(at);
    return model;
}

void RoomModels::show(std::unique_ptr<RoomModel> model) {
    model->present = 1;
    add(std::move(model));
}

void RoomModels::add(std::unique_ptr<RoomModel> model) {
    model->serial = ++serial_;
    const auto after = [&](const std::unique_ptr<RoomModel>& other) { return other->top > model->top; };
    models_.insert(std::find_if(models_.begin(), models_.end(), after), std::move(model));
    version_++;
}

void RoomModels::drop(size_t place) {
    models_[place]->remove(graphics_);
    models_.erase(models_.begin() + static_cast<ptrdiff_t>(place));
    version_++;
}

void RoomModels::clear() {
    builders_.clear();
    early_.reset();
    is_expected_ = false;
    while (!models_.empty()) drop(models_.size() - 1);
}

void RoomModels::use_leaves(bool leaves) {
    if (leaves != leaves_) clear();
    leaves_ = leaves;
}

int RoomModels::count() const {
    return static_cast<int>(std::count_if(models_.begin(), models_.end(),
                                          [](const std::unique_ptr<RoomModel>& model) { return model->present > 0; }));
}

bool RoomModels::has_lava() const {
    return std::any_of(models_.begin(), models_.end(),
                       [](const std::unique_ptr<RoomModel>& model) { return model->present > 0 && model->lava.right > model->lava.left; });
}

// --- Questions -------------------------------------------------------------------------------------------------------

const RoomModel* RoomModels::find(int index) const {
    const int floor = level_.floor();
    for (const std::unique_ptr<RoomModel>& model : models_) {
        if (model->index == index && model->floor == floor) return model.get();
    }
    return nullptr;
}

const RoomModel* RoomModels::room_at(double x, double y) const {
    for (const std::unique_ptr<RoomModel>& model : models_) {
        if (x >= model->left && y >= model->top && x < model->right && y < model->bottom) return model.get();
    }
    return nullptr;
}

double RoomModels::height_at(double x, double y, bool lower) const {
    const RoomModel* const room = room_at(x, y);
    return room ? room->relief.height_at(x, y, lower) : lower ? kLowerFloor : 0;
}

double RoomModels::ground_at(double x, double y, bool lower) const {
    const RoomModel* const room = room_at(x, y);
    return room ? room->relief.ground_at(x, y, lower) : 0;
}

bool RoomModels::is_ground(const Rectangle& part, bool lower) const {
    const RoomModel* const room = room_at((part.left + part.right) / 2, (part.top + part.bottom) / 2);
    const std::vector<uint8_t>* const mostly = room ? &room->ground[!lower].is_mostly : nullptr;
    if (!mostly || mostly->empty()) return false;
    const auto tile_of = [](float at, int from) { return static_cast<int>(std::floor(at)) / kTile - from; };
    const int left = tile_of(part.left, room->place.column), top = tile_of(part.top, room->place.row), right = tile_of(part.right - 1, room->place.column), bottom = tile_of(part.bottom - 1, room->place.row);
    if (left < 0 || top < 0 || right >= room->place.columns || bottom >= room->place.rows) return false;
    for (int row = top; row <= bottom; row++) {
        for (int column = left; column <= right; column++) {
            if (!(*mostly)[static_cast<size_t>(row * room->place.columns + column)]) return false;
        }
    }
    return true;
}

bool RoomModels::find_place(double x, double y, bool lower, Walls::Place& place) const {
    const RoomModel* const room = room_at(x, y);
    return room && room->relief.find_place(x, y, lower, place);
}

bool RoomModels::find_foot(double x, double y, bool lower, Walls::Place& foot) const {
    const RoomModel* const room = room_at(x, y);
    const Walls* const walls = room ? room->relief.walls_of(lower) : nullptr;
    return walls && walls->find_foot(x, y, foot);
}

bool RoomModels::is_on_stairs(double x, double y) const {
    const RoomModel* const room = room_at(x, y);
    return room && std::any_of(room->relief.stairs.begin(), room->relief.stairs.end(),
                               [&](const Stairs& stairs) { return stairs.has(x - room->left, y - room->top); });
}

double RoomModels::shade_at(double x, double y, bool lower, double across, double down) const {
    return shades_.get(version_, {x, y, across, down, lower}, [&]() { return find_shade(x, y, lower, across, down); });
}

// A few rays from its height on lead towards that light.
double RoomModels::find_shade(double x, double y, bool lower, double across, double down) const {
    const RoomModel* const room = room_at(x, y);
    if (!room) return 0;
    int dark = 0, count = 0;
    for (int from = 2; from <= 17; from += 5) {
        for (const int side : {-3, 3}) {
            count++;
            for (int up = 4; up <= 32; up += 4) {
                const double at_x = x + side - up * across, at_y = y - up * down, high = from + up;
                if (room->relief.rise_at(at_x, at_y, lower) <= high && !room->props.blocks(at_x, at_y, high, lower)) continue;
                dark++;
                break;
            }
        }
    }
    return static_cast<double>(dark) / count;
}

bool RoomModels::find_spot(double x, double y, bool lower, Spot& spot) const {
    const RoomModel* const room = room_at(x, y);
    return room && room->props.find_spot(x, y, lower, spot);
}

bool RoomModels::find_roof(double x, double y, Spot& spot) const {
    const RoomModel* const room = room_at(x, y);
    return room && room->props.find_roof(x, y, spot);
}

bool RoomModels::has_shape(ThingShape shape, double left, double foot, bool lower) const {
    const RoomModel* const room = room_at(left, foot - 1);
    return room && room->props.has_shape(shape, left, foot, lower);
}

const Door* RoomModels::find_way(double x, double y, double& deep) const {
    for (const std::vector<Door>* const ways : {&doors_, &holes_}) {
        for (const Door& door : *ways) {
            deep = door.inside(x, y);
            if (deep > 0) return &door;
        }
    }
    return nullptr;
}

bool RoomModels::find_frame(const Door& door, WallFrame& frame) const {
    // Its corner lies in the outermost tiles of its own room.
    const RoomModel* const room = room_at(door.x + Door::kDeep / 2, door.y + Door::kDeep / 2);
    return room && beyond::find_frame(door, room->relief, frame);
}

const RoomModel* RoomModels::find_hung(const WallPicture& picture, double left, double top, WallFrame& frame) const {
    const Hung& hung = hung_.get(version_, {&picture, left, top}, [&]() {
        const RoomModel* const room = room_at(left + kTile, top + kTile);
        const Walls* const walls = room ? room->relief.walls_of(false) : nullptr;
        WallFrame there;
        const bool found = walls && picture.find_frame(*walls, left, top, there);
        return Hung{found ? room : nullptr, there};
    });
    frame = hung.frame;
    return hung.room;
}

double RoomModels::closed(const RoomModel& room, double x) {
    int all = 0, closed = 0;
    for (int column = kRim; column < room.grid.width - kRim; column++) {
        const double left = room.grid.x + column * kTile;
        if (left + kTile <= x || left >= x + kPictureWidth) continue;
        all++;
        if (room.grid.cell(column, kRim) & kCellWall) closed++;
    }
    return all ? static_cast<double>(closed) / all : 0;
}

uint32_t RoomModels::tile(int map, int column, int row) const {
    if (!maps_[map]) return 0;
    const TileMap& tiles = maps_[map]->map;
    if (column < 0 || row < 0 || column >= tiles.columns() || row >= tiles.rows()) return 0;
    return tiles.tiles()[static_cast<size_t>(row) * static_cast<size_t>(tiles.columns()) + static_cast<size_t>(column)];
}

uint32_t RoomModels::tile_at(int map, double x, double y) const {
    const RoomModel* const room = room_at(x, y);
    if (!room) return 0;
    return tile(map, room->place.column + static_cast<int>((x - room->left) / kTile),
                room->place.row + static_cast<int>((y - room->top) / kTile));
}

bool RoomModels::has_floor(double x, double y) const { return tile_at(RoomTiles::kFloor, x, y) != 0 ||
                                                      tile_at(RoomTiles::kFloorLower, x, y) != 0; }
bool RoomModels::is_low(double x, double y) const { return tile_at(RoomTiles::kFloor, x, y) == 0 &&
                                                   tile_at(RoomTiles::kFloorLower, x, y) != 0; }

Liquid RoomModels::liquid_at(double x, double y) const {
    for (const int map : {RoomTiles::kWalls, RoomTiles::kWaterLower, RoomTiles::kWater}) {
        const Liquid liquid = Sheet::liquid(tile_at(map, x, y));
        if (liquid != Liquid::kNone) return liquid;
    }
    return Liquid::kNone;
}

bool RoomModels::is_covered(double x, double y, bool lower) const {
    for (const int map : {RoomTiles::kHigher, RoomTiles::kHighest, RoomTiles::kCeiling}) {
        if (tile_at(map, x, y)) return true;
    }
    return lower && (tile_at(RoomTiles::kFloor, x, y) || tile_at(RoomTiles::kWalls, x, y));
}

Matter::Kind RoomModels::matter_at(double x, double y, bool lower) const {
    const RoomModel* const room = room_at(x, y);
    if (!room || room->grid.matters.empty()) return Matter::kStone;
    const CellGrid& grid = room->grid;
    const int column = static_cast<int>(std::floor((x - grid.x) / kTile)), row = static_cast<int>(std::floor((y - grid.y) / kTile));
    if (!grid.has(column, row)) return Matter::kStone;
    return static_cast<Matter::Kind>(grid.matters[grid.cells.size() * (lower ? CellGrid::kLower : CellGrid::kUpper) + grid.at(column, row)]);
}

bool RoomModels::is_wall(double x, double y) const {
    const RoomModel* const room = room_at(x, y);
    if (!room || room->grid.cells.empty()) return false;
    const CellGrid& grid = room->grid;
    const int column = static_cast<int>(std::floor((x - grid.x) / kTile)), row = static_cast<int>(std::floor((y - grid.y) / kTile));
    return grid.has(column, row) && (grid.cell(column, row) & (kCellWall | kCellUnder | kCellRoof)) != 0;
}

// --- The tiles of scenery --------------------------------------------------------------------------------------------

int RoomModels::number_of(const TileMapThing& map) const {
    const auto found = std::find(std::begin(maps_), std::end(maps_), &map);
    return found == std::end(maps_) ? -1 : static_cast<int>(found - std::begin(maps_));
}

// What a tile of a map is in its room. nullptr outside of all rooms.
const PropCell* RoomModels::cell_of(int map, int column, int row) const {
    for (const std::unique_ptr<RoomModel>& model : models_) {
        const int across = column - model->place.column, down = row - model->place.row;
        if (across < 0 || down < 0 || across >= model->props.width || down >= model->props.height) continue;
        return &model->props.cell(RoomTiles::plane_of(map), across, down);
    }
    return nullptr;
}

// Of the maps with water and paths only plates belong to scenery.
const PropCell* RoomModels::scenery_of(int map, int column, int row) const {
    const PropCell* const cell = cell_of(map, column, row);
    return cell && (map < RoomTiles::kPropMaps || cell->first == map) ? cell : nullptr;
}

uint32_t RoomModels::choose_first(const void* map, int column, int row, uint32_t tile) {
    const auto& [models, number] = *static_cast<const SharedMap*>(map);
    const PropCell* const cell = models->scenery_of(number, column, row);
    if (!cell || cell->shows_upon(number) || cell->shows_hung(number) || !cell->shows_prop(number)) return 0;
    return number < RoomTiles::kFirstOverhead || cell->is_one_body() ? tile : 0;
}

uint32_t RoomModels::choose_second(const void* map, int column, int row, uint32_t tile) {
    const auto& [models, number] = *static_cast<const SharedMap*>(map);
    const PropCell* const cell = number < RoomTiles::kPropMaps ? models->cell_of(number, column, row) : nullptr;
    if (!cell) return 0;
    if (cell->shows_hung(number)) return tile;
    if (number < RoomTiles::kFirstOverhead) return cell->shows_upon(number) ? tile : 0;
    return cell->shows_prop(number) && !cell->is_one_body() ? tile : 0;
}

uint32_t RoomModels::choose_rest(const void* map, int column, int row, uint32_t tile) {
    const auto& [models, number] = *static_cast<const SharedMap*>(map);
    if (choose_liquid(map, column, row, tile) || Sheet::is_gate_shadow(tile)) return 0;
    const PropCell* const cell = models->cell_of(number, column, row);
    if (cell && cell->shows_hung(number)) return 0;
    if (number >= RoomTiles::kPropMaps) return models->scenery_of(number, column, row) ? 0 : ground_below(tile);
    // Whoever paints the ground has laid it there.
    if (is_part_of_ground(tile)) return 0;
    if (!cell || !(cell->shows_upon(number) || cell->shows_prop(number))) return number == RoomTiles::kWallsLower ? Sheet::cooled(tile) : tile;
    return RoomTiles::use_of(number) == Sheet::kFloor ? models->bare_tile(number, column, row) : 0;
}

// Besides the maps for it, the walls have some: the moat of the castle.
uint32_t RoomModels::choose_liquid(const void* map, int column, int row, uint32_t tile) {
    const auto& [models, number] = *static_cast<const SharedMap*>(map);
    if (number == RoomTiles::kLava) return tile;
    if (number == RoomTiles::kFloorLower) return models->is_over_lava(column, row, tile) ? Sheet::kFullTile : 0;
    return (number == RoomTiles::kWalls || number >= RoomTiles::kWaterLower) && Sheet::liquid(tile) != Liquid::kNone ? tile : 0;
}

uint32_t RoomModels::bare_tile(int map, int column, int row) const {
    return find_bare_floor(sheet_, [&](int far) { return tile(map, column + far, row); });
}

// The broken edge of the lower floor around lava. In the flat picture most of it lies below the walls, whose slopes take more room there.
bool RoomModels::is_over_lava(int column, int row, uint32_t tile) const {
    if (!Sheet::is_broken(tile)) return false;
    for (int i = 0; i < 9; i++) {
        if (this->tile(RoomTiles::kLava, column + i % 3 - 1, row + i / 3 - 1)) return true;
    }
    return false;
}

}  // namespace beyond
