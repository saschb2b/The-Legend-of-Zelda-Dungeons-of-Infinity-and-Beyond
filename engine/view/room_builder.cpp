#include "view/room_builder.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "view/atlas.h"
#include "view/crests.h"
#include "view/flora.h"
#include "view/ground_rain.h"
#include "view/ground_snow.h"
#include "view/hall.h"
#include "view/houses.h"
#include "view/kept_floor.h"
#include "view/rampart.h"
#include "view/surroundings.h"
#include "view/uplands.h"
#include "view/valley.h"
#include "view/wall_beams.h"
#include "view/water.h"

namespace beyond {

namespace {

// Only those that one sees: a secret one must not be told from what grows before it.
std::vector<Door> doors_of(const std::vector<Doorway>& doorways) {
    std::vector<Door> doors;
    for (const Doorway& doorway : doorways) doors.push_back(doorway.door);
    return doors;
}

}  // namespace

void RoomModel::remove(Graphics& graphics) const {
    for (const int mesh : {relief_mesh, props_mesh, meadow_mesh, storey.mesh}) {
        if (mesh) graphics.remove_block(mesh);
    }
    for (const int texture : {stones, rampart, pools[0].texture, pools[1].texture}) {
        if (texture) graphics.remove_texture(texture);
    }
    for (const GroundModel& one : ground) one.remove(graphics);
}

// The picture and the skin of a floor are here and there.
size_t RoomModel::bytes() const {
    size_t bytes = corners * sizeof(Corner) + stone_picture.rgba.size() * 2 + stone_skin.rgba.size() + heights.lower.bytes() + heights.upper.bytes();
    for (const GroundModel& one : ground) bytes += 2 * (one.picture.rgba.size() + one.skin.rgba.size() + one.skin.small.size() * sizeof(uint16_t));
    for (const Pools& one : pools) bytes += static_cast<size_t>((one.place.right - one.place.left) * (one.place.bottom - one.place.top)) * 4;
    return bytes;
}

Rectangle RoomModel::with_land(bool of_title) const {
    const bool has_land = of_title || (floor == 0 && land != TiltedCamera::Sides()), is_last = of_title || place.bottom() >= KeptFloor::kBottom;
    const float beyond = has_land ? kRim * kTile : 0;
    return {static_cast<float>(left) - beyond, static_cast<float>(top), static_cast<float>(right) + beyond, static_cast<float>(has_land && is_last ? Valley::kSouth : bottom)};
}

namespace {
// So much of the floor is seen in a window that shows so much more than the game's picture.
TiltedCamera::Sides floor_beside(const TiltedCamera::Sides& more) {
    Atlas atlas;
    atlas.show_beside(more);
    return atlas.beyond;
}
}  // namespace

RoomBuilder::RoomBuilder(const Sheet& sheet, const TilePictures& pictures, const Grit& grit, const Level& level, Graphics& graphics, int index, const Level::Room& place, bool leaves,
                         const PlantSight& sight, const TiltedCamera::Sides& beside)
    : sheet_(sheet), pictures_(pictures), grit_(grit), level_(level), graphics_(graphics), leaves_(leaves), sight_(sight), is_seen_beside_(beside != TiltedCamera::Sides()), model_(std::make_unique<RoomModel>()) {
    model_->index = index;
    model_->floor = level.floor();
    model_->place = place;
    model_->left = place.x;
    model_->top = place.y;
    model_->right = place.right();
    model_->bottom = place.bottom();
    model_->snows = place.is_outdoors && level.snows();
    model_->evening = place.is_outdoors && level.is_last_evening();
    if (level.floor() == 0 || place.is_outdoors) model_->land = beside;
    if (level.is_kept()) around_ = std::make_unique<Surroundings>(sight);
    else if (level.floor() == 0 && is_seen_beside_) around_ = std::make_unique<Surroundings>(sight, place.y < KeptFloor::kTop + 1 ? Surroundings::kNorth : Surroundings::kSouth, floor_beside(beside));
    else if (place.is_outdoors && is_seen_beside_) uplands_ = std::make_unique<Uplands>(level.open_rooms(), place, level.falls(), beside);
    if (uplands_) model_->uplands = uplands_->reach();
}

RoomBuilder::~RoomBuilder() {
    // It was given up on the way.
    if (model_) model_->remove(graphics_);
}

bool RoomBuilder::step(const RoomModel* old) {
    RoomModel& model = *model_;
    switch (stage_) {
        case kRead:
            read_tiles();
            stage_ = kLowerGround;
            return true;
        case kLowerGround:
        case kUpperGround:
            if (read_floor(stage_ == kUpperGround, old)) return true;
            stage_ = stage_ == kUpperGround ? kUpperForm : kLowerForm;
            return true;
        case kLowerForm:
        case kUpperForm: {
            const bool upper = stage_ == kUpperForm;
            GroundModel& ground = model.ground[upper];
            if (model.work && model.work->find_form(upper, ground)) return true;
            if (!ground.is_mostly.empty()) relief_->set_ground(upper, ground.is_mostly, ground.form, leaves_);
            if (upper) cells_ = {};
            stage_ = upper ? kPools : kUpperGround;
            return true;
        }
        case kPools:
            if (paint_pools()) return true;
            stage_ = kStones;
            return true;
        case kStones:
            paint_stones();
            stage_ = kRelief;
            return true;
        case kRelief:
            if (relief_->step()) return true;
            model.relief = relief_->take();
            relief_.reset();
            if (around_) around_->add_land(model.relief);
            if (uplands_) uplands_->add_land(model.relief);
            model.is_house = model.place.is_house && model.relief.indoors;
            model.hall = model.relief.walls ? Hall::of(model.floor, model.place.is_outdoors, model.is_house) : nullptr;
            find_door();
            if (model.relief.meadow && model.relief.walls) grass_ = find_grass(*model.relief.walls, level_.falls());
            if (!grass_.empty() && is_crag(model.relief.wall_kind)) {
                const Level::Room& place = model.place;
                Crest(grass_, {static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(place.right()), static_cast<float>(place.bottom())}).add_to(model.relief);
            }
            props_ = std::make_unique<PropBuilder>(model.props, leaves_, sight_);
            if (around_ && around_->is_south()) props_->show_feet();
            stage_ = kAtWalls;
            return true;
        case kAtWalls: {
            if (add_to_walls()) return true;
            const RoomTiles tiles = tiles_of(level_, model.index, model.place);
            const bool has_own = model.hall && model.hall->windows != RoomWindow::kNone;
            model.windows = find_windows(tiles, model.relief, hangings_, has_own ? model.hall->windows : windows_on(model.floor, model.is_house), dice_of(tiles));
            for (const bool upper : {false, true}) let_in_rain(upper);
            stage_ = kScenery;
            return true;
        }
        case kScenery:
            if (props_->step()) return true;
            if (around_ && around_->step(*props_, model.props)) return true;
            if (uplands_ && uplands_->step(*props_)) return true;
            uplands_.reset();
            model.fires = find_fires(model.props);
            light_by_lava(model.lava, model.fires);
            light_by_windows(model.props, model.fires);
            light_stalls(level_.stalls(), model.grid, model.fires);
            lay_ponds();
            meadow_ = std::make_unique<MeadowBuilder>(model.grid, model.props, grass_, model.is_house ? Flora::Wayside() : flora_of(model.floor).wayside, level_.hung(), doors_of(model.doorways),
                                                      around_ ? around_->further() : 0, level_.is_kept());
            stage_ = kMeadow;
            return true;
        case kMeadow:
            if (meadow_->step()) return true;
            if (around_) around_->add_meadow(meadow_->planter(), leaves_);
            around_.reset();
            model.meadow = meadow_->take();
            meadow_.reset();
            stage_ = kOrder;
            return true;
        case kOrder:
            props_->finish(leaves_ ? Meadow() : model.meadow);
            if (!leaves_) model.meadow = {};
            props_.reset();
            stage_ = kReliefMesh;
            return true;
        case kReliefMesh:
            model.heights.begin(model.relief, model.grid, {static_cast<float>(model.left), static_cast<float>(model.top), static_cast<float>(model.right), static_cast<float>(model.bottom)});
            model.shown = {model.place.columns, model.place.rows, model.left, model.top};
            model.shown.add(model.relief);
            model.relief_mesh = send(model.relief.corners);
            stage_ = kSceneryMesh;
            return true;
        case kSceneryMesh:
            model.heights.add(model.props);
            model.shown.add(model.props);
            model.props_mesh = send(model.props.corners);
            if (model.hall) storey_ = std::make_unique<StoreyBuilder>(site_of_storey(), *model.hall);
            stage_ = kStorey;
            return true;
        case kStorey:
            if (storey_ && storey_->step()) return true;
            if (storey_) model.storey = storey_->take();
            storey_.reset();
            if (model.storey.quads) model.storey.mesh = send(model.storey.corners);
            stage_ = kMeadowMesh;
            return true;
        case kMeadowMesh:
            if (!model.meadow.corners.empty()) model.meadow_mesh = send(model.meadow.corners);
            stage_ = kFloors;
            return true;
        case kFloors:
            if (model.work && model.work->step(model.ground)) return true;
            model.work.reset();
            stage_ = kDone;
            return true;
        case kDone: break;
    }
    return false;
}

// For a room with this many tiles, which is as large as a picture. Longer ones take longer.
float RoomBuilder::takes() const {
    constexpr float kTiles = 1024;
    constexpr float kStages[] = {300, 60, 120, 60, 120, 0, 300, 80, 80, 80, 50, 80, 80, 80, 0, 20, 400, 0};
    if (stage_ == kPools) return FreePools::kTakes;
    if (stage_ == kStorey) return storey_ ? StoreyBuilder::kTakes : 0;
    return kStages[stage_] * static_cast<float>(model_->place.columns * model_->place.rows) / kTiles;
}

// A part of what says how deep the liquids are that lie free. False when that is known of both floors.
bool RoomBuilder::paint_pools() {
    RoomModel& model = *model_;
    if (pools_ && pools_->step()) return true;
    if (pools_) {
        const FreePools::Part& part = pools_->part();
        const float left = static_cast<float>(model.left) + static_cast<float>(part.left), top = static_cast<float>(model.top) + static_cast<float>(part.top);
        if (part.width) model.pools[pools_on_] = {graphics_.add_texture(pools_->take()), {left, top, left + static_cast<float>(part.width), top + static_cast<float>(part.height)}};
        pools_.reset();
        pools_on_++;
    }
    while (pools_on_ < 2 && model.liquids[pools_on_] == Liquid::kNone) pools_on_++;
    if (pools_on_ == 2) return false;
    FreePools::Part part = FreePools::read(sheet_, pictures_, tiles_of(level_, model.index, model.place), pools_on_ == 1);
    const Liquid liquid = model.liquids[pools_on_];
    part.seed = model.floor * 100 + model.index;
    part.is_thick = liquid == Liquid::kRed;
    part.stones = look_of(liquid, model.floor, model.place.is_outdoors).stones;
    pools_ = std::make_unique<FreePools>(std::move(part));
    return true;
}

// The graphics processor has them from now on.
int RoomBuilder::send(std::vector<Corner>& corners) {
    const int mesh = graphics_.add_mesh(corners.data(), corners.size() / 4);
    model_->corners += corners.size();
    std::vector<Corner>().swap(corners);
    return mesh;
}

// What hangs on walls, what grows out of them, then the pillars before them and the frames of doors, one after the other. False if nothing was
// left.
bool RoomBuilder::add_to_walls() {
    RoomModel& model = *model_;
    size_t at = at_walls_++;
    if (at < hangings_.size()) {
        add_hanging(*props_, hangings_[at], model.relief, model.left, model.top);
        return true;
    }
    at -= hangings_.size();
    if (at-- == 0) {
        add_rock_crystals(*props_, crystals_, model.relief, model.left, model.top);
        add_trophies(*props_, trophies_, model.relief, model.left, model.top);
        return true;
    }
    if (at < pilasters_.size()) {
        add_pilaster(*props_, pilasters_[at], model.relief, model.left, model.top, model.hall ? model.hall->carries : 1);
        return true;
    }
    at -= pilasters_.size();
    if (at >= model.doorways.size()) return false;
    add_doorway(*props_, model.doorways[at], model.relief);
    return true;
}

RoomTiles RoomBuilder::tiles_of(const Level& level, int index, const Level::Room& place) {
    RoomTiles tiles;
    for (int map = 0; map < RoomTiles::kMaps; map++) {
        const TileMapThing* const from = level.find_map(map);
        if (from) tiles.maps[map] = {from->map.tiles().data(), from->map.columns(), from->map.rows()};
    }
    tiles.column = place.column;
    tiles.row = place.row;
    tiles.columns = place.columns;
    tiles.rows = place.rows;
    tiles.x = place.x;
    tiles.y = place.y;
    tiles.is_outdoors = place.is_outdoors;
    tiles.has_bed = look_of(Liquid::kBlue, level.floor(), place.is_outdoors).has_bed();
    tiles.doors = level.all_doors();
    tiles.falls = level.falls();
    tiles.curtains = level.curtains();
    tiles.hung = level.hung();
    tiles.chests = level.chests();
    for (int other = 0; place.is_outdoors && other < level.rooms(); other++) {
        Level::Room room;
        if (other == index || !level.find_room(other, room) || room.is_outdoors) continue;
        tiles.rooms.push_back({static_cast<float>(room.x), static_cast<float>(room.y), static_cast<float>(room.right()),
                               static_cast<float>(room.bottom())});
    }
    return tiles;
}

void RoomBuilder::read_tiles() {
    const RoomTiles tiles = tiles_of(level_, model_->index, model_->place);
    cells_ = read_cells(sheet_, tiles);
    model_->mark = mark_of(tiles);
    model_->floors = mark_of_ground(tiles);
    model_->grid = cells_.grid;
    model_->grid.is_seen_beside = is_seen_beside_;
    find_roof(tiles);
    hangings_ = std::move(cells_.hangings);
    crystals_ = std::move(cells_.crystals);
    trophies_ = std::move(cells_.trophies);
    pilasters_ = std::move(cells_.pilasters);
    model_->doorways = cells_.doorways;
    std::copy(std::begin(cells_.liquids), std::end(cells_.liquids), std::begin(model_->liquids));
    model_->lava = cells_.lava;
    Props& props = model_->props;
    props.width = model_->place.columns;
    props.height = model_->place.rows;
    props.x = model_->place.x;
    props.y = model_->place.y;
    props.cells = cells_.props;
    props.snows = model_->snows;
    props.evening = model_->evening;
    for (const bool right : {false, true}) props.adjoins[right] = adjoins(right);
    props.seen_beside = is_seen_beside_;
    relief_ = std::make_unique<ReliefBuilder>(model_->grid, level_.stairs_of(model_->index), model_->place.is_outdoors);
    const Hall* const hall = Hall::of(model_->floor, model_->place.is_outdoors, model_->place.is_house);
    if (hall && hall->surround) relief_->stand_in_stone();
}

// Whether the next room of the village lies all along that side
bool RoomBuilder::adjoins(bool right) const {
    const Level::Room& own = model_->place;
    if (!own.is_outdoors) return false;
    for (int index = 0; index < level_.rooms(); index++) {
        Level::Room other;
        if (!level_.find_room(index, other) || !other.is_outdoors || other.y > own.y || other.bottom() < own.bottom()) continue;
        if (right ? other.x == own.right() : other.right() == own.x) return true;
    }
    return false;
}

// A part of one of the floors. False when all of it is read.
bool RoomBuilder::read_floor(bool upper, const RoomModel* old) {
    if (!reader_) reader_ = std::make_unique<GroundReader>(sheet_, pictures_, cells_, upper, model_->floor * 64 + model_->index);
    if (reader_->step(tiles_of(level_, model_->index, model_->place))) return true;
    GroundPlan ground = reader_->take();
    reader_.reset();
    if (!ground.empty()) find_ground(upper, std::move(ground), old);
    return false;
}

// A floor that carries light has a film of rain below each window.
void RoomBuilder::let_in_rain(bool upper) {
    RoomModel& model = *model_;
    const GroundPlan* const plan = model.work ? model.work->plan(upper) : nullptr;
    if (!plan || plan->carries.rain <= 0) return;
    std::vector<GroundPlan::Drip> drips;
    for (const RoomWindow& window : model.windows.all) {
        if (window.is_above() || window.lower == upper) continue;
        drips.push_back(drip_below(*plan, static_cast<float>(window.middle.x - model.left), static_cast<float>(window.middle.y - model.top), static_cast<float>(window.out.x),
                                   static_cast<float>(window.out.y), shape_of(window.style).half));
        if (drips.back().wide <= 0) drips.pop_back();
    }
    model.work->let_in(upper, std::move(drips));
}

void RoomBuilder::find_ground(bool upper, GroundPlan ground, const RoomModel* old) {
    GroundModel& model = model_->ground[upper];
    if (model_->place.is_outdoors && is_seen_beside_) ground.goes_on = true;
    if (model_->snows) {
        ground.snow = find_snow(ground, find_houses(model_->props), level_.stalls(), model_->left, model_->top);
        ground.keeps = std::max(ground.keeps, GroundSnow::kKeeps);
    }
    model.is_whole = ground.bare;
    model.is_mostly = ground.most;
    model.keeps = ground.keeps;
    model.carries = ground.carries;
    lay_tiles(model);
    // This is the one place that decides whether what was painted before, or is being painted, is still right. Where a wall has been opened one sees more
    // than before.
    const GroundModel* const before = old && old->floors == model_->floors && old->snows == model_->snows ? &old->ground[upper] : nullptr;
    if (before && (before->paint || (old->work && old->work->plan(upper))) && ground.hides(before->hidden)) {
        model.hidden = before->hidden;
        model.form = before->form;
        return;
    }
    model.hidden = ground.hidden;
    if (!model_->work) model_->work = std::make_unique<GroundWork>(graphics_, grit_, leaves_);
    model_->work->add(upper, std::move(ground));
}

std::unique_ptr<RoomModel> RoomBuilder::take(RoomModel* old) {
    for (const bool upper : {false, true}) {
        GroundModel& ground = model_->ground[upper];
        if (!old || ground.is_mostly.empty() || ground.paint) continue;
        const GroundPlan* const plan = model_->work ? model_->work->plan(upper) : nullptr;
        if (!plan && old->work && old->work->plan(upper)) {
            // It goes on with what is being painted.
            if (!model_->work) model_->work = std::make_unique<GroundWork>(graphics_, grit_, leaves_);
            model_->work->take(upper, *old->work);
        }
        const Pixels& before = old->ground[upper].picture;
        const bool is_begun = model_->work && model_->work->shows_part(upper), is_done = before.width == model_->place.columns * kTile && before.height == model_->place.rows * kTile;
        if (!is_begun && !is_done) continue;
        ground.take(old->ground[upper]);
        // Where it is not right any more, it is good enough until there is something new.
        if (plan) ground.leave_out(graphics_, *plan);
    }
    return std::move(model_);
}

// The tiles that show nothing else as one block, a long quad for all that lie side by side.
void RoomBuilder::lay_tiles(GroundModel& model) {
    if (model.tiles) graphics_.remove_block(std::exchange(model.tiles, 0));
    const int columns = model_->place.columns, rows = model_->place.rows;
    const float left = static_cast<float>(model_->left), top = static_cast<float>(model_->top), across = 1.0f / static_cast<float>(columns), down = 1.0f / static_cast<float>(rows);
    std::vector<Vertex> corners;
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) {
            const int first = column;
            while (column < columns && model.is_whole[static_cast<size_t>(row * columns + column)]) column++;
            if (column == first) continue;
            const float u = static_cast<float>(first) * across, v = static_cast<float>(row) * down, right = static_cast<float>(column) * across, below = static_cast<float>(row + 1) * down;
            const float x = left + static_cast<float>(first * kTile), y = top + static_cast<float>(row * kTile), wide = static_cast<float>((column - first) * kTile);
            corners.push_back({x, y, 0xffffffff, u, v});
            corners.push_back({x + wide, y, 0xffffffff, right, v});
            corners.push_back({x + wide, y + kTile, 0xffffffff, right, below});
            corners.push_back({x, y + kTile, 0xffffffff, u, below});
        }
    }
    if (!corners.empty()) {
        model.tiles = graphics_.add_block();
        graphics_.fill_block(model.tiles, corners.data(), static_cast<int>(corners.size() / 4));
    }
}

