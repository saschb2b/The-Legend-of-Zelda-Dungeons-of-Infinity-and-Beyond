// Builds the model of a room (relief.h) in several steps of about the same length, so that a room that is only near does not hold up a
// picture.
#pragma once

#if defined(__3DS__)
#include <algorithm>
#include <memory>
#endif
#include <cstdint>
#include <vector>

#include "view/door.h"
#include "view/relief.h"
#include "view/wall_courses.h"
#include "view/wall_faces.h"

namespace beyond {

class ReliefBuilder {
public:
    ReliefBuilder(const CellGrid& given, std::vector<Stairs> stairs, bool meadow);
    // Which tiles of a floor are ground that has a skin of its own (ground_painter.h), and how high what lies there is. Sand that `leans` on
    // a wall is lit like that wall, which only fits to the floor beside it where every pixel has a light of its own.
    void set_ground(bool upper, std::vector<uint8_t> tiles, GroundForm form, bool leans) {
        ground_[upper] = std::move(tiles);
        relief_.forms[upper] = std::move(form);
        leans_ = leans;
    }
    void set_doors(std::vector<Door> doors) { doors_ = std::move(doors); }  // through which one sees its walls open
    void stand_in_stone() { in_stone_ = true; }  // The room has solid stone around it, as high as its low walls (wall_mass.h)
    void spare_hidden() { spares_ = true; }      // What an eye above never sees of the walls of a house goes into Relief::hidden.
    Relief outline();  // the same walls and steps, without making the meshes or their materials
    bool step();  // false if nothing was left to do
#if defined(__3DS__)
    void use_chunks() { relief_.chunked = true; }
    Relief take();
#else
    Relief take() { return std::move(relief_); }
#endif

private:
    using Tiles = std::vector<uint8_t>;
    // The walls of a pass (Relief::Pass), some rows of tiles after the other
    struct Rows {
        Relief::Pass pass;
        Tiles only, over;  // these tiles, and those with a wall that stands over the player
        std::vector<Corner> under, level, steep;
#if defined(__3DS__)
        Relief::CornerChunks under_chunks, level_chunks, steep_chunks;
        bool use_chunks = false;
#endif
        std::unique_ptr<WallFaces> own, lower;  // write into them
        struct End { size_t under, level, steep; };
        std::vector<End> ends;                  // of the parts
        int row = 0;                            // the next one
    };

    void look_around();
    void lower_walls();
    void raise_walls();
    bool is_only_lower() const;
    bool is_buried(int column, int row) const;
    bool is_doorway(int column, int row, bool across) const;
    void close_doorways();
    void open_ways();
    void add_slopes();
    void add_walls(Relief::Pass pass);
    void begin_pass(Relief::Pass pass, Tiles only, Tiles over);
    bool add_rows();
    void end_pass();
    void close();
    void close_ends();
    void add_ground_below();
    void run_out(std::vector<Corner>& corners) const;
    Relief::Side side_of(const Corner* quad) const;
    void raise(std::vector<Corner>& level, size_t first, std::vector<Corner>& steep, CellGrid::Storey storey) const;
    static void add_blades(const Corner& floor, float left, float top, std::vector<Corner>& to);
    static void add_land(const GroundForm::Land& land, const Corner* quad, float left, float top, int column, int row, std::vector<Corner>& to);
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
#if defined(__3DS__)
    Relief::CornerChunks corners_;
    size_t corner_count() const { return corners_.size(); }
#else
    size_t corner_count() const { return relief_.corners.size(); }
#endif
    CellGrid given_;
    CellGrid closed_;                 // with the doorways as walls
    std::vector<Door> doors_;
    Tiles ground_[2];
    bool leans_ = false, in_stone_ = false, spares_ = false;
    std::unique_ptr<WallCourses> courses_;
    std::unique_ptr<const WallDrawing> drawing_;  // of a house, which has no such stones
    std::unique_ptr<Rows> rows_;      // of the pass in hand
    int band_ = 0;                    // so many tiles from the edge of the model doors are looked for
    bool deep_ = false;               // there is a lower floor
    uint8_t roof_ = 0;                // the matter of the ceiling
    int stage_ = 0;
};

}  // namespace beyond
