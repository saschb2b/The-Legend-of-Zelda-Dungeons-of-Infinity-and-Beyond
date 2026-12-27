// Says where on the ground of a room something grows, and what (meadow.h). Grass is what the game paints as grass, whatever stands on it.
#pragma once

#include <cstdint>
#include <vector>

#include "view/cells.h"
#include "view/door.h"
#include "view/flora.h"
#include "view/growth.h"
#include "view/planter.h"
#include "view/props.h"
#include "view/soft_noise.h"

namespace beyond {

class MeadowBuilder {
public:
    // All of these have to stay until it is done. The edges are those of cliffs, and `hung` is where lights hang on walls.
    // Around the first floor somebody else plants so many pixels further south, too. For the title it `is_low`.
    MeadowBuilder(const CellGrid& grid, const Props& props, const std::vector<GrassEdge>& edges, const Flora::Wayside& wayside = {}, std::vector<Rectangle> hung = {}, std::vector<Door> doors = {},
                  double further = 0, bool is_low = false);
    bool step();  // one of a few of about the same length. False if nothing was left to do
    Planter& planter() { return planter_; }
    Meadow take() { return planter_.take(); }

private:
    struct Ground {          // what is known of a tile
        bool free = false;   // its floor is seen
        bool grass = false;  // and is grass
        bool lower = false;  // it lies on the lower floor
        bool shut = false;   // nobody walks there
        uint8_t grows = 0;   // growth.h
        uint8_t matter = 0;  // matter.h
    };
    struct Placing {
        double x, y;
    };
    void read_ground();
    Ground read_tile(int column, int row) const;
    void measure(std::vector<float>& far) const;                  // from the tiles that are 0
    double between_tiles(const std::vector<float>& far, double x, double y) const;
    const Ground& ground(int column, int row) const { return grounds_[index(column, row)]; }
    size_t index(int column, int row) const;                      // of a tile in the room or beside it
    bool is_in_trunk(double x, double y, bool lower) const;
    double highest_at(double x, double y, bool lower) const;      // so high the grass may be there

    void grow_tile(int column, int row);
    void grow_small(int column, int row);
    void grow_edge(const GrowthLine& line, double left, double top);
    void grow_trunk(const Props::Trunk& trunk);
    void grow_cliff(const GrassEdge& edge);

    // In rooms without a lawn (wayside.cpp)
    double wild_at(double x, double y) const;
    bool is_before_light(double x, double y) const;
    bool is_at_door(double x, double y) const;
    void grow_wayside(int column, int row);
    void drop_petals(int column, int row);
    void grow_something(double x, double y, bool soft, bool sheltered, double which);
    void grow_fringe(const GrowthLine& line, double left, double top, double wild);

    const CellGrid& grid_;
    const Props& props_;
    const std::vector<GrassEdge>& edges_;
    const Flora::Wayside wayside_;
    const std::vector<Rectangle> hung_;
    const std::vector<Door> doors_;
    const bool is_low_;  // the title's camera sees it from the side (vista.h)
    const SoftNoise patches_;
    Planter planter_;
    std::vector<Ground> grounds_;
    bool has_lawn_ = false;
    std::vector<float> to_shut_, to_path_;  // how far it is from the middle of every tile, in pixels
    int stage_ = 0;
};

}  // namespace beyond
