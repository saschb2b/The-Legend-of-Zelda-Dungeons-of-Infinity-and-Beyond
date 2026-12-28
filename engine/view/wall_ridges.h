// What closes the tops of walls that stand between two floors. Along the middle of such a wall the game draws a pale strip, which every kind of
// dungeon has in a form of its own, and on a thick one a pale line around its ceiling. Both lie on what the crowns of the wall's sides leave free
// and rise a little over those. Without them it would look like a trench. Where stones are laid smoothly that strip is a row of long slabs as level as
// the crowns, between two dark joints. What looks to the north is low, and nobody sees it. There the ledge of the wall's crown goes on along the
// edge of the top, from one corner to the other.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/walls.h"

namespace beyond {

class WallRidges {
public:
    // A tile has three pieces both ways, which end where crowns and the outer edges of tops do.
    static constexpr int kPieces = 3;
    static double line_of(int piece);      // where one begins, in pixels
    static int piece_at(double place);

    // The last ones are like the rest of the wall's top: what lies within the line of a thick one, what closes a gap without a bar, which has no joints,
    // the slabs of a level one, and the joint beside those.
    enum Sort : uint8_t { kSide, kTop, kLedge, kRoofing, kFilling, kSlab, kJoint };
    struct Spot {
        double x = 0, y = 0, rise = 0;     // on its tile, in pixels, and over the top of the wall
        double along = 0, beside = 0;      // from 0 to 1 on its stone, whose edge is in the middle
    };
    struct Face {
        Sort sort = kTop;
        Spot at[4];                        // north west, north east, south west and south east
        double chance = 0;                 // from 0 to 1, the same for all of a stone
    };

    // `kind` is that of the dungeon.
    void find(const Walls& walls, int kind);
    static bool between_crowns(const Walls& walls, int column, int down);
    bool is_there(int across, int down) const { return piece(across, down) >= kRidge; }
    bool has(int column, int row) const;   // whether something lies on that tile
    std::vector<Face> faces(int column, int row) const;

    struct Form;                           // how a bar is built

private:
    // The edge of the wall, a crown, a low wall, a bar or a thick top, the northern edge of one, and what is left between the crowns beside that
    enum Piece : uint8_t { kNone, kCrown, kLow, kRidge, kBrink, kGap };
    // The bar over a tile, whose edges are that far from the tile's own one. Around corners it has none.
    struct Bar {
        const Form* form;
        bool level = false, straight = false, thick = false;
        int tiles = 0;                     // how long it is
        double from = 0, to = 0, middle = 0;
    };
    // Such a northern edge, in pixels from the first column on. At its corners its inner side is shorter or longer.
    struct Rim {
        struct End {
            double edge = 0, inner = 0;
            bool turns = false;            // the ledge goes on to the north there
        };
        int row = 0;
        End first, last;
    };

    static Piece find_piece(const Walls& walls, int across, int down);
    Piece piece(int across, int down) const;
    void find_rims(const Walls& walls);
    Rim::End end_rim(const Walls& walls, int column, int row, int side);
    double reach() const;
    bool has_ridge(int column, int row) const;
    bool is_thick(int column, int row) const;
    Bar bar_of(int column, int row) const;
    void add_level(int column, int row, Piece which, std::vector<Face>& faces) const;
    void add_bar(int column, int row, std::vector<Face>& faces) const;
    template <typename Far>
    static void lay(int column, int row, const Bar& bar, std::vector<double> across, std::vector<double> down, const Far& far_at, std::vector<Face>& faces);
    void add_rim(const Rim& rim, int column, std::vector<Face>& faces) const;

    int width_ = 0, height_ = 0, kind_ = 0;  // in tiles
    std::vector<Piece> pieces_;
    std::vector<Rim> rims_;
};

}  // namespace beyond
