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

// In how many places two lists have something else
template <typename Any>
size_t differences(const std::vector<Any>& one, const std::vector<Any>& other) {
    size_t count = std::max(one.size(), other.size()) - std::min(one.size(), other.size());
    for (size_t i = 0; i < std::min(one.size(), other.size()); i++) count += !(one[i] == other[i]);
    return count;
}
}  // namespace

RoomModels::RoomModels(World& world, Graphics& graphics, const KeptFloor* kept) : graphics_(graphics), level_(world, kept) {
    for (int map = 0; map < RoomTiles::kMaps; map++) shares_[map] = {this, map};
}

// --- The models ------------------------------------------------------------------------------------------------------

void RoomModels::update(double x, double y, Sure sure, int passed) {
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

    const int floor = level_.floor();
    for (size_t i = models_.size(); i-- > 0;) {
        RoomModel& model = *models_[i];
        Level::Room place;
        if (model.floor == floor && level_.find_room(model.index, place)) {
            if (!is_still(model, place, changed)) take_out(i)->remove(graphics_);
            else if (!is_shown(model) && model.present <= 0 && !is_near(model.left, model.top, model.right, model.bottom, 2 * kAhead)) waiting_.push_back(take_out(i));
        } else {
            model.present = 0;
            waiting_.push_back(take_out(i));
        }
    }
    const auto is_wrong = [&](const std::unique_ptr<RoomBuilder>& builder) {
        RoomModel& model = builder->model();
        Level::Room place;
        return model.floor != floor || !level_.find_room(model.index, place) || (builder->has_cells() && (!is_still(model, place, changed) || model.is_old));
    };
    builders_.erase(std::remove_if(builders_.begin(), builders_.end(), is_wrong), builders_.end());
    look_after_one();

    const bool is_first = models_.empty() || is_expected_;
    is_expected_ = false;
    const int here = level_.here(), next = level_.next();
    for (int index = 0; index < level_.rooms(); index++) {
        Level::Room place;
        if (!level_.find_room(index, place)) continue;
        const bool is_seen = index == here || index == next || is_near(place.x, place.y, place.right(), place.bottom(), 0);
        if (!find(index) && (is_seen || is_near(place.x, place.y, place.right(), place.bottom(), kAhead))) fetch(index, place);
        const RoomModel* const model = find(index);
        const bool whole = sure == Sure::kComplete, is_needed = whole ? is_seen : sure == Sure::kPresent && index == here;
        if (is_needed && (!model || (whole && model->is_old))) want(index, place, whole);
    }

    const float much = static_cast<float>(passed), comes = 0.1f * much, goes = 0.07f * much, appears = much / 15;
    for (const std::unique_ptr<RoomModel>& model : models_) {
        // Under the open sky the land goes on from one room into the next, so there none lights up, and none fades away when no more than its
        // cliffs and crowns reach into the picture: a part of the land would be black.
        if (!is_shown(*model)) model->present = model->relief.indoors ? std::max(model->present - goes, 0.0f) : 0;
        else model->present = is_first || !model->relief.indoors ? 1 : std::min(model->present + comes, 1.0f);
        if (sure == Sure::kComplete && model->present > 0) while (paint(*model, 0, false)) {}
        for (GroundModel& ground : model->ground) ground.shown = std::min(ground.shown + appears, 1.0f);
    }
}

