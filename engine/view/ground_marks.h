// What has happened on a floor, as if the painter of floors (ground_painter.h) had known of it: soot, frost and the wet spot that it becomes, prints of
// wet boots, his steps in old dust, the stubble of a bush, crumbs, and pieces of what broke. A mark changes texels of a ground that is painted already, so it costs nothing once it lies there.
// kept_marks.h says which marks there are.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "core/png.h"
#include "view/ground_paint.h"
#include "view/ground_painter.h"
#include "view/grit.h"

namespace beyond {

// Pixels of a room's ground, the last ones not among them.
struct GroundArea {
    int left = 0, top = 0, right = 0, bottom = 0;

    int width() const { return right - left; }
    int height() const { return bottom - top; }
    bool any() const { return left < right && top < bottom; }
    bool meets(const GroundArea& other) const { return left < other.right && other.left < right && top < other.bottom && other.top < bottom; }
    GroundArea with(const GroundArea& other) const;    // both of them, and what lies between
    GroundArea within(int width, int height) const;    // only what a ground of this size has
};

struct GroundMark {
    // In this order they lie over each other.
    enum Kind : uint8_t { kStep, kSoot, kPrint, kFrost, kStubble, kCrumbs, kPiece };
    // Of a piece: a plate of something fired, a stone with edges, a leaf, a thin one of wood, and the two halves of an arrow
    enum What : uint8_t { kPlate, kChip, kLeaf, kStick, kPoint, kFeathers };

    Kind kind = kSoot;
    What what = kPlate;
    uint8_t seed = 0;                 // tells it from others of its kind
    bool is_thrown = false;           // Of soot: by a blast, in rays
    float x = 0, y = 0;               // its middle, in pixels from the corner of the room
    float size = 8;                   // so far from there it reaches. Of a piece, a print or a step half of its length
    float much = 1;                   // how much of it is there, from 0 to 1. Of a step: how much dust lies around it
    float melted = 0;                 // of frost: at 1 all of it is water, and at 2 that has dried, too
    float turn = 0;                   // of a piece, a print or a step, in radians
    Paint colour, other;              // of a piece, of crumbs and of stubble, without any light on them
    GroundStyle::Dust dust;           // and what a step takes away

    GroundArea area() const;          // all that it changes
};

// The crumbs of something that broke are one mark. Where each of them lies follows from its number and from the seed of the mark alone, so whoever lets them fly
// lets them come down at these very places (effects_left.cpp).
struct Crumb {
    static constexpr int kLeast = 10, kMost = 20;
    float x = 0, y = 0;                // from the middle of the mark, in parts of its size
    float size = 0.4f;                 // half as wide as it is, in pixels
    float bright = 1;
    bool is_other = false;             // It has the other colour of the mark.

    static int count(uint8_t seed) { return kLeast + seed % (kMost - kLeast + 1); }
    static Crumb of(uint8_t seed, int number);
};

// How far a stain reaches to all sides, and how it breaks up there
struct SootEdge {
    static constexpr int kWays = 128;
    float far[kWays] = {}, torn[kWays] = {};

    void find(const GroundMark& mark);
    // How much soot of it lies at a place where nothing is known of the ground (wall_soot.h), from 0 to 1
    float much_at(const GroundMark& mark, float x, float y) const;
};

// A flower of ice: six arms, and branches on them that stand off as the arms do.
struct IceFlower {
    float x = 0, y = 0;                // its middle, in pixels from that of the frost
    float size = 1;                    // how long its arms are
    float across = 1, down = 0;        // where the first one points to

    // So deep a place lies within its lines, which are `line` wide to each side, in pixels. Below 0 it is outside.
    float depth_at(float right, float below, float line) const;
};

class MarkPainter {
public:
    // The grit has to stay.
    explicit MarkPainter(const Grit& grit) : grit_(grit) {}

    // How some rows of a ground look with these marks, that are given in the order in which they lie there. `picture` and `skin` are those of the
    // ground without any (ground_painter.h). Texels that no mark changes come out as they were.
    struct Result {
        GroundArea area;
        std::vector<uint8_t> picture;  // four bytes for a pixel. Their alpha is how much the ground covers, as the graphics processor wants it
        std::vector<uint8_t> skin;     // four for a texel,
        std::vector<uint16_t> small;   // or in the lighter qualities two
        const void* texels() const { return small.empty() ? static_cast<const void*>(skin.data()) : small.data(); }
    };
    void begin(const GroundArea& area, int fine, bool is_small, Result& to) const;
    // From one row of that to another
    void paint(const Pixels& picture, const GroundSkin& skin, const std::vector<GroundMark>& marks, int first, int last, Result& to);

private:
    struct Laid {
        const GroundMark* mark;
        GroundArea area;
        SootEdge edge;
        float across = 1, down = 0;    // the way it runs
        IceFlower flowers[14];         // of frost
        int flower_count = 0;
        Crumb crumbs[Crumb::kMost];
        int crumb_count = 0;
    };
    void take(const GroundMark& mark);
    static void grow(const GroundMark& mark, Laid& laid);
    void read(const Pixels& picture, int left, int top, int width, int height);
    void lay(const Laid& laid, const GroundPlace& here, GroundTexel& texel);
    void lay_soot(const Laid& laid, const GroundPlace& here, GroundTexel& texel);
    void lay_step(const Laid& laid, const GroundPlace& here, GroundTexel& texel);
    void lay_print(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const;
    void lay_frost(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const;
    void lay_stubble(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const;
    void lay_crumbs(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const;
    void lay_piece(const Laid& laid, const GroundPlace& here, GroundTexel& texel) const;

    const Grit& grit_;
    std::vector<Laid> laid_;           // of the present rows
    std::vector<Paint> before_, sums_;  // of every pixel, and of some around them
    std::vector<uint8_t> is_there_, is_changed_;
    std::vector<float> more_, high_;   // of every texel: how much brighter it is than before, and how much higher
    float soot_ = 0;                   // that lies already where one is being laid,
    float trodden_ = 0;                // how much of the dust is gone there,
    Paint dusty_;                      // and how that place was before the first step,
    float level_ = 0;                  // and how high
    std::vector<uint8_t> bytes_;       // and the other three of its skin
};

}  // namespace beyond
