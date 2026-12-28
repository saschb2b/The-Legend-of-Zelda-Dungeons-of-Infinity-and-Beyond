// Grows the wood of one tree of the forest (wood.h) from its plan (wood_plans.h): its strands (wood_form.h) get a skin (wood_skin.h), every spot of that
// learns where on the bark it lies, how much light it has and how much moss, and the ground around them gets dark and damp. It takes some milliseconds
// and is made in small steps.
#pragma once

#include <cstddef>
#include <vector>

#include "view/leaves.h"
#include "view/plants.h"
#include "view/vector.h"
#include "view/wood.h"
#include "view/wood_form.h"
#include "view/wood_plans.h"
#include "view/wood_skin.h"

namespace beyond {

class WoodMaker {
public:
    // `is_rough`: see WoodStock
    WoodMaker(const Tree& tree, int variant, const PlantSight& sight, bool is_rough = false);
    // Makes a little more of it. False when all of it is there.
    bool step();
    // Four corners for each quad, from the back to the front, where the lower left corner of the tree's picture is at 0
    std::vector<Corner> take() { return placed(quads_); }
    std::vector<Corner> take_plain() { return placed(plain_); }  // and the same wood in a few large ones (WoodKind::kPlain)

private:
    struct Bend {
        Vector at;
        double thick = 1;
    };
    struct Like {               // how a strand is made of its line
        Vector up;              // where its upper side is at first
        double folded = 0;      // how deep its bark folds,
        double ridged = 0;      // and how high it has ridges
        double tall = 0;        // so much higher than wide it is where it leaves the trunk
        double soft = 1;
        bool is_knot = false;   // see Start
        double light = 1;       // how much of the light from above it gets
    };
    struct Spot {               // what else is known of one of the skin
        double light = 1, moss = 0;
        WoodForm::Place place;  // on its own strand
    };
    struct Quad {
        double depth;
        Corner corners[4];
    };

    Vector heart(double up) const;  // the middle of its trunk, so high over the ground
    double own(int which) const;    // a number from 0 to 1 that stays the same
    double own(int which, double least, double most) const { return least + (most - least) * own(which); }

    void add_trunk();
    void add_root(const Root& root, int number);
    void add_branch(const Branch& branch, int number);
    void add_burl(double turn, double up, double thick);
    void add_far_side();
    void add_strand(const std::vector<Bend>& bends, const Like& like);

    double shade_of_crown(const Vector& at) const;
    Spot spot_of(const WoodSkin::Spot& at) const;
    void cover(const WoodSkin::Quad& quad);
    void ring(WoodCorner& corner, size_t strand, const WoodForm::Place& place) const;
    void lay(WoodCorner (&corners)[4]) const;
    void add_ground(int row);
    void add_grass(const Vector& from, double wide, const double (&around)[4]);
    void add_blade(const Vector& root, int number, double high, double light);
    void add_tufts();
    double mound_at(const Vector& at) const;
    void add_dark();
    void add_core();
    void add_plain();
    void add(double depth, const WoodCorner (&corners)[4]) { quads_.push_back({depth, {corners[0].packed(), corners[1].packed(), corners[2].packed(), corners[3].packed()}}); }
    std::vector<Corner> placed(std::vector<Quad>& quads) const;

    // What else is on it (wood_guests.cpp)
    void add_guests();
    void add_vine(const Guests::Vine& vine, int number);
    void add_shelf(const Guests::Shelf& shelf, int number);
    void add_fallen(const Guests::Fallen& fallen, int number);
    void add_leaf(Leaves& leaf);
    Vector find_side(double turn, double up) const;   // the skin at this height, as one sees it from there,
    Vector find_top(double turn, double far) const;   // and what lies uppermost at this place, wood or the ground
    double light_at(const Vector& at, const Vector& normal) const { return form_.open(at, normal) * shade_of_crown(at); }

    const Tree tree_;
    const TreePlan& plan_;
    const int seed_;
    const bool is_low_, is_around_, is_rough_;
    const Vector eye_;
    const double top_;
    WoodForm form_;
    struct Start {  // where the bark of a strand begins on its picture
        double around = 32, way = 0;
        bool is_knot = false;  // Its bark lies in rings (ring).
        double light = 1;
    };
    std::vector<Start> starts_;
    struct End {     // of a root: where it begins to go into the ground, and to which side
        Vector at;
        double turn;
    };
    std::vector<End> ends_;
    WoodSkin skin_;
    std::vector<Spot> spots_;
    std::vector<WoodSkin::Quad> net_;
    std::vector<Quad> quads_, plain_;

    // How far it has come
    int row_ = 0;
    size_t covered_ = 0;
    bool is_found_ = false, has_guests_ = false;
    std::vector<double> soil_;    // how far the wood is from the corners of its last row
};

}  // namespace beyond
