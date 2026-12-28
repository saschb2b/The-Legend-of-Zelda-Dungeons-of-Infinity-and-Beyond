// The wood of everything that grows (plants.h): roots, trunks and their first boughs, and the posts of tubs. They never move.
//
// Its corners are packed like those of leaves, but say other things: where on the picture of the bark (bark_picture.h) they lie, measured around the wood and
// along it in pixels of the game, so that nothing is ever stretched, which way the wood goes there, how much moss it has and how high over the ground it
// is. Whoever moves, turns or stretches a plant asks here what that does to them.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/plants.h"
#include "view/vector.h"

namespace beyond {

enum class WoodKind : uint8_t {
    kBark,
    kCut,     // where somebody has sawn it: rings around the place 64, 64. Its `fold` is how far it is to the edge, and its `moss` how old the cut is
    kSoil,    // the damp ground that creeps up at it, and is not there at all where `there` is 0
    kFungus,  // a shelf of one, with zones around the place 64, 64
    kDark,    // inside of it, seen past an outline that is soft
    kBlade,   // of grass, which grows over the rim of that ground: across it from 64, from its root to its tip in `moss`, a quarter of its width in `high`,
              // how it bends in `fold`, and how light it is in `folded`
    kPlain,   // the same wood in a few large quads, for its shadow and for water that shows it (WoodStock::plain). It is not in the picture itself
};

struct WoodCorner {
    Vector at, normal{0, 0, 1}, along{0, 0, 1};  // the last one is the way along the wood
    double light = 1;                            // from above
    double around = 0, way = 0;                  // on the picture of the bark: at least 0, and at most a half and three quarters of kLongest
    double moss = 0;                             // from 0 to 1. On fungus how far out it is
    double high = 0;                             // over the ground. More than kHighest is the same
    double fold = kFarthest;                     // how far the next fold of the bark is, before it or behind it. More than this is the same
    double folded = 0;                           // and how deep that is there, from 0 to 1
    double there = 1;                            // below a half the wood of another strand lies over it
    bool is_knot = false;                        // Bark that has closed over an old wound: rings around the place 64, 64, others for each `folded`
    bool is_closed = false;                      // of a tall trunk with all its sides, below its boughs: nothing behind the tree shines through there
    WoodKind kind = WoodKind::kBark;
    BarkSort sort = BarkSort::kFurrowed;
    bool is_aloft = false;                       // It is a bough in a crown, which leans back in the picture as its leaves do (PlantCorner::high).

    static constexpr double kLongest = 128, kHighest = 3.5, kFarthest = 1.6;
    static constexpr double kHeart = 64;         // of rings
    static constexpr int kAloft = 50;            // what `high` is for all boughs in crowns
    Corner packed() const;
};

bool is_wood(const Corner& corner);
WoodKind kind_of_wood(const Corner& corner);
bool is_aloft(const Corner& corner);
void set_bark(std::vector<Corner>& wood, BarkSort sort);       // of everything there that is wood
void mirror_wood(Corner& corner);                              // from the east to the west. Its place has to be moved besides
void turn_wood(Corner& corner, double to_west);                // by so many degrees, as turn_plant does it
void stretch_wood(Corner& corner, double wide, double tall);   // what was made longer by that has more of the same bark
void number_wood(Corner& corner, int number, bool is_tall);    // of the plant: its bark begins somewhere else on the picture, that of a tall one only around it

// How high the wood of a tree of the forest stands over a place on the ground, so far from the middle of its trunk. 0 beside it. For one of a room:
// wood_over(trunk.wood, trunk.turned, x - trunk.x, y - trunk.y) with its Props::Trunk. Whoever is the first to ask for a variant waits until that has grown.
double wood_over(int variant, bool turned, double x, double y);

// In winter snow lies over the grass at its foot.
void clear_grass(std::vector<Corner>& wood);
// It is dark behind the upper end of a trunk (WoodMaker::add_dark). A crown that is narrow or has air in it would not hide that.
void open_top(std::vector<Corner>& wood);

// A short round stake with its bark, so thick from its middle, from its foot to its cut end. `seed` makes one differ from the next.
void add_stake(std::vector<Corner>& to, const Vector& foot, const Vector& top, double thick, int seed);

}  // namespace beyond
