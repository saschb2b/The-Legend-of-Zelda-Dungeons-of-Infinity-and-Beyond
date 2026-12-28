// One house in the town over the mines (mines_plan.h), as the game has them in the largest room of that floor: a low front of boards, plaster or bricks between
// squared timbers, panes with a cross in them, and a door that is made for dwarfs. One sees only its front.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/mines_plan.h"
#include "view/own_light.h"
#include "view/street_timber.h"

namespace beyond {

class MinesHouse {
public:
    // The street that it stands on
    struct Street {
        int number = 0;      // from below
        bool is_north = true, is_dark = false;  // Nothing but his lamp shows what is there.
        double front = 0;    // so far out of the wall stand the fronts of all its houses
        double light = 1;    // that is left up there
    };
    static constexpr double kTall = MinesPlan::kFront;       // up to the rock over the street
    static constexpr double kProud = 1.1;                    // so far its timbers stand out

    MinesHouse(StreetTimber& timber, const Street& street, OwnLight& shines) : timber_(timber), street_(street), shines_(shines) {}
    void add_lights(const MinesPlan::Lot& lot);    // what its panes and its lantern will light, before anything is there
    void build(const MinesPlan::Lot& lot);
    void hang_lantern(const MinesPlan::Lot& lot);  // once the rock beside it is there, or the prop that it hangs from
    void show_panes(const MinesPlan::Lot& lot);  // so high up is it that one sees only what those light

private:
    using Bay = MinesPlan::Bay;
    using Paint = Modeller::Paint;
    struct Panes {
        double left, right, low, high;
        double middle() const { return (left + right) / 2; }
    };
    enum Look { kBoards, kPlaster, kBricks };

    static Panes panes_of(const Bay& bay);
    double roll(int which, int salt) const;
    void joints(double left, double right, double low, double high, double out, const Paint& paint);  // what one sees between its boards or bricks
    void fill(double left, double right, double low, double high, int salt);
    void boards(double left, double right, double low, double high, int salt);
    void bricks(double left, double right, double low, double high, int salt);
    void around(const Bay& bay, int salt);
    void window(const Bay& bay, int salt);
    double strength() const;             // of the light behind a pane,
    double strength_of(int salt) const;  // and behind this one
    // One looks along a wall beside a room, so whatever a pane lit there would be a splinter: a door that is ajar, with light behind it. Its sill has light, and nothing else.
    bool is_aside() const { return !street_.is_north; }
    Dot place_of_lantern(const MinesPlan::Lot& lot) const;  // along the street, and out of the wall
    void light(const Panes& panes, double out, double strong);  // four panes that shine
    void door(const Bay& bay, int salt);
    double lantern_strength() const { return street_.is_dark ? 0.36 : 1; }
    void lantern(double x, double out);

    StreetTimber& timber_;
    const Street street_;
    OwnLight& shines_;
    int dice_ = 0;
    Look look_ = kBoards;
};

}  // namespace beyond
