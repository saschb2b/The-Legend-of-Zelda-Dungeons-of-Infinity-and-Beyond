// The shapes of the trees around the title's two rooms: no two that stand beside each other are the same. Each is put together of a few round
// crowns like those of the game's trees (crowns.h) and the boughs that carry them. Those that are far away are whole groups with fewer and
// larger leaves.
//
// Plain data, so it can be tested by itself.
#pragma once

#include <array>
#include <vector>

#include "draw/graphics.h"
#include "view/forest_trees.h"
#include "view/plants.h"
#include "view/vector.h"

namespace beyond {

// The crowns of which they are made, seen by the title's camera. The last ones are whole crowns of the forest's other trees (forest_trees.h), of which there is one each.
enum class LobeKind : uint8_t { kLarge, kSmall, kFar, kWhole };
constexpr int kLobeVariants = 3, kLobeKinds = static_cast<int>(LobeKind::kWhole) + kForestKinds - 1;
inline LobeKind whole_crown(ForestKind kind) { return static_cast<LobeKind>(static_cast<int>(LobeKind::kWhole) + static_cast<int>(kind) - 1); }
inline bool is_whole(LobeKind kind) { return kind >= LobeKind::kWhole; }
inline int variants_of(LobeKind kind) { return is_whole(kind) ? 1 : kLobeVariants; }
Tree lobe_tree(LobeKind kind);
std::vector<Corner> grow_lobe(LobeKind kind, int variant, const PlantSight& sight);
// A trunk that goes straight up, with its roots. The boughs of a tree are the same, made much thinner, so their own quads are larger.
enum class StemKind : uint8_t { kTrunk, kBough, kPlain };  // the last one is only for shadows and water (WoodKind::kPlain)
std::vector<Corner> grow_stem(const PlantSight& sight, StemKind kind = StemKind::kTrunk);
bool prepare_stem(const PlantSight& sight, StemKind kind);  // a little of that. False when it can be had at once
constexpr double kStemWide = 11, kStemHigh = 40;

struct Lobe {
    float across = 0, toward = 0, up = 0;  // its widest place, from the foot of the tree: to the east, to the south and above it
    float radius = 0, stretch = 1;         // and how much higher than wide it is
};
struct GroveLook {
    static constexpr int kMost = 5;
    Lobe lobes[kMost];
    float stem = 0;                        // how wide its trunk is. 0: none
    bool far = false;
    ForestKind tree = ForestKind::kRound;  // Otherwise each of its crowns is that of such a tree.
    int count() const;
    LobeKind kind(const Lobe& lobe) const { return tree != ForestKind::kRound ? whole_crown(tree) : far ? LobeKind::kFar : lobe.radius > 21 ? LobeKind::kLarge : LobeKind::kSmall; }
    double wide() const;                   // so far it reaches to both sides,
    double high() const;                   // and so high
    // Its trunk and the boughs, each from the ground up to the middle of a crown.
    struct Stem {
        double wide, high, aside;
        bool is_bough = false;
    };
    std::vector<Stem> stems() const;
};
// Those that only a forest has stand at both ends, so that the land around a village can take the ones between them (horizon.cpp).
enum LookNumber : uint8_t {
    kWillowTree, kOldestTree, kLimeTree, kFirTree, kOakTree, kOwnTree, kYoungTree, kSlimTree, kArmedTree, kLeaningTree, kStoreyTree, kThicket,  // near
    kFarThree, kFarTwo, kFarPair, kFarHigh, kFarRound, kFarThicket, kFarBroad, kFarFirs,
    kGroveLooks
};
extern const GroveLook kGroveLook[kGroveLooks];
LookNumber look_of(ForestKind kind);
// How much lighter such a tree is than others, from -1 to 1. That is also how olive it is (GroveTree::tone).
double tone_of(ForestKind kind);

// A place of such a tree in the picture that the camera of `sight` has of it: to the right of its foot, above it, and how much nearer.
struct SightPlace {
    double across = 0, above = 0, near = 0;
};
inline SightPlace seen_from(const PlantSight& sight, const Vector& at) { return {at.x, at.z * sight.sine - at.y * sight.cosine, at.y * sight.sine + at.z * sight.cosine}; }
inline Vector placed_by(const PlantSight& sight, const SightPlace& at) {
    return {at.across, at.near * sight.sine - at.above * sight.cosine, at.near * sight.cosine + at.above * sight.sine};
}
// How far a tree reaches to both sides in that picture, for every pixel of its height.
class Silhouette {
public:
    Silhouette() { rows_.fill({}); }
    // A leaf, or a piece of bark: all that lies between its corners, four of them
    void add(const SightPlace (&corners)[4]);
    void add(const std::vector<Corner>& corners, const Matrix& place);  // and all of a mesh that is drawn there
    struct Span {
        float left = 1e6f, right = -1e6f;  // nothing
    };
    Span between(double low, double high) const;
    double bottom() const;
    double top() const;

private:
    static constexpr int kBelow = 40;  // under its foot
    std::array<Span, 320> rows_;
};

// How near the surface of a look is at a place of that picture: a net with these depths keeps its shape for a camera that passes.
double nearness_of(const GroveLook& look, const PlantSight& sight, double across, double above);

// How much light gets to a leaf of this crown of a tree, for models of it: it is light at its top and nearly black at its foot, so that it
// stands before the next one, and what hangs over a leaf takes light away.
double light_in(const GroveLook& look, int lobe, const Vector& at);
double light_at(double part);  // so far up in a tree, from 0 at its foot to 1
void darken(Corner& corner, double light);  // of a plant (plants.h)

}  // namespace beyond