// What rises over the walls of a hall stands over what is at them.
StoreySite RoomBuilder::site_of_storey() const {
    const RoomModel& model = *model_;
    using Mark = UpperStorey::Mark;
    std::vector<Mark> marks;
    const auto mark = [&](WallFrame::Side side, double x, double y, Mark::What what) {
        const bool north = side == WallFrame::kNorth;
        marks.push_back({side, north ? x : y, north ? y : x, what});
    };
    for (const RoomWindow& window : model.windows.all) mark(window.side, window.middle.x, window.middle.y, RoomWindow::is_tall(window.style) ? Mark::kWindow : Mark::kOpening);
    for (const Doorway& doorway : model.doorways) {
        if (!doorway.on_wall) continue;
        const WallFrame::Place at = doorway.frame.at(doorway.frame.wide() / 2, doorway.frame.tall() / 2, 0);
        mark(doorway.frame.side(), at.x, at.y, Mark::kOpening);
    }
    for (const Pilaster& pilaster : pilasters_) {
        if (pilaster.lower) continue;
        mark(pilaster.side, model.left + (pilaster.column + pilaster.columns() / 2.0) * kTile, model.top + (pilaster.row + pilaster.rows() / 2.0) * kTile, Mark::kPillar);
    }
    for (const Level::WallLamp& lamp : level_.wall_lamps()) {
        if (lamp.x >= model.left && lamp.x < model.right && lamp.y >= model.top && lamp.y < model.bottom) mark(lamp.side, lamp.x, lamp.y, Mark::kLamp);
    }
    StoreySite site(*model.relief.walls, std::move(marks), model.relief.wall_kind);
    site.fine = leaves_;
    site.is_dark = level_.is_dark(model.index);
    site.dice = dice_of(tiles_of(level_, model.index, model.place));
    return site;
}

