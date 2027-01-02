// What changes softly from place to place on a floor: how far the next wall is, where one walks, where water would stand, how high sand has been
// blown, and how far it is to the edge of a carpet, of a path or of lava.
//
// A large room has a quarter of a million pixels, so all of it is found little by little. Then ground_painter.h asks for it row by row.
#pragma once

#include <algorithm>
#include <memory>
#include <vector>

#include "view/ground.h"
#include "view/ground_form.h"
#include "view/ground_paint.h"
#include "view/ground_use.h"

namespace beyond {

class GroundFields {
public:
    GroundFields(const GroundPlan& ground, int fine);  // `ground` has to stay. So many texels lie side by side in a pixel.
    bool step();                                       // false if nothing was left to do
    bool has_form() const { return stage_ > kForm; }   // that comes early
    const GroundForm& form() const { return form_; }
    // After the last step:
    const GroundUse& use() const { return *use_; }
    bool has_dust() const { return !dust_.empty(); }
    float dust_at(float x, float y) const;             // from 0 to 1, at a place in pixels
    void find_row(int y, int begin, int end);          // of a row of texels, from one tile to another (stains only of the last one in a pixel),
    void put(GroundPlace& here) const;                 // and what is known of the one at `here.x`
    // Some of it for whoever needs no more, as one number for every few pixels
    static std::vector<float> find_blotch(const GroundPlan& ground, const GroundUse& use) { return find_spots(ground, use, 38, 900); }
    static std::vector<float> find_warp(const GroundPlan& ground, const GroundUse& use) { return find_spots(ground, use, 24, 902); }
    static bool is_paved(const GroundStyle& style) { return is_part(kPaved, style); }

private:
    enum Edge { kCloth, kInner, kTeeth, kPath, kPaved, kFire, kEdges };  // whose edge
    enum Soft { kNear = kEdges, kWalked, kBlotch, kWarp, kStain, kDust, kHollow, kTrack, kRise, kAbove, kUnder, kSofts };

    static bool is_part(Edge edge, const GroundStyle& style);
    static float most_of(Edge edge);
    std::vector<uint8_t> all_of(Edge edge) const;
    static std::vector<float> find_spots(const GroundPlan& ground, const GroundUse& use, double cell, int which);
    std::vector<float> spots(double cell, int which) const { return find_spots(ground_, *use_, cell, which); }
    void find_hollows();
    void drain();
    void spread_coarse(const std::vector<float>& field, float at_y, int begin, int end, std::vector<float>& to) const { spread_coarse(field, use_->across(), at_y, begin, end, to); }
    void spread_coarse(const std::vector<float>& field, int across, float at_y, int begin, int end, std::vector<float>& to) const;
    void spread_fine(Edge edge, float at_y, int begin, int end);
    void spread_heights(float at_y, int begin, int end, std::vector<float>& to) const;
    float middle_of(int texel) const { return (static_cast<float>(texel) + 0.5f) / static_cast<float>(fine_); }  // in pixels

    static constexpr int kForm = 2;                    // of the stages
    const GroundPlan& ground_;
    const int fine_, texels_;                          // in a row
    int stage_ = 0, part_ = 0;                         // what of all this is done
    std::unique_ptr<GroundUse> use_;
    GroundForm form_;
    std::vector<float> blotch_, warp_, stain_, dust_, hollow_, track_;  // one number for every few pixels, as in GroundUse. Empty if nobody asks for it
    std::unique_ptr<EdgeField> edge_;                  // the one in hand
#if defined(__3DS__)
    RowField edges_[kEdges];                           // of every pixel, in 32-row strips. Empty if there is none
#else
    std::vector<float> edges_[kEdges];                 // of every pixel. Empty if there is none
#endif
    std::vector<float> rows_[kSofts];                  // of every texel in one row
};

inline void GroundFields::put(GroundPlace& here) const {
    const size_t at = static_cast<size_t>(here.x);
    here.near = rows_[kNear][at], here.walked = rows_[kWalked][at], here.blotch = rows_[kBlotch][at], here.warp = rows_[kWarp][at], here.stain = rows_[kStain][at], here.dust = rows_[kDust][at], here.hollow = rows_[kHollow][at], here.track = rows_[kTrack][at];
    here.cloth = rows_[kCloth][at], here.inner = rows_[kInner][at], here.teeth = rows_[kTeeth][at], here.path = rows_[kPath][at], here.paved = rows_[kPaved][at], here.fire = rows_[kFire][at];
    if (form_.heights.empty()) return;
    const int half = 4 * fine_;  // of a tile
    const size_t left = static_cast<size_t>(std::max(here.x - half, 0)), right = static_cast<size_t>(std::min(here.x + half, texels_ - 1));
    here.rise = rows_[kRise][at];
    here.lean = (0.93f * (rows_[kRise][right] - rows_[kRise][left]) - 0.37f * (rows_[kUnder][at] - rows_[kAbove][at])) * (1 / 8.0f);
}

}  // namespace beyond
