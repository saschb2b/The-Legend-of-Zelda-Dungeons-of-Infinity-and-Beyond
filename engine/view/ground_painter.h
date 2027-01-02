// Makes a surface of the ground of a room (ground.h): it lays the stones, finds out for every texel what lies there, asks ground_looks.h
// what that looks like, and writes it down.
//
// The result is a picture with one pixel for each of the game, which is laid over the game's own, and a skin that is a few times as fine
// (skins.h).
//
// It is painted once for each room, line by line. Each step is a short one: where a device is slow, there are only a few thousandths of a second left
// before every picture. What somebody sees of the room comes first. Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "core/png.h"
#include "view/ground.h"
#include "view/ground_edges.h"
#include "view/ground_fields.h"
#include "view/ground_leaves.h"
#include "view/ground_litter.h"
#include "view/ground_looks.h"
#include "view/ground_remains.h"
#include "view/ground_slabs.h"
#include "view/ground_snow.h"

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

#if defined(__3DS__)
// Stores a painted ground picture in 32-row bands (~64 KiB each at width=512) so 512x512 floors
// pack into fragmented heap holes without 1 MiB contiguous allocations.
struct BandedPixels {
    static constexpr int kBand = 32;
    int width = 0, height = 0;
    std::vector<std::unique_ptr<uint8_t[]>> bands;

    bool empty() const { return bands.empty(); }
    void allocate(int w, int h) {
        clear();
        width = w;
        height = h;
        if (w <= 0 || h <= 0) return;
        bands.reserve(static_cast<size_t>((h + kBand - 1) / kBand));
        for (int y = 0; y < h; y += kBand) {
            const size_t count = static_cast<size_t>(std::min(kBand, h - y)) * static_cast<size_t>(w) * 4;
            bands.push_back(std::make_unique<uint8_t[]>(count));
        }
    }
    void clear() {
        std::vector<std::unique_ptr<uint8_t[]>>().swap(bands);
        width = height = 0;
    }
    uint8_t* row(int y) { return bands[static_cast<size_t>(y / kBand)].get() + static_cast<size_t>(y % kBand) * static_cast<size_t>(width) * 4; }
    const uint8_t* row(int y) const { return bands[static_cast<size_t>(y / kBand)].get() + static_cast<size_t>(y % kBand) * static_cast<size_t>(width) * 4; }
    size_t bytes() const { return empty() ? 0 : static_cast<size_t>(width) * static_cast<size_t>(height) * 4; }
    Pixels flatten() const {
        Pixels out;
        if (empty()) return out;
        out.width = width;
        out.height = height;
        out.rgba.resize(bytes());
        const size_t stride = static_cast<size_t>(width) * 4;
        for (int y = 0; y < height; ++y) std::copy_n(row(y), stride, out.rgba.data() + static_cast<size_t>(y) * stride);
        return out;
    }
};
#endif

class GroundPainter {
public:
    static constexpr float kBump = 2.5f;  // the skin's heights mean so much more than those of others (matter.h)
    struct Lines {
        int top = 0, bottom = 0;          // rows of pixels, the last one not among them
        bool any() const { return top < bottom; }
    };

    // So many texels lie side by side in a pixel, up to 4. The lighter qualities don't ask how high they are, nor how much they shine: with `is_lit`
    // there is light from the top left on what stands out (SkinPainter).
    GroundPainter(GroundPlan ground, const Grit& grit, int fine, bool is_lit);
    ~GroundPainter();
    GroundPainter(const GroundPainter&) = delete;
    GroundPainter& operator=(const GroundPainter&) = delete;
    // Somebody sees these rows of pixels, so what is missing there comes next. He walks on: this may be said before every step.
    void begin_with(int top, int bottom);
    // Goes on, with about so many texels once it paints: 0 for as many as fit into a picture. Gives how many that took, 0 if nothing was left to do.
    int step(int texels = 0);
    bool paints() const { return prepared_ == kPrepared; }  // whether the next step does. Before that it finds out what to paint
    Lines fresh() const { return fresh_; }     // what the last step has finished
    Lines finished(int top, int bottom) const;  // these rows of pixels, and all around them that are finished, too. None if one of them is not
    const GroundPlan& ground() const { return ground_; }
    void let_in(std::vector<GroundPlan::Drip> drips) { ground_.drips = std::move(drips); }  // before it paints,
    void mark(std::vector<GroundTrace> traces) { ground_.traces = std::move(traces); }      // likewise
    std::vector<uint8_t> dust() const;  // that lies on every tile, 255 for as much as there can be, once it paints. Empty: there is none
    GroundStyle::Dust dusty() const;    // and what it is like
    bool has_form() const { return fields_.has_form(); }       // whether its broad heights are known. That is long before it paints
    const GroundForm& form() const { return fields_.form(); }

