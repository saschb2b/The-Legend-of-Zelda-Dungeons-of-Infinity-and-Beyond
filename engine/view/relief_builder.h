// Builds the model of a room (relief.h) in several steps of about the same length, so that a room that is only near does not hold up a
// picture.
#pragma once

#include <cstdint>
#include <vector>

#include "view/relief.h"

namespace beyond {

class ReliefBuilder {
public:
    ReliefBuilder(const CellGrid& given, std::vector<Stairs> stairs, bool meadow);
    bool step();  // false if nothing was left to do
    Relief take() { return std::move(relief_); }

private:
    using Tiles = std::vector<uint8_t>;

    void look_around();
    bool is_only_lower() const;
    bool is_buried(int column, int row) const;
    bool is_doorway(int column, int row, bool across) const;
    void close_doorways();
    void open_ways();
    void add_slopes();
    void add_walls(Relief::Pass pass);
    void add_pass(Relief::Pass pass, const Tiles& only, const Tiles& over);
    void add_quad(const Corner* quad, CellGrid::Storey storey);
    static CellGrid::Storey storey_of(Relief::Pass pass);
    uint8_t matter_at(CellGrid::Storey storey, double x, double y) const;

    // Asks for every tile of the grid whether it counts.
    template <typename Test>
    Tiles mark(Test&& test) const {
        Tiles tiles(given_.cells.size());
        for (int row = 0; row < given_.height; row++) {
            for (int column = 0; column < given_.width; column++) tiles[given_.at(column, row)] = test(column, row);
        }
        return tiles;
    }

    Relief relief_;
    CellGrid given_;
    CellGrid closed_;                 // with the doorways as walls
    int band_ = 0;                    // so many tiles from the edge of the model doors are looked for
    bool deep_ = false;               // there is a lower floor
    uint8_t roof_ = 0;                // the matter of the ceiling
    int stage_ = 0;
};

}  // namespace beyond
