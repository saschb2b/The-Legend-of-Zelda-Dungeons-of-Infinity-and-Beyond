#include "view/room_builder.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

#include "view/flora.h"
#include "view/kept_floor.h"
#include "view/rampart.h"
#include "view/skin_texture.h"
#include "view/surroundings.h"
#include "view/valley.h"

namespace beyond {

void GroundModel::remove(Graphics& graphics) const {
    for (const int one : {paint, texture}) {
        if (one) graphics.remove_texture(one);
    }
    if (tiles) graphics.remove_block(tiles);
}

void RoomModel::remove(Graphics& graphics) const {
    for (const int mesh : {relief_mesh, props_mesh, meadow_mesh}) {
        if (mesh) graphics.remove_block(mesh);
    }
    for (const int texture : {stones, rampart}) {
        if (texture) graphics.remove_texture(texture);
    }
    for (const GroundModel& one : ground) one.remove(graphics);
}

RoomBuilder::RoomBuilder(const Sheet& sheet, const TilePictures& pictures, const Grit& grit, const Level& level, Graphics& graphics, int index, const Level::Room& place, bool leaves,
                         const PlantSight& sight)
    : sheet_(sheet), pictures_(pictures), grit_(grit), level_(level), graphics_(graphics), leaves_(leaves), sight_(sight), model_(std::make_unique<RoomModel>()) {
    model_->index = index;
    model_->floor = level.floor();
    model_->place = place;
    model_->left = place.x;
    model_->top = place.y;
    model_->right = place.right();
    model_->bottom = place.bottom();
}

RoomBuilder::~RoomBuilder() {
    // It was given up on the way.
    if (model_) model_->remove(graphics_);
    for (const GroundModel& one : painted_.ground) one.remove(graphics_);
}

bool RoomBuilder::step() {
    RoomModel& model = *model_;
    switch (stage_) {
        case kRead:
            read_tiles();
            stage_ = kLowerGround;
            return true;
        case kLowerGround:
            find_ground(false);
            stage_ = kUpperGround;
            return true;
        case kUpperGround:
            find_ground(true);
            cells_ = {};
            stage_ = kGround;
            return true;
        case kGround:
            if (!paint_ground()) stage_ = kStones;
            return true;
        case kStones:
            paint_stones();
            stage_ = kRelief;
            return true;
        case kRelief:
            if (relief_->step()) return true;
            model.relief = relief_->take();
            relief_.reset();
            if (level_.is_kept()) Surroundings::add_land(model.relief);
            model.is_house = model.place.is_house && model.relief.indoors;
            find_door();
            if (model.relief.meadow && model.relief.walls) grass_ = find_grass(*model.relief.walls, level_.falls());
            props_ = std::make_unique<PropBuilder>(model.props, leaves_, sight_);
            stage_ = kAtWalls;
            return true;
        case kAtWalls: {
            if (add_to_walls()) return true;
            const RoomTiles tiles = tiles_of(level_, model.index, model.place);
            model.windows = find_windows(tiles, model.relief, hangings_, windows_on(model.floor, model.is_house), dice_of(tiles));
            stage_ = kScenery;
            return true;
        }
        case kScenery:
            if (props_->step()) return true;
            if (level_.is_kept()) {
                if (!around_) around_ = std::make_unique<Surroundings>(sight_);
                if (around_->step(*props_, model.props)) return true;
            }
            model.fires = find_fires(tiles_of(level_, model.index, model.place), model.props);
            light_by_lava(model.lava, model.fires);
            lay_ponds();
            meadow_ = std::make_unique<MeadowBuilder>(model.grid, model.props, grass_, model.is_house ? Flora::Wayside() : flora_of(model.floor).wayside,
                                                      level_.is_kept() ? Valley::kWoods - KeptFloor::kBottom : 0);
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
            model.relief_mesh = graphics_.add_mesh(model.relief.corners.data(), model.relief.corners.size() / 4);
            model.relief.corners = {};
            stage_ = kSceneryMesh;
            return true;
        case kSceneryMesh:
            model.props_mesh = graphics_.add_mesh(model.props.corners.data(), model.props.corners.size() / 4);
            model.props.corners = {};
            stage_ = kMeadowMesh;
            return true;
        case kMeadowMesh:
            if (!model.meadow.corners.empty()) model.meadow_mesh = graphics_.add_mesh(model.meadow.corners.data(), model.meadow.corners.size() / 4);
            model.meadow.corners = {};
            stage_ = kDone;
            return true;
        case kDone: break;
    }
    return false;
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
        add_pilaster(*props_, pilasters_[at], model.relief, model.left, model.top);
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
    tiles.doors = level.all_doors();
    tiles.falls = level.falls();
    tiles.hung = level.hung();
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
    relief_ = std::make_unique<ReliefBuilder>(model_->grid, level_.stairs_of(model_->index), model_->place.is_outdoors);
}

void RoomBuilder::find_ground(bool upper) {
    GroundPlan ground = read_ground(sheet_, pictures_, tiles_of(level_, model_->index, model_->place), cells_, upper, model_->floor * 64 + model_->index);
    if (ground.empty()) return;
    GroundModel &model = model_->ground[upper], &old = painted_.ground[upper];
    const bool stays = painted_.floors == model_->floors && old.picture.width == ground.width() && old.picture.height == ground.height();
    if (stays) model = std::exchange(old, {});
    model.is_whole = ground.bare;
    model.is_mostly = ground.most;
    model.keeps = ground.keeps;
    lay_tiles(model);
    if (stays) relief_->set_ground(upper, model.is_mostly, find_form(ground, GroundUse(ground)), leaves_);
    else ground_[upper] = std::make_unique<GroundPainter>(std::move(ground), grit_, leaves_ ? SkinPainter::kBestFine : SkinPainter::kLightFine, !leaves_);
}

static uint64_t sum_of(const Pixels& picture) {
    uint64_t sum = 1, eight;
    for (size_t at = 0; at + sizeof eight <= picture.rgba.size(); at += sizeof eight) {
        std::memcpy(&eight, &picture.rgba[at], sizeof eight);
        sum = (sum ^ eight) * 0x9E3779B97F4A7C15u;
        sum ^= sum >> 29;
    }
    return sum;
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

// False if nothing was left to do.
bool RoomBuilder::paint_ground() {
    for (const bool upper : {false, true}) {
        if (!ground_[upper]) continue;
        GroundModel& model = model_->ground[upper];
        if (ground_[upper]->step()) {
            send_ground(*ground_[upper], model);
            return true;
        }
        model.picture = ground_[upper]->take_picture();
        model.skin = ground_[upper]->take_skin();
        model.sum = sum_of(model.picture);
        relief_->set_ground(upper, model.is_mostly, ground_[upper]->form(), leaves_);
        ground_[upper].reset();
        sent_ = 0;
        return true;
    }
    return false;
}

// The graphics processor gets each strip as soon as it is painted. A whole one of ten million bytes would hold up a picture.
void RoomBuilder::send_ground(const GroundPainter& painter, GroundModel& model) {
    const int last = painter.finished(), first = std::exchange(sent_, last);
    if (last <= first) return;
    const GroundSkin& skin = painter.skin();
    const Pixels& picture = painter.picture();
    if (!model.paint) {
        model.paint = graphics_.add_empty_texture(picture.width, picture.height, false);
        model.texture = graphics_.add_empty_texture(skin.width, skin.height, !leaves_);
    }
    graphics_.fill_texture(model.texture, first, last - first, skin.row(first));
    // The first of the rows of texels on a line makes that line.
    const int fine = skin.width / picture.width, line = (first + fine - 1) / fine, lines = (last + fine - 1) / fine - line;
    if (lines > 0) graphics_.fill_texture(model.paint, line, lines, &picture.rgba[static_cast<size_t>(line * picture.width * 4)]);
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
    if (model_->stone_picture.width > 0) model_->stones = graphics_.add_texture(model_->stone_picture);
    if (Rampart::is_there(model_->props)) model_->rampart = graphics_.add_texture(paint_rampart());
}

}  // namespace beyond
