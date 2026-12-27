#include "catalogue/bodies.h"

#include <algorithm>

#include "catalogue/gather.h"
#include "draw/tiles.h"
#include "view/all_around.h"
#include "view/carvings.h"
#include "view/sheet.h"
#if __has_include("view/wood_grain.h")
#include "view/wood_grain.h"
#define HAS_WOOD_GRAIN
#endif

namespace beyond {

void Built::gather() {
    const auto move = [](std::vector<Corner>& from, std::vector<Corner>& to) {
        to.insert(to.end(), from.begin(), from.end());
        from.clear();
    };
    move(solid.corners, seen);
    move(shape.seen, seen);
    move(shape.behind, behind);
    for (std::vector<SolidFaces::Foot>* const from : {&solid.feet, &shape.feet}) {
        feet.insert(feet.end(), from->begin(), from->end());
        from->clear();
    }
#ifdef HAS_WOOD_GRAIN
    for (std::vector<Corner>* const corners : {&seen, &behind}) {
        for (Corner& corner : *corners) corner = WoodGrain::without(corner);  // of wood it says how it has grown, too
    }
#endif
}

const char* area_of(int kind) {
    constexpr const char* kAreas[] = {"castle", "basement", "prison", "catacombs", "sewers", "village", "lanmola", "ruins", "temple", "mines", "moldorm", "fortress", "last-floor"};
    return kind >= 0 && kind <= kFloorKinds ? kAreas[kind] : "everywhere";
}

Drawing drawing_of(std::vector<int> tiles, int columns) {
    Drawing drawing;
    drawing.kind = Drawing::kTiles;
    drawing.wide = columns * kTile;
    drawing.tall = static_cast<int>(tiles.size()) / columns * kTile;
    drawing.tiles = std::move(tiles);
    return drawing;
}

Drawing drawing_of(int left, int top, int columns, int rows) {
    std::vector<int> tiles;
    for (int at = 0; at < columns * rows; at++) tiles.push_back((top + at / columns) * Sheet::kColumns + left + at % columns);
    return drawing_of(std::move(tiles), columns);
}

std::string at(const char* what, int column, int row) { return std::string(what) + ' ' + std::to_string(column) + ',' + std::to_string(row); }

Plot::Plot(int columns, int rows) : columns_(columns), rows_(rows), cells_(static_cast<size_t>(Props::kPlanes * all_columns() * all_rows())) {
    for (PropCell& cell : cells_) cell.cover = true;
}

void Plot::put(int plane, int column, int row, int from_column, int from_row, bool mirrored) {
    const uint32_t tile = static_cast<uint32_t>(from_row * Sheet::kColumns + from_column);
    PropCell& cell = at(plane, column, row);
    cell.prop = sheet_.prop(tile | (mirrored ? kTileMirrored : 0), plane == Props::kOver ? Sheet::kOverhead : Sheet::kWall);
    cell.tile = static_cast<uint16_t>(tile);
    cell.matter = sheet_.matter(tile);
}

void Plot::decorate(int column, int row, int from_column, int from_row) { at(Props::kUpper, column, row).decor = static_cast<uint16_t>(from_row * Sheet::kColumns + from_column); }

void Plot::build(bool fine, Built& to, bool snows) const {
    constexpr double kFrom = -kEdge * kTile;
    Props props;
    props.width = all_columns(), props.height = all_rows();
    props.x = props.y = kFrom;
    props.cells = cells_;
    props.snows = snows;
    PropBuilder builder(props, fine);
    while (builder.step()) {}
    builder.finish();
    take_faces(props, to, [](int, const Corner*) { return true; });
}

Drawing Plot::drawing() const {
    std::vector<int> tiles;
    for (int row = 0; row < rows_; row++) {
        for (int column = 0; column < columns_; column++) {
            int tile = 0;
            for (int plane = 0; plane < Props::kPlanes; plane++) {
                const PropCell& cell = cells_[static_cast<size_t>((plane * all_rows() + row + kEdge) * all_columns() + column + kEdge)];
                if (!cell.tile) continue;
                tile = cell.tile | (cell.prop.mirrored ? static_cast<int>(kTileMirrored) : 0);
                if (cell.decor) tile = cell.decor;
            }
            tiles.push_back(tile);
        }
    }
    return drawing_of(std::move(tiles), columns_);
}

void build_whole(const Body& body, bool fine, Built& to) {
    AllAround::set(body.place != Body::kEncloses);
    body.build(fine, to);
    AllAround::set(false);
}

std::vector<Body> all_bodies() {
    Bodies all;
    add_furniture(all);
    add_things(all);
    add_hangings(all);
    add_chambers(all);
    add_stonework(all);
    add_outdoors(all);
    add_places(all);
    for (Body& body : all) {
        if (body.name.empty()) body.name = name_of(body.key);
    }
    return all;
}

}  // namespace beyond
