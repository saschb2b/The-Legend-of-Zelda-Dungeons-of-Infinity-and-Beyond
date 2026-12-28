// Pictures between the last two steps of the game, for a display that is faster than that. The game and its scripts know nothing of them: the view puts
// them together from what it has kept of both steps.
//
// Such a picture never lies beyond the newer step. So nobody goes into a wall and comes out again. What jumps does not glide: whatever is new or gone,
// and what has come further than anything goes in one step. Drawings are those of the newer step and are not mixed.
//
// This moves whoever stands in the rooms, the camera, and what a moment shows there. Lamps and effects do it by themselves (their look_back).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/heroes.h"
#include "view/stage.h"
#include "view/things.h"
#include "view/turn.h"

namespace beyond {

class Between {
public:
    explicit Between(const Graphics& graphics) : graphics_(graphics) {}

    // The next step has nothing in common with this one.
    void clear();
    // Those of a step, still in the order in which the game draws them: which piece of its thing is each of them?
    static void number(std::vector<Stand>& stands);
    // They are in their last order now. How far has everything come in one of the steps since the last time? False if the camera was put somewhere else.
    bool learn(const std::vector<Stand>& stands, const TiltedCamera& camera, const Stage& stage, int passed);

    // Everything is where it was so many steps before the newest one, less than 1. With 0 it is where the game has it again.
    void look_back(float early, std::vector<Stand>& stands, TiltedCamera& camera);
    const Stage& stage() const { return stage_; }  // as it was then
    // So far this hero still has to go from there.
    struct Way {
        double across = 0, down = 0, up = 0;
        double lifted = 0;  // of that, what he lifts comes over its place on the floor
        double rises = 0, parts = 0;  // and so much higher something else gets above its place there, and for its shadows (Stand::Touch)
    };
    const Way& left_for_player(int hero = 0) const { return left_[static_cast<size_t>(hero)]; }
    size_t memory() const;

private:
    struct Known {                // a stand of the last step
        int instance = 0, piece = 0, level = 0, hero = -1;
        const ThingType* type = nullptr;
        uint64_t picture = 0;     // what it draws, 0 if nobody can say,
        double left = 0, top = 0;      // and where that begins
        double x = 0, y = 0;           // the game's place of it
        double middle = 0, foot = 0, aside = 0, row = 0, z = 0;
        double air = 0, parted = 0;    // Stand::Touch
        Turn turn;
        double in_hands = 0, opened = 0;
    };
    Known describe(const Stand& stand) const;
    static Way way_between(const Known& last, const Known& now, int steps, double furthest);
    template <class Point>
    bool is_step(const Point& last, const Point& now) const;
    bool goes_with_players() const;

    const Graphics& graphics_;
    std::vector<Known> known_, last_;
    std::vector<Way> ways_;       // of the stands, in their order
    struct Kept {
        Spot spot;
        Turn turn;
        double in_hands = 0, opened = 0;
        double y = 0, air = 0, parted = 0;  // Stand::Touch
    };
    std::vector<Turn> turns_;     // how they were turned,
    std::vector<double> hands_;   // how far he had them in his hands,
    std::vector<double> opened_;  // and how many steps chests had been open
    std::vector<Kept> kept_;      // where they are, and how they are turned now
    TiltedCamera camera_, last_camera_;
    Stage newest_, last_stage_, stage_;
    bool has_last_ = false, is_back_ = false;
    int passed_ = 1;
    std::array<Way, Heroes::kMost> left_;  // of each hero
};

}  // namespace beyond
