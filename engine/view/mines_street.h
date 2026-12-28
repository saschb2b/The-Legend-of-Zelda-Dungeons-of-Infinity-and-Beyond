// Builds one street of the town over the mines (mines_plan.h). It is cut into the mountain: boulders stand between its houses and a little before them, props carry the
// rock over it, and that hangs out and has the next street on its back. In the north it is a track, ties on beaten earth with rails for a cart, and at the sides a walk
// of planks. Along the edge of the lowest one lies the squared beam with its grooves that the game has along every edge there. In a corner of the room the rock comes
// forward up to the edge, and the track goes into a tunnel there (mines_mouths.cpp).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/mines_boulders.h"
#include "view/mines_house.h"
#include "view/mines_plan.h"
#include "view/own_light.h"
#include "view/street_timber.h"
#include "view/upper_storey.h"

namespace beyond {

class MinesStreet {
public:
    static constexpr double kRails[2] = {-9.6, -4.1}, kRailTop = 2.0;  // out of the wall, and over the earth
    static constexpr double kMouth = 20.5;   // So high is a tunnel into which they go.
    static constexpr double kSpring = 15;    // So far behind the edge of the wall below a fall comes out of the rock (Hall::springs).

    MinesStreet(const StoreySite& site, const UpperStorey::Run& run, const MinesPlan& plan, int number, std::vector<Corner>& to);
    // What stands behind a cart on the lowest one, in the order in which it is drawn. Each part has the light of all.
    enum Part { kGround, kHouses, kRock, kThings, kParts };
    void build(Part part);
    void build_before();  // and what stands before it
    void build_piers();   // the rock in the corners, before all streets
    void build_mouths();  // and what stands before that where the track goes into it, before the streets at the sides, too
    void show_panes();    // high up, where one sees only what those light

private:
    using Lot = MinesPlan::Lot;
    using Paint = Modeller::Paint;

    static ModelSpace space_of(const StoreySite& site, const UpperStorey::Run& run, int number);
    bool is_north() const { return plan_.is_north; }
    bool is_fine() const { return timber_.is_fine(); }
    bool is_hardly_seen() const { return !is_north() && number_ > (is_simple_ ? 0 : 1); }  // only by a wide window, and almost in the dark
    double front() const { return MinesPlan::front_of(is_north(), number_); }
    double edge() const { return MinesPlan::edge_of(is_north(), number_); }
    double roll(int which, int salt) const;
    const MinesPlan::Street& street() const { return plan_.streets[static_cast<size_t>(number_)]; }
    bool has_goods(const Lot& lot) const;
    struct Hollow {
        double middle, half, high;
    };
    Hollow hollow_in(const Lot& lot) const;  // for what stands there. None: it is 0 wide

    void lay_ground(double left, double right);
    void build_houses();
    void build_rock(double left, double right);
    void build_things(double left, double right);
    void lay(const Boulders& boulders, const Boulders::Place& place);
    void rock(double left, double right, int dice, const Lot* lot = nullptr);
    void brow(double left, double right);
    void pier(double corner, double inner);
    void prop(double x);
    void spring(const Lot& lot);
    void bank(double left, double right, double back);
    void goods(const Lot& lot);
    void cask(double x, double out);
    void barrel(double x, double out);
    void logs(double x, double out, int rows);
    void earth(double left, double right);
    int count_pieces(double left, double right) const;
    void planks(double left, double right);
    void track(double left, double right);
    void lay_track(double left, double right);
    void edge_beam(double left, double right);
    void lay_edge();
    double before_mouth(const Vector& at) const;
    StreetTimber across_mouth(double corner, double way) const;
    void post_at_mouth(double corner, double way, bool is_near);
    void mouth(double corner, double way);  // of a tunnel: from that corner of the room it goes on against this way
    void darken_inside(size_t first);
    void darken_into(size_t first, double front, double deep);  // less light, the further it is behind this
    void darken_up(size_t first);                                // and the further it is up

    const MinesPlan& plan_;
    const int number_, seed_;
    const bool is_dark_, is_simple_;  // for the lighter qualities
    const int meets_track_;           // Of a side: at this end, -1 the left one and 1 the right one, the track of the north goes into the rock. 0: at none
    std::vector<Corner>& to_;
    StreetTimber timber_;
    OwnLight shines_;
    MinesHouse house_;
};

}  // namespace beyond