    // Alpha is how much of what lies below stays: 1 of 255 for ground, and all of it where there is none.
    const Pixels& picture() const { return picture_; }
#if defined(__3DS__)
    Pixels take_picture() { return !banded_picture_.empty() ? banded_picture_.flatten() : std::move(picture_); }
    BandedPixels take_banded_picture() { return std::move(banded_picture_); }
#else
    Pixels take_picture() { return std::move(picture_); }
#endif
    // Red is how much a texel shines, green whether it is metal, blue how high it is, and alpha how much brighter than its pixel. With `is_lit`
    // only the last one says something. Shine and metal begin above the middle. Right below that, down to the middle, green says that this is a ridge of rock.
    // Further down it is light of its own, and red says how deep a foot sinks in there, or that a floor moves and where to.
    const GroundSkin& skin() const { return skin_; }
    GroundSkin take_skin() { return std::move(skin_); }

private:
    static constexpr int kRing = 16;           // so many lines are kept until their neighbours are known, too
    static constexpr int kPrepared = 9;        // when all of prepare() is done

    bool prepare();
    void find_seen();
    bool make_room();
    void begin_part();
    int cost_of(int line) const;
    void paint_line(int line);
    void paint_row(int y);
    void find_pieces(int y);
    void even_out(int row);
    int ready_after(int line) const;
    void find_bright(int line, std::vector<float>& to) const;
    void finish_line(int line);
    void finish_row(int y);
    float middle_of(int texel) const { return (static_cast<float>(texel) + 0.5f) / static_cast<float>(fine_); }  // in pixels
    size_t slot(int line) const { return static_cast<size_t>(line % kRing * ground_.width()); }  // where a line lies among those that are kept
    size_t slot_of_row(int y) const { return static_cast<size_t>((y / fine_ % kRing * fine_ + y % fine_) * texels_); }

    GroundPlan ground_;
    const Grit& grit_;
    const int fine_, texels_;                  // so many of them lie side by side in a pixel, and in a row
    const bool is_lit_;
    bool has_highs_ = false;                   // whether light from the upper left falls on what stands out
    std::unique_ptr<ArcadeCarpet> carpet_;     // if it is the hall of the arcade
    bool has_belts_ = false;                   // floors that move
    std::vector<uint8_t> shown_;               // of every pixel: what ground is painted there. Nothing where nobody sees it
    std::vector<std::pair<int, int>> spans_;   // of every row of tiles: from which one to which one somebody sees something

    int prepared_ = 0;                         // what of prepare() is done
    GroundFields fields_;
    std::unique_ptr<GroundLooks> looks_;
    std::unique_ptr<const GroundRemains> remains_;
    std::unique_ptr<SlabLayer> layer_;
    std::unique_ptr<GroundEdges> edges_;       // of the stones
    std::vector<GroundPiece> pieces_;          // that lie on them
    std::unique_ptr<GroundLeaves> leaves_;     // and over all of that in autumn and in spring,
    std::unique_ptr<GroundSnow> snow_;         // and in winter

    std::vector<Lines> parts_;                 // that are not finished, one after the other
    int first_ = 0, next_ = 0, last_ = 0;      // where the one in hand began, its next line to paint, and where that ends
    Lines fresh_;
    struct Touched {
        int piece = -1;
        GroundTouch at;
    };
    std::vector<Touched> touched_;             // of every texel in one row: which piece lies there or beside it. Empty: there are none
    // Of the lines that are kept:
    std::vector<uint16_t> bright_;             // of every texel,
    std::vector<float> highs_;                 // and how high it is, for that light
    std::vector<float> sums_;                  // red, green and blue of every pixel
    std::vector<float> lines_[3];              // how bright each pixel is, of the line before the one in hand, of that one and of the next
    uint16_t levels_[256] = {};                // a texel of the lighter qualities for each brightness (skin_texture.h)
    Pixels picture_;
#if defined(__3DS__)
    BandedPixels banded_picture_;
#endif
    GroundSkin skin_;
};

}  // namespace beyond
