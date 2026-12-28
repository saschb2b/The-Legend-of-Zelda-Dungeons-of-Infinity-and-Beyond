// How the ground of the forest lies: in broad humps and hollows a few pixels high, with every trunk on a slight rise, and the way lowest of all. Nobody
// has laid that way, people have trodden it. So its edges wander beside the tiles that show them, here with a tongue of mud and there with one of grass,
// and have no corners.
//
// Feet, plants and the fog on the ground follow (GroundForm::Land). The game knows nothing of it. Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/cells.h"
#include "view/ground.h"
#include "view/ground_form.h"
#include "view/props.h"
#include "view/room_cells.h"
#include "view/soft_noise.h"

namespace beyond {

class Woodland {
public:
    // The first two have to stay until it is done. Of the scenery only its tiles have to be known.
    Woodland(const CellGrid& grid, const Props& props, const RoomTiles& tiles);
    bool step();  // one of a few of about the same length. False if nothing was left to do
    GroundForm::Land take() { return std::move(land_); }
    // The pictures of the tiles at the edges of that way show where it ended. Now there is mud below all of them, before the ground is painted, so that
    // it is one surface up to its new edge. What of it is grass the relief knows. Where it leads `to_gate` there has been a paved one once.
    static void lay_way(const GroundForm::Land& land, GroundPlan& ground, bool to_gate = false);

private:
    struct Trunk {
        float x = 0, y = 0;
    };
    static void lay_slabs(GroundPlan& ground);
    void find_lawn(const RoomTiles& tiles);
    void read_ground();
    void find_trunks();
    void measure(std::vector<float>& far) const;
    void round_off();
    void tread(int row);
    void fill_islands();
    void shape(int row);
    void find_edges();
    size_t at(int column, int row) const { return static_cast<size_t>(row * land_.columns + column); }
    float from_tiles(int column, int row) const;

    const CellGrid& grid_;
    const Props& props_;
    const NoiseField broad_, uneven_;        // of its heights,
    const NoiseField long_, short_;          // and of the bends that the edges of a way have
    GroundForm::Land land_;
    enum Ground : uint8_t { kShut, kWay, kLawn };
    std::vector<Ground> grounds_;            // what the game shows at every point
    std::vector<float> to_other_, to_shut_;  // and how far it is from there to the edge between way and lawn, and to what is neither
    std::vector<float> round_;               // the same as from_tiles, without corners
    enum Lawn : uint8_t { kNoLawn, kBelow, kBare };
    std::vector<Lawn> lawns_;                // whether a tile shows that alone, or below what grows or stands there
    std::vector<Trunk> trunks_;
    int stage_ = 0;
};

}  // namespace beyond
