// Makes a surface of the ground of a room (ground.h): it lays the stones, finds out for every texel what lies there, asks ground_looks.h
// what that looks like, and writes it down.
//
// The result is a picture with one pixel for each of the game, which is laid over the game's own, and a skin that is a few times as fine
// (skins.h).
//
// It is painted once for each room, some rows at a time. Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "core/png.h"
#include "view/ground.h"
#include "view/ground_form.h"
#include "view/ground_litter.h"
#include "view/ground_looks.h"
#include "view/ground_remains.h"
#include "view/ground_slabs.h"
#include "view/ground_use.h"

namespace beyond {

// The texels of a ground, a few of them for each pixel of the game: four bytes for each one, or in the lighter qualities two, as the graphics
// processor wants them (skin_texture.h).
struct GroundSkin {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    std::vector<uint16_t> small;

    const void* row(int y) const {
        const size_t at = static_cast<size_t>(y) * static_cast<size_t>(width);
        return small.empty() ? static_cast<const void*>(&rgba[at * 4]) : &small[at];
    }
    uint32_t texel(int x, int y) const;  // in four bytes
};

class GroundPainter {
public:
    static constexpr float kBump = 2.5f;  // the skin's heights mean so much more than those of others (matter.h)

    // So many texels lie side by side in a pixel, up to 4. The lighter qualities don't ask how high they are, nor how much they shine: with `is_lit`
    // there is light from the top left on what stands out (SkinPainter).
    GroundPainter(GroundPlan ground, const Grit& grit, int fine, bool is_lit);
    ~GroundPainter();
    GroundPainter(const GroundPainter&) = delete;
    GroundPainter& operator=(const GroundPainter&) = delete;
    bool step();                          // false if nothing was left to do
    const GroundPlan& ground() const { return ground_; }
    const GroundForm& form() const { return form_; }  // after the first step

    // Alpha is how much of what lies below stays: 1 of 255 for ground, and all of it where there is none.
    const Pixels& picture() const { return picture_; }
    Pixels take_picture() { return std::move(picture_); }
    // Red is how much a texel shines, green whether it is metal, blue how high it is, and alpha how much brighter than its pixel. With `is_lit`
    // only the last one says something. Shine and metal begin above the middle. Below it green is light of its own, and red says how deep a
    // foot sinks in there, or that a floor moves and where to.
    const GroundSkin& skin() const { return skin_; }
    GroundSkin take_skin() { return std::move(skin_); }
    int finished() const { return std::max(next_ - ground_.height() * fine_, 0); }  // so many rows of texels won't change any more

private:
    // What changes softly from place to place, for one row of texels.
    enum Soft { kNear, kWalked, kBlotch, kWarp, kHollow, kRise, kAbove, kUnder, kCloth, kInner, kPath, kPaved, kTeeth, kFire, kSofts };

    bool prepare();
    void begin();
    void mend_cracks();
    void drain();
    int rows_from(int y, int most) const;
    void paint_rows(int last);
    void find_slabs(int top, int bottom);
    void fill_row(int y);
    void find_pieces(int y);
    void paint_row(int y);
    void finish_row(int y);
    void finish_line(int line);
    float light_at(int x, int y) const;
    void even_out();
    float middle_of(int texel) const { return (static_cast<float>(texel) + 0.5f) / static_cast<float>(fine_); }  // in pixels

    const GroundPlan ground_;
    const Grit& grit_;
    const int fine_;
    const bool is_lit_;
    std::unique_ptr<ArcadeCarpet> carpet_;      // if it is the hall of the arcade
    int prepared_ = 0;                          // what of prepare() is done
    std::unique_ptr<const GroundUse> use_;
    GroundForm form_;
    std::unique_ptr<const GroundLooks> looks_;
    std::unique_ptr<const GroundRemains> remains_;
    std::unique_ptr<SlabLayer> layer_;
    std::vector<Slab> slabs_;
    std::vector<GroundPiece> pieces_;           // that lie on them
    std::vector<float> blotch_, warp_, hollow_;  // as in GroundUse
    std::vector<float> cloth_, inner_, path_, paved_, teeth_, fire_;  // of every pixel. Empty if there is none
    std::vector<float> row_[kSofts];
    std::vector<float> edges_, seconds_;        // of the rows in hand: how far inside of a stone each texel is, and of the next one,
    std::vector<int> owners_;                   // and of which
    int first_ = 0;                             // the first of these rows
    struct Touched {
        int piece = -1;
        GroundTouch at;
    };
    std::vector<Touched> touched_;              // of every texel in one row: which piece lies there or beside it. Empty: there are none
    int next_ = 0;                              // the next row of texels, and all of them once more to finish them
    std::vector<uint16_t> bright_;              // of every texel,
    std::vector<float> highs_;                  // and how high it is, for the light on it
    std::vector<float> sums_;                   // red, green and blue of every pixel
    Pixels picture_;
    GroundSkin skin_;
};

}  // namespace beyond