// The first gap in the walls near the southern edge. A wide one is no door.
void RoomBuilder::find_door() {
    constexpr int kDeepest = 7, kWidest = 8;
    RoomModel& model = *model_;
    const CellGrid& grid = model.grid;
    const int last = grid.height - kRim - 1;
    for (int row = last; row > std::max(last - kDeepest, 0); row--) {
        int first = -1, end = -1;
        for (int column = kRim; column < grid.width - kRim; column++) {
            if (grid.cell(column, row) & kCellWall) continue;
            if (first < 0) first = column;
            end = column;
        }
        if (first < 0) continue;
        model.has_door = end - first < kWidest;
        model.door_x = grid.x + (first + end + 1) * kTile / 2.0;
        model.door_y = grid.y + (row - 1.0) * kTile;
        return;
    }
}

void RoomBuilder::find_roof(const RoomTiles& tiles) {
    constexpr int kKindsTop = 4, kKindRows = 6;  // of the sheet
    const CellGrid& grid = model_->grid;
    for (int row = 0; row < model_->place.rows; row++) {
        for (int column = 0; column < model_->place.columns; column++) {
            if (!(grid.cell(column + kRim, row + kRim) & kCellRoof)) continue;
            model_->roof_column = column;
            model_->roof_row = row;
            const int line = static_cast<int>(tiles.at(RoomTiles::kCeiling, column, row) & kTileNumber) / Sheet::kColumns - kKindsTop;
            if (!tiles.is_outdoors && line >= 0) kind_ = line / kKindRows;
            return;
        }
    }
}

// Nothing grows in them. The relief needs no shore there, so it was built without them.
void RoomBuilder::lay_ponds() {
    CellGrid& grid = model_->grid;
    for (const Rectangle& pond : level_.ponds()) {
        for (int row = kRim; row < grid.height - kRim; row++) {
            for (int column = kRim; column < grid.width - kRim; column++) {
                const double x = grid.x + (column + 0.5) * kTile, y = grid.y + (row + 0.5) * kTile;
                if (x > pond.left && x < pond.right && y > pond.top && y < pond.bottom) grid.cell(column, row) |= kCellWater;
            }
        }
    }
}

void RoomBuilder::paint_stones() {
    model_->stone_picture = paint_wall_stones(kind_, model_->floor * 64 + model_->index);
    if (model_->grid.beam && model_->stone_picture.width > 0) paint_beam(pictures_, model_->grid.beam, model_->stone_picture);
    if (model_->stone_picture.width > 0) model_->stones = graphics_.add_texture(model_->stone_picture);
    if (Rampart::is_there(model_->props)) model_->rampart = graphics_.add_texture(paint_rampart());
}

}  // namespace beyond
