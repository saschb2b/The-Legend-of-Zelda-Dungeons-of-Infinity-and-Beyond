// What rises over the walls of a hall (hall.h). The model of a room ends at the crown of its walls, as the game draws them, so one looks down into it as into a
// tray. Here its building goes on from there, a hand further back, until the picture ends. So one stands in the room.
//
// This file has what all floors share: where a storey can stand, how one bay of a wall follows the other, what each of them is over, and the end in the dark. What
// one sees there is the floor's own, in a file of its own (storey_castle.h), put together with the tools of storey_mason.h.
//
// It is only where nothing lies behind it that one has to see: in the north and at both sides, and never in the south. There the solid stone around the room
// goes on instead (wall_mass.h), and that is also what one sees where a floor ends further in than those at both sides stand. All that rises is drawn over the
// walls and hides nothing of the room.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/wall_frame.h"
#include "view/walls.h"

namespace beyond {

struct Hall;

struct UpperStorey {
    static constexpr double kBehind = 3;   // the crown of the wall below
    static constexpr double kNarrowest = 16;  // Nothing rises on a pier that has no room for more than that.
    static constexpr double kHigh = 280;   // over the floor: further up no window of the program ever looks
    static constexpr double kFades = 26;   // so far behind the low wall in the south the walls at the sides are lost in the dark,
    static constexpr double kGoesOn = 136;  // which goes on so much further: a wide window shows their feet there

    // A straight piece of it
    struct Run {
        WallFrame::Side side = WallFrame::kNorth;  // of the room
        double at = 0;                             // its face: a row of the room, or a column for one at a side
        double from = 0, to = 0;                   // along it, to the east or to the south
        double begins = 0, ends = 0;               // 1 in a corner where another one meets it, -1 around one, and 0 where it just ends
    };
    // What is at a wall below, the less important ones first
    struct Mark {
        WallFrame::Side side = WallFrame::kNorth;
        double at = 0, across = 0;  // along the wall, and where that is
        enum What : uint8_t { kNothing, kPillar, kLamp, kOpening, kWindow } what = kNothing;  // an opening is a door or a window of that wall, and a window a tall one
    };
    // From one column to the next
    struct Bay {
        double from = 0, to = 0, middle = 0;
        Mark::What over = Mark::kNothing;  // what it has below its middle, or in it for a tall window. One over a pilaster begins or ends there
    };
    // How they follow each other. One has every window and every door in its middle, and between two of them something stands over every pilaster.
    struct Rhythm {
        double wide = 25.5, least = 19;  // one of them, and the narrowest
        double window = 38;              // one with a tall window
        double niche = 8, pane = 12;     // half as wide as what is open in one of them, and as such a window,
        double pier = 4.5;               // and as what stands on a pilaster
        bool over_lamps = false;         // whether one has every lamp of the wall below in its middle, too
    };

    std::vector<Corner> corners;  // four for each quad, as those of bodies (solids.h). One part comes after the other, and each ends before this quad:
    int mass = 0;                 // what lies around the room, below all walls,
    int walls = 0;                // of what rises that which stands behind whatever goes by up there,
    int rear = 0;                 // of what lies around the room that right behind the low walls in the south, whose stones have feet that reach out below their edge,
    int quads = 0;                // what stands before that and all the rest,
    int moving = 0;               // and what goes by, around the place of its light (StoreyMoment).
    int mesh = 0;                 // the number in Graphics, once they are there
    std::vector<Run> runs;        // where it stands,
    double crown = 0;             // and how high the crown of the walls below is. Both are for what goes along it
    // Quads that belong to one run, in this order. What lies around the room belongs to none, but the foot of a wall at the side comes with it.
    struct Part {
        int first, last;
        size_t run;
    };
    std::vector<Part> parts;

    // A wall at a side is only seen by an eye that is on its side of the room. From behind it would hide the room, or that which one comes from. On the way to
    // another hall the eye goes over it. Close to it the pier at its southern end hides all of the wall but the frames of its doors, so it is gone before that.
    static constexpr double kOver = 24;
    static bool is_seen(WallFrame::Side side, double at, double eye, bool passes) {
        return side == WallFrame::kNorth || (side == WallFrame::kWest ? eye - at : at - eye) > (passes ? kOver : 0);
    }
    // Calls `draw(first, last)` for all quads from one to another that an eye over this column of the room sees.
    template <typename Draw>
    void each_seen(int from, int to, double eye, bool passes, Draw&& draw) const {
        for (const Part& part : parts) {
            if (part.last <= from || is_seen(runs[part.run].side, runs[part.run].at, eye, passes)) continue;
            if (part.first >= to) break;
            if (part.first > from) draw(from, part.first);
            from = part.last;
        }
        if (from < to) draw(from, to);
    }
};

// All that is known of a room to whoever builds its storey.
struct StoreySite {
    const Walls& walls;                    // of its upper floor, or the only ones. They are 34 high, or 56
    std::vector<UpperStorey::Run> runs;    // where it stands, those at the sides last
    std::vector<UpperStorey::Mark> marks;
    int kind = 0;                          // of the wall (Relief::wall_kind), for its stones (wall_paint)
    bool fine = true;                      // false for the lighter qualities: the same shapes from fewer faces
    bool is_dark = false;                  // The game keeps the room dark, so only his lamp shows what rises: no light from outside, and nothing that shines by itself
    uint32_t dice = 0;                     // for whatever shall not be the same in every room. They always fall alike for one, and are never those of the game

    StoreySite(const Walls& given, std::vector<UpperStorey::Mark> what, int wall_kind);
};

// Where it can stand.
std::vector<UpperStorey::Run> find_upper_runs(const Walls& walls);
// What lies between the columns along one of them, and none of these closer to its ends than a corner wants. A wall at a side that has nothing of its own has
// what is opposite.
std::vector<UpperStorey::Bay> lay_bays(const UpperStorey::Run& run, const std::vector<UpperStorey::Mark>& marks, const UpperStorey::Rhythm& rhythm);

// Builds one while the game goes on.
class StoreyBuilder {
public:
    StoreyBuilder(StoreySite site, const Hall& hall) : site_(std::move(site)), hall_(hall) {}
    static constexpr float kTakes = 500;  // one step, in thousandths of a millisecond on a PC (spare_time.h)
    bool step();                          // a portion. False: all of it is there
    UpperStorey take() { return std::move(storey_); }

private:
    enum Stage { kMass, kWalls, kOrder, kRest, kDone };
    int count() const { return static_cast<int>(storey_.corners.size() / 4); }
    void add(void (*build)(const StoreySite& site, std::vector<Corner>& to));  // as Hall::Build
    void lose_in_the_dark(size_t from);

    const StoreySite site_;
    const Hall& hall_;
    UpperStorey storey_;
    Stage stage_ = kMass;
    int part_ = 0;   // of what rises,
    int rises_ = 0;  // and the first face of that
};
UpperStorey build_upper_storey(const StoreySite& site, const Hall& hall);  // all at once

}  // namespace beyond