// Whether those that wait are still as they were, one of them before every picture.
void RoomModels::look_after_one() {
    for (size_t i = 0; i < waiting_.size(); i++) {
        RoomModel& model = *waiting_[i];
        Level::Room place;
        if (model.looked == changes_ || model.floor != level_.floor()) continue;
        if (level_.find_room(model.index, place) && !is_still(model, place, true)) let_go(model);
        return;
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
    if (is_expected_) return paint_early(*models_.front());
    if (!expected_) expected_ = std::make_unique<Level>(world, &kept, true);
    for (int map = 0; map < RoomTiles::kMaps; map++) maps_[map] = expected_->find_map(map);
    return build_early(*expected_, kSouth);
}

bool RoomModels::expect_here() {
    const int here = level_.here();
    if (RoomModel* const model = ready(here)) return paint_early(*model);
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
    std::unique_ptr<RoomModel> model = std::exchange(early_, nullptr)->take();
    model->serial = ++serial_;
    add(std::move(model));
    is_expected_ = true;
    return true;
}

// And then of its floors
bool RoomModels::paint_early(RoomModel& model) {
    constexpr float kPortion = 500;  // thousandths of a millisecond on a PC
    return paint(model, GroundWork::texels_in(kPortion), false) > 0;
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

// Whether it is still the same room. Most changes of tiles do not change its shape. If some do it is old from now on (RoomModel::is_old), and if there
// are many of them it is another room, on another floor with the same number.
//
// The game throws tufts and pebbles on its first floor with dice. Where the title has built the room already, its own stay: nobody should see one
// come or go.
bool RoomModels::is_still(RoomModel& model, const Level::Room& place, bool changed) {
    constexpr size_t kFew = 8;  // an eighth of its tiles
    const Level::Room& old = model.place;
    const bool is_there = place.x == old.x && place.y == old.y && place.columns == old.columns && place.rows == old.rows;
    if (is_expected_ && is_there) model.place = place;  // the maps of the title are smaller
    if (!(place == model.place) || model.snows != (place.is_outdoors && level_.snows()) || model.evening != (place.is_outdoors && level_.is_last_evening())) return false;
    if (!changed) return true;
    model.looked = changes_;
    const RoomTiles tiles = RoomBuilder::tiles_of(level_, model.index, place);
    const uint64_t mark = mark_of(tiles);
    const bool was_old = std::exchange(model.is_old, false);
    if (mark == model.mark) return true;
    const RoomCells cells = read_cells(sheet_, tiles);
    for (size_t i = 0; is_expected_ && i < std::min(cells.props.size(), model.props.cells.size()); i++) {
        if (is_thrown(cells.props[i].grows) && is_thrown(model.props.cells[i].grows)) model.props.cells[i].grows = cells.props[i].grows;
    }
    const bool same_doors = std::equal(cells.doorways.begin(), cells.doorways.end(), model.doorways.begin(), model.doorways.end(),
                                       [](const Doorway& one, const Doorway& other) { return one.is_like(other); });
    const size_t others = differences(cells.grid.cells, model.grid.cells) + differences(cells.grid.matters, model.grid.matters) + differences(cells.props, model.props.cells);
    model.is_old = !same_doors || others > 0 || !std::equal(std::begin(cells.liquids), std::end(cells.liquids), std::begin(model.liquids)) || mark_of_ground(tiles) != model.floors;
    if (!model.is_old) model.mark = mark;
    if (model.is_old != was_old) olds_++;
    return others * kFew <= cells.grid.cells.size();
}

RoomBuilder& RoomModels::builder_of(int index, const Level::Room& place) {
    for (const std::unique_ptr<RoomBuilder>& builder : builders_) {
        if (builder->model().index == index) return *builder;
    }
    builders_.push_back(std::make_unique<RoomBuilder>(sheet_, pictures_, grit_, level_, graphics_, index, place, leaves_, sight_));
    return *builders_.back();
}

// A room that is needed at once, at least its shape.
void RoomModels::want(int index, const Level::Room& place, bool whole) {
    RoomBuilder& builder = builder_of(index, place);
    while ((whole || !builder.has_shape()) && builder.step(ready(index))) {}
    put(finish(index));
}

// Takes one that waits to those in the picture and beside it, if there is one and it still is that room.
void RoomModels::fetch(int index, const Level::Room& place) {
    const auto at = std::find_if(waiting_.begin(), waiting_.end(), [&](const std::unique_ptr<RoomModel>& model) { return model->index == index && model->floor == level_.floor(); });
    if (at == waiting_.end()) return;
    std::unique_ptr<RoomModel> model = std::move(*at);
    waiting_.erase(at);
    if (is_still(*model, place, true)) add(std::move(model));
    else model->remove(graphics_);
}

// The one that is there until now goes. The new one takes over how much of it is to be seen, so that it does not light up again.
std::unique_ptr<RoomModel> RoomModels::finish(int index) {
    const auto at = std::find_if(builders_.begin(), builders_.end(), [&](const std::unique_ptr<RoomBuilder>& builder) { return builder->model().index == index; });
    RoomModel* const old = ready(index);
    std::unique_ptr<RoomModel> model = (*at)->take(old);
    builders_.erase(at);
    model->looked = changes_;
    model->serial = ++serial_;
    if (!old) return model;
    model->present = old->present;
    const auto is_it = [&](const std::unique_ptr<RoomModel>& one) { return one.get() == old; };
    const auto shown = std::find_if(models_.begin(), models_.end(), is_it);
    if (shown == models_.end()) let_go(*old);
    else take_out(static_cast<size_t>(shown - models_.begin()))->remove(graphics_);
    return model;
}

// To those in the picture and beside it, or to those that wait
void RoomModels::put(std::unique_ptr<RoomModel> model) {
    if (is_shown(*model) || is_near(model->left, model->top, model->right, model->bottom, kAhead)) add(std::move(model));
    else waiting_.push_back(std::move(model));
}

void RoomModels::show(std::unique_ptr<RoomModel> model) {
    model->present = 1;
    model->serial = ++serial_;
    add(std::move(model));
}

void RoomModels::add(std::unique_ptr<RoomModel> model) {
    const auto after = [&](const std::unique_ptr<RoomModel>& other) { return other->top > model->top; };
    models_.insert(std::find_if(models_.begin(), models_.end(), after), std::move(model));
    version_++;
}

std::unique_ptr<RoomModel> RoomModels::take_out(size_t place) {
    std::unique_ptr<RoomModel> model = std::move(models_[place]);
    models_.erase(models_.begin() + static_cast<ptrdiff_t>(place));
    version_++;
    return model;
}

void RoomModels::clear() {
    builders_.clear();
    early_.reset();
    is_expected_ = false;
    while (!models_.empty()) waiting_.push_back(take_out(models_.size() - 1));
    for (const std::unique_ptr<RoomModel>& model : waiting_) model->remove(graphics_);
    waiting_.clear();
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

// --- Rooms that get ready --------------------------------------------------------------------------------------------

bool RoomModels::is_in_picture(int index) const {
    const RoomModel* const model = find(index);
    if (model) return is_shown(*model);
    Level::Room place;
    return index == level_.here() || index == level_.next() || (level_.find_room(index, place) && is_near(place.x, place.y, place.right(), place.bottom(), 0));
}

RoomModel* RoomModels::ready(int index) const {
    const int floor = level_.floor();
    for (const auto* const models : {&models_, &waiting_}) {
        for (const std::unique_ptr<RoomModel>& model : *models) {
            if (model->index == index && model->floor == floor) return model.get();
        }
    }
    return nullptr;
}

float RoomModels::building_takes(int index) {
    Level::Room place;
    return level_.find_room(index, place) ? builder_of(index, place).takes() : 0;
}

void RoomModels::build(int index) {
    Level::Room place;
    if (!level_.find_room(index, place)) return;
    RoomBuilder& builder = builder_of(index, place);
    builder.step(ready(index));
    if (builder.has_shape()) put(finish(index));
}

void RoomModels::begin_with(int index, const Rectangle& seen) {
    const RoomModel* const model = ready(index);
    if (model && model->work) model->work->begin_with(static_cast<int>(std::floor(seen.top - model->top)), static_cast<int>(std::ceil(seen.bottom - model->top)));
}

int RoomModels::paint(int index, int texels, bool softly) {
    RoomModel* const model = ready(index);
    return model ? paint(*model, texels, softly) : 0;
}

int RoomModels::paint(RoomModel& model, int texels, bool softly) {
    const int took = model.work ? model.work->step(model.ground, texels, softly) : 0;
    if (!took) model.work.reset();
    return took;
}

void RoomModels::let_go(const RoomModel& room) {
    const auto at = std::find_if(waiting_.begin(), waiting_.end(), [&](const std::unique_ptr<RoomModel>& one) { return one.get() == &room; });
    if (at == waiting_.end()) return;
    (*at)->remove(graphics_);
    waiting_.erase(at);
}

void RoomModels::give_up(const std::vector<int>& but) {
    const auto is_other = [&](const std::unique_ptr<RoomBuilder>& builder) { return std::find(but.begin(), but.end(), builder->model().index) == but.end(); };
    builders_.erase(std::remove_if(builders_.begin(), builders_.end(), is_other), builders_.end());
}

bool RoomModels::has(int floor, int index) const {
    const auto is_it = [&](const std::unique_ptr<RoomModel>& model) { return model->floor == floor && model->index == index; };
    return std::any_of(models_.begin(), models_.end(), is_it) || std::any_of(waiting_.begin(), waiting_.end(), is_it);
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

bool RoomModels::is_dark(double x, double y) const {
    const RoomModel* const room = room_at(x, y);
    return room && room->props.is_dark(x, y);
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

bool RoomModels::hides(const Rectangle& part, float depth) const {
    if (pictures_.empty()) return false;
    const auto is_hidden = [&](double x, double y) {
        const RoomModel* const room = room_at(x, y);
        const int across = room ? static_cast<int>(x - room->left) : 0, down = room ? static_cast<int>(y - room->top) : 0;
        for (int map = RoomTiles::kFloor; room && map < RoomTiles::kWaterLower; map++) {
            if (!maps_[map] || !maps_[map]->layer || maps_[map]->layer->depth >= depth) continue;
            if (pictures_.has(tile(map, room->place.column + across / kTile, room->place.row + down / kTile), across % kTile, down % kTile)) return true;
        }
        return false;
    };
    for (double y = part.top + 0.5; y < part.bottom; y++) {
        for (double x = part.left + 0.5; x < part.right; x++) {
            if (!is_hidden(x, y)) return false;
        }
    }
    return part.right > part.left && part.bottom > part.top;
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
    if (RoomTiles::is_second(number, tile, [rooms = models, column, row](int other) { return rooms->tile(other, column, row); })) return 0;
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
