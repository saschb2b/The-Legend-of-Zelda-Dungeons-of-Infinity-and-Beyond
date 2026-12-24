#include "view/room_builder.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "view/flora.h"
#include "view/rampart.h"

namespace beyond {

void RoomModel::remove(Graphics& graphics) const {
    for (const int mesh : {relief_mesh, props_mesh, meadow_mesh}) {
        if (mesh) graphics.remove_block(mesh);
    }
    for (const int texture : {wear[0], wear[1], stones, rampart}) {
        if (texture) graphics.remove_texture(texture);
    }
}

RoomBuilder::RoomBuilder(const Sheet& sheet, const Level& level, Graphics& graphics, int index, const Level::Room& place, bool leaves)
    : sheet_(sheet), level_(level), graphics_(graphics), leaves_(leaves), model_(std::make_unique<RoomModel>()) {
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
}

bool RoomBuilder::step() {
    RoomModel& model = *model_;
    switch (stage_) {
        case kRead:
            read_tiles();
            stage_ = kWear;
            return true;
        case kWear:
            if (!paint_wear()) stage_ = kStones;
            return true;
        case kStones:
            paint_stones();
            stage_ = kRelief;
            return true;
        case kRelief:
            if (relief_->step()) return true;
            model.relief = relief_->take();
            relief_.reset();
            model.is_house = model.place.is_house && model.relief.indoors;
            find_door();
            if (model.relief.meadow && model.relief.walls) grass_ = find_grass(*model.relief.walls, level_.falls());
            props_ = std::make_unique<PropBuilder>(model.props, leaves_);
            add_hangings(*props_, hangings_, model.relief, model.left, model.top);
            add_doorways(*props_, model.doorways, model.relief);
            stage_ = kScenery;
            return true;
        case kScenery:
            if (props_->step()) return true;
            lay_ponds();
            meadow_ = std::make_unique<MeadowBuilder>(model.grid, model.props, grass_, model.is_house ? Flora::Wayside() : flora_of(model.floor).wayside);
            stage_ = kMeadow;
            return true;
        case kMeadow:
            if (meadow_->step()) return true;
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
    RoomCells cells = read_cells(sheet_, tiles);
    for (const bool upper : {false, true}) wear_[upper] = std::make_unique<WearPainter>(tiles, cells, upper, model_->floor * 64 + model_->index);
    model_->mark = mark_of(tiles);
    model_->grid = std::move(cells.grid);
    find_roof(tiles);
    hangings_ = std::move(cells.hangings);
    model_->doorways = std::move(cells.doorways);
    std::copy(std::begin(cells.liquids), std::end(cells.liquids), std::begin(model_->liquids));
    model_->lava = cells.lava;
    Props& props = model_->props;
    props.width = model_->place.columns;
    props.height = model_->place.rows;
    props.x = model_->place.x;
    props.y = model_->place.y;
    props.cells = std::move(cells.props);
    relief_ = std::make_unique<ReliefBuilder>(model_->grid, level_.stairs_of(model_->index), model_->place.is_outdoors);
}

// False if nothing was left to do.
bool RoomBuilder::paint_wear() {
    for (const bool upper : {false, true}) {
        if (!wear_[upper]) continue;
        if (wear_[upper]->step()) return true;
        if (!wear_[upper]->empty()) model_->wear[upper] = graphics_.add_texture(wear_[upper]->take());
        wear_[upper].reset();
        return true;
    }
    return false;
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
