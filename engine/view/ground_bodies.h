// What one walks on outdoors as bodies, for an eye close to the ground (all_around.h): stones with a worn rim that lie in the earth, each a little higher and more
// aslant than its neighbour, the earth itself, which feet have trodden up beside them and rain has washed against whatever stands there, and crumbs of stone. Seen from
// above it is the same floor: the picture on it is that of ground_painter.h, whose stones have the same outlines. Nobody who looks from there gets any of it.
//
// How high all of that is says the table of ground_styles.h (Near).
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/footing.h"
#include "view/grit.h"
#include "view/ground.h"
#include "view/ground_cast.h"
#include "view/ground_form.h"
#include "view/ground_slabs.h"
#include "view/ground_use.h"
#include "view/height_map.h"
#include "view/snow_cover.h"
#include "view/soft_noise.h"
#include "view/stone_outline.h"

namespace beyond {

class GroundBodies {
public:
    // Whether there is anything to make of it
    static bool has(const GroundPlan& ground);
    // These have to stay until it is done. `stands` is how high everything in the room rises over this floor, `footing` where that touches it, and `full` is for the better
    // qualities. `form` is that of the floor below all of it. None: it is level. `pebbles` lie loose on it.
    GroundBodies(const GroundPlan& ground, const Grit& grit, const HeightMap& stands, const Footing& footing, bool full, const GroundForm* form = nullptr, std::vector<GroundForm::Pebble> pebbles = {});
    bool step();  // one of some short ones. False if nothing was left to do

    struct Made {
        GroundCast cast;
        GroundForm::Near near;  // how high all of it is, and what grows there
    };
    Made take() { return std::move(made_); }

private:
    enum Stage { kLay, kTread, kSnow, kStand, kMeasure, kBorder, kFeet, kSides, kRims, kStones, kPainted, kPebbles, kEarth, kForm, kCrumbs, kSprouts, kSort, kDone };
    static constexpr int kSprout = 4;  // In each square of so many pixels there may be one.
    using Point = GroundCast::Point;
    using Crumb = GroundCast::Crumb;
    struct Node {                     // of a net over the floor
        float inside = -9;            // how far inside of the nearest stone it lies, in pixels, and below 0 outside
        int stone = -1;               // which one that is
    };
    // How a stone lies: its middle on the floor, how high it is there, and how much higher one pixel to the right and one further down
    struct Lie {
        float high = 0, across = 0, down = 0;
    };
    static bool is_body(const GroundPlan& ground, uint8_t kind);
    bool is_timber(uint8_t kind) const { return kind == GroundStyle::kWoodenKerb && !footing_.timbers.empty(); }
    float whole_x(float x) const { return x + static_cast<float>(ground_.left); }  // on the whole floor
    float whole_y(float y) const { return y + static_cast<float>(ground_.top); }
    float noise(float x, float y, float size, int which) const;  // from 0 to 1, soft over so many pixels
    size_t node(int column, int row) const { return static_cast<size_t>(row * columns_ + column); }
    Lie lie_of(const Slab& slab) const;
    float top_of(int stone, float x, float y) const;
    float snow_at(float x, float y) const;
    void keep_low(const Rectangle& place);
    bool is_slab_at(int x, int y) const;
    void stand_at(int row);
    void lean_on(const Footing::Side& side);
    void measure(size_t number);
    float lowest_at(size_t at) const;
    float highest_at(float x, float y, float& outside) const;
    float drift_at(int column, int row, float wide) const;
    float earth_at(int column, int row, float& looks, float& open);
    void raise(int row);
    void sort_stones();
    void look_around(float left, float top, float right, float bottom);
    void press(const Point& rim);
    void add_stone(size_t number);
    void find_pebbles(int row);
    float often_there(float x, float y) const;
    void add_pebble(const GroundForm::Pebble& pebble);
    bool is_buried(const GroundCast::Stone& stone, const GroundCast::Rings& rings) const;
    bool is_snowed(const Slab& slab, float x, float y) const;
    void lie_on_form(int row);
    void take_row(int row);
    void add_crumb(int column, int row);
    void grow(int column, int row);
    void sort_parts();

    const GroundPlan& ground_;
    const GroundForm* const form_;
    std::vector<GroundForm::Pebble> pebbles_;
    const HeightMap& stands_;
    const Footing& footing_;
    const bool full_;
    const int cell_, columns_, rows_;                // The net has a node every so many pixels, and so many of them.
    const NoiseField noise_;
    int stage_ = kLay;
    int done_ = 0;                                   // of this stage
    StoneOutline outline_;
    SlabLayer layer_;
    std::unique_ptr<GroundUse> use_;
    std::unique_ptr<EdgeField> field_;
    std::vector<Slab> slabs_;
    std::vector<Lie> lies_;
    std::vector<Node> nodes_;
    static constexpr int kPart = 16;                 // pixels
    int parts_across_ = 0, parts_down_ = 0;
    std::vector<int> first_, there_;                 // The stones of all parts of the floor in one row, and where those of each part begin
    std::vector<int> around_;                        // and the stones around a place
    std::vector<uint8_t> is_earth_, is_foot_, is_covered_, is_hidden_;  // Something flat lies there, and something solid stands there.
    std::vector<float> to_border_, to_foot_;         // from every node: how far inside of the ground it lies, and how far away whatever stands there is
    std::vector<float> high_, looks_, open_;         // the earth there
    std::unique_ptr<SnowCover> cover_;
    std::vector<float> snow_;                        // and how high snow lies there. Empty if there is none
    std::vector<float> blotch_;                      // GroundPlace::blotch
    std::vector<uint8_t> is_buried_;                 // for every stone: whether one sees nothing of it
    std::vector<float> stepped_;                     // and how much higher one stands at a node because of a pebble. Empty if there is none
    Made made_;
};

}  // namespace beyond
