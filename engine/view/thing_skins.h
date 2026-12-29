// The skins of things that are solid (solid_things.h): pots, blocks and whatever else belongs to the world like its walls.
//
// They have pictures of their own in the game, so nobody knows what they look like before one of them is seen. Then it is drawn once more, as its
// sprites are, without the light of its room: a thing must not look different because it was seen first in the dark. That is read back in the next
// picture, its skin is painted (skin_painter.h), and all others that look the same share it. Their black lines go away, too (outlines.h). The
// picture stays the one that the game draws in this moment, only every pixel of a line shows the one that it belongs to.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/kept_cells.h"
#include "view/outlines.h"
#include "view/shader_set.h"
#include "view/skin_painter.h"
#include "view/solid_things.h"

namespace beyond {

class ThingSkins {
public:
    ThingSkins(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void open(int fine, bool is_small);  // the same as for the rooms (skins.h)
    void close();

    // Gives all of them a place on the canvas with the flat pictures, which is the target, and draws them there without their lines.
    void lay(std::vector<Stand>& stands, SolidThings& bodies, const TiltedCamera& camera, bool flat_kept = false);
    // Their skins on a canvas that is laid out like that part of the other one, if anything has changed there.
    void draw(int canvas);

private:
    struct Look {
        uint64_t mark = 0;          // of what is drawn
        int width = 0, height = 0;
        int skin = 0, ways = 0;     // textures. The second one says for every pixel which one it shows, and is 0 if that is always itself
        int columns = 0, rows = 0;  // of cells on the first one
        int64_t worn = 0;           // the last picture in which something had it
        bool fits(const Area& cell) const { return width == cell.width && height == cell.height; }
    };
    // Which thing has which one
    struct Worn {
        int instance = 0, piece = 0, look = 0;
    };
    struct Place {
        int look = kSquares;
        Area cell;
        bool operator==(const Place& other) const {
            return look == other.look && cell.x == other.cell.x && cell.y == other.cell.y && cell.width == other.cell.width && cell.height == other.cell.height;
        }
    };
    struct Unknown {
        uint64_t mark = 0;
        Area cell;
        uint8_t matter = 0;
        bool is_bare = false;          // the thing has no other skin until then
        std::vector<uint32_t> pixels;  // as it is drawn
    };
    static constexpr int kSquares = -1, kSmooth = -2;  // not known yet, and painted by this view
    int look_of(const Stand& stand);
    void draw_new(const std::vector<Stand>& stands, const SolidThings& bodies);
    void read_new(const std::vector<Stand>& stands);
    void paint_next();
    void paint(const Unknown& unknown);
    void keep(const Look& look);
    void remove_looks();

    Graphics& graphics_;
    const ShaderSet& shaders_;
    std::unique_ptr<SkinPainter> painter_;
    Outlines outlines_;
    int drawn_ = 0;                      // the canvas with their pictures as the game draws them,
    int bare_ = 0;                       // and one with those that are new, as their sprites are
    int squares_ = 0;                    // the skin of a tile that changes nothing
    std::vector<Look> looks_;
    std::vector<Worn> worn_, before_;    // in this picture, and in the one before
    int64_t picture_ = 0;
    struct FlatPlace {
        Area cell;
        uint64_t picture = 0;
        int ways = 0;
        bool operator==(const FlatPlace& other) const {
            return cell.x == other.cell.x && cell.y == other.cell.y && cell.width == other.cell.width && cell.height == other.cell.height && picture == other.picture && ways == other.ways;
        }
    };
    std::vector<Place> places_, shown_;  // in this picture, and on the canvas of skins
    std::vector<FlatPlace> flat_places_; // what is currently laid on the canvas of flat pictures
    std::vector<Unknown> new_, last_;    // in this picture, and in the one before,
    std::vector<Unknown> read_;          // and those that only wait for their skin
    KeptCells kept_;                     // what lies on the first canvas
    bool is_small_ = false, is_new_ = true;
};

}  // namespace beyond
