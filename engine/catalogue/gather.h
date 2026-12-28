// How the files of the catalogue put their bodies together (bodies.h). Only for this folder.
#pragma once

#include <algorithm>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "catalogue/bodies.h"
#include "view/cells.h"
#include "view/modeller.h"
#include "view/models.h"
#include "view/prop_builder.h"
#include "view/props.h"

namespace beyond {

using Bodies = std::vector<Body>;
using Build = std::function<void(bool, Built&)>;

GameDrawing drawing_of(std::vector<int> tiles, int columns);
GameDrawing drawing_of(int left, int top, int columns, int rows);  // of the sheet, in tiles
std::string at(const char* what, int column, int row);

// What `make(Modeller&)` builds in the space of the upper left corner of its drawing on the floor
template <typename Make>
Build modelled(Make make, double aside = 0) {
    return [make, aside](bool fine, Built& to) {
        ModelSpace space = space_on_floor(0, 0, 0, 0, 0);
        space.aside = aside;
        Modeller modeller(space, fine, to.seen);
        make(modeller);
    };
}

// The faces of a finished piece of land that `wants(group, corners)` takes. Those of feet are left out.
template <typename Wants>
void take_faces(const Props& props, Built& to, Wants wants) {
    for (int group = 0; group < Props::kGroups; group++) {
        if (group == Props::kFeetLower || group == Props::kFeetUpper) continue;
        for (const Props::Kind kind : {Props::kPlants, Props::kBodies}) {
            const Props::Range range = props.between(static_cast<Props::Group>(group), -1e6, 1e6, kind);
            for (uint32_t face = range.first; face < range.first + range.count; face++) {
                Corner quad[4];
                std::copy_n(&props.corners[static_cast<size_t>(face) * 4], 4, quad);
                if (!wants(group, quad)) continue;
                if (kind == Props::kBodies) std::swap(quad[2], quad[3]);  // Those of a room go around, as the graphics processor wants them.
                std::vector<Corner>& list = kind == Props::kPlants ? to.plants : to.seen;
                list.insert(list.end(), quad, quad + 4);
            }
        }
    }
}

// A piece of land with tiles of the sheet on it, from which the view builds what consists of many. All of it lies on the upper floor.
class Plot {
public:
    Plot(int columns, int rows);
    PropCell& at(int plane, int column, int row) { return cells_[static_cast<size_t>((plane * all_rows() + row + kEdge) * all_columns() + column + kEdge)]; }
    void put(int plane, int column, int row, int from_column, int from_row, bool mirrored = false);
    void decorate(int column, int row, int from_column, int from_row);  // a front with a door or a window
    void build(bool fine, Built& to, bool snows = false) const;
    GameDrawing drawing() const;  // all of its tiles, those over the player last

private:
    static constexpr int kEdge = 4;  // tiles around it with nothing on them
    int all_columns() const { return columns_ + 2 * kEdge; }
    int all_rows() const { return rows_ + 2 * kEdge; }
    int columns_, rows_;
    const Sheet sheet_;
    std::vector<PropCell> cells_;
};

// What stands on such a piece of land, as the view builds it there. `snows`: once more in winter
void add_land(Bodies& to, const std::string& key, const std::string& state, const std::shared_ptr<Plot>& land, bool snows = false);

void add_furniture(Bodies& to);  // furniture.cpp: whole pieces, and what stands on them
void add_things(Bodies& to);     // things.cpp: the game's things
void add_meals(Bodies& to);      // meals.cpp: what people have laid for themselves
void add_hangings(Bodies& to);   // walls.cpp: what hangs on walls,
void add_chambers(Bodies& to);   // chambers.cpp: the walls themselves
void add_stonework(Bodies& to);  // stonework.cpp: doors, rails and all that belongs to the walls of a dungeon
void add_outdoors(Bodies& to);   // outdoors.cpp: what is built from many tiles
void add_places(Bodies& to);     // places.cpp: what stands in one place only

}  // namespace beyond
