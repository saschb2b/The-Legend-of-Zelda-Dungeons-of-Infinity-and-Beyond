// Single leaves and blossoms, of which everything is made that grows (plants.h). Whoever makes a plant adds them in any order and gets them
// from the back to the front.
#pragma once

#include <vector>

#include "view/plants.h"
#include "view/vector.h"
#include "view/wood.h"

namespace beyond {

constexpr Vector kPlantEye{0, 0.559, 0.829};       // the way to the camera, for what stands upright
constexpr Vector kPlantLight{-0.45, 0.20, 0.87};   // and that to most of the light

// 0 up to `from`, 1 after `to`, and softly from one to the other
inline double softly(double from, double to, double x) {
    const double part = std::clamp((x - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

class Leaves {
public:
    static constexpr double kWide = 0.74;  // a leaf, of its length
    explicit Leaves(const Vector& eye = kPlantEye) : eye_(eye) {}

    // `like` has what all of its corners share. `down` is the way from its root to its tip, and `normal` the one in which it faces.
    struct Leaf {
        PlantCorner like;
        Vector root, down, normal;
        double long_by = 5, wide = kWide;
        double thick = 0.5;    // how far it stands out
        double stiff = 0.78;   // how much less its root moves than its tip
    };
    void add(const Leaf& leaf);
    void add(const Leaf& leaf, double depth);  // for whoever knows better what lies over what
    // Petals around `middle`, seen from where they face. `nearer` moves something to the front in the order.
    void add_blossom(PlantCorner like, const Vector& middle, const Vector& normal, double half, double nearer = 0) { add_round(like, middle, normal, half, nearer, 0.45); }
    void add_berries(PlantCorner like, const Vector& middle, const Vector& normal, double half, double nearer = 0);
    // A clump of snow on a plant, whose skin faces that way. Many of them over each other look like one cushion.
    void add_clump(PlantCorner like, const Vector& middle, const Vector& normal, double half, double nearer = 0);
    void add_clod(const PlantCorner& like, const Vector& middle, const Vector& normal, double half) { add_round(like, middle, normal, half, 0, 0.45); }  // of earth
    // The dark between leaves: a disc that faces the eye
    void add_dark(PlantCorner like, const Vector& middle, double wide, double nearer);
    // The same for an eye that goes around (all_around.h): three discs through each other, so far to all sides of `middle`, up and down. They have to end well inside
    // of the leaves, or one sees them as a ball.
    void add_core(PlantCorner like, const Vector& middle, double wide, double up, double down);
    // Any quad, whose corners go around it, and one of a bough between them.
    void add(double depth, const PlantCorner (&corners)[4]);
    void add(double depth, const WoodCorner (&corners)[4]);

    size_t count() const { return quads_.size(); }
    std::vector<Corner> take();

private:
    void add_round(const PlantCorner& like, const Vector& middle, const Vector& normal, double half, double nearer, double cup);  // `cup`: how far its edges face outwards

    const Vector eye_;
    struct Quad {
        double depth;  // how close to the eye
        Corner corners[4];
    };
    std::vector<Quad> quads_;
};

}  // namespace beyond
