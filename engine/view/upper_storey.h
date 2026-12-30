// What rises over the walls of a hall (hall.h). The model of a room ends at the crown of its walls, as the game draws them, so one looks down into it as into a
// tray. Here its building goes on from there, a hand further back, until the picture ends. So one stands in the room.
//
// This file has what all floors share: where a storey can stand, how one bay of a wall follows the other, what each of them is over, and the end in the dark. What
// one sees there is the floor's own, in a file of its own (storey_castle.h), put together with the tools of storey_mason.h.
//
// It is only where nothing lies behind it that one has to see: in the north and at both sides, and never in the south. There the solid stone around the room
// goes on instead (wall_mass.h), and that is also what one sees where a floor ends further in than those at both sides stand. All that rises is drawn over the
// walls and hides nothing of the room. Only a house has all four walls for an eye behind the player (Hall::closes): that stands in the room as he does.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/lamps.h"
#include "view/leaning.h"
#include "view/model_pieces.h"
#include "view/vector.h"
#include "view/wall_frame.h"
#include "view/walls.h"

namespace beyond {

struct Hall;
struct RoomTiles;

struct UpperStorey {
    static constexpr double kBehind = 3;   // the crown of the wall below
    static constexpr double kNarrowest = 20;  // Nothing rises on a pier that has no room for more than that: it would be a dark post before the wall behind it.
    static constexpr double kHigh = 280;   // over the floor: further up no window of the program ever looks
    static constexpr double kFades = 26;   // so far behind the low wall in the south the walls at the sides are lost in the dark,
    static constexpr double kGoesOn = 136;  // which goes on so much further: a wide window shows their feet there
    static constexpr double kBegins = 48;   // So much of a foot beside solid stone (StoreyMason::foot) is its beginning,
    static bool is_long(double foot) { return foot > kBegins + 64; }  // if the wall south of that stone hides nothing of it. None of them hides more than the 64.

    // A straight piece of it
    struct Run {
        WallFrame::Side side = WallFrame::kNorth;  // of the room
        double at = 0;                             // its face: a row of the room, or a column for one at a side
        double from = 0, to = 0;                   // along it, to the east or to the south
        double begins = 0, ends = 0;               // 1 in a corner where another one meets it, -1 around one, and 0 where it just ends
        bool between = false;                      // The floor goes on behind its wall. So an eye can be there, too.
        // Of one that has only what hangs over the heads on the wall of another one, as a gallery does (Hall::stands): so far out that goes, and so high over the floor it begins
        double hangs_out = 0, hangs_from = 0;
        bool is_across() const { return side == WallFrame::kNorth || side == WallFrame::kSouth; }  // It goes from the west to the east.
        int out() const { return side == WallFrame::kNorth || side == WallFrame::kWest ? 1 : -1; }  // the way from it into the room, down or to the east
    };
    // Where it stands if a floor does not build on all runs as they are (Hall::stands): its own ones, in the order in which they are drawn, and to which of them each part of
    // what rises belongs as a whole, and each of what stands before whatever goes by. The faces of a part that is not named belong to the run that they are nearest to.
    struct Stand {
        std::vector<Run> runs;
        std::vector<size_t> of_part, of_before;
    };
    // What is at a wall below, the less important ones first
    struct Mark {
        WallFrame::Side side = WallFrame::kNorth;
        double at = 0, across = 0;  // along the wall, and where that is
        // An opening is a door or a window of that wall, and a window a tall one. Roots hang down like a curtain, and one can cut them. What is kept is something else
        // that hangs there. Behind a crack there may be a way for whoever has bombs, and it counts the same once a bomb has opened it: so whatever rises over a wall
        // stands where it stands with or without them, tells nobody of them, and stays there when one goes off. For the bays all of these are bare wall.
        enum What : uint8_t { kNothing, kCrack, kKept, kRoots, kPillar, kLamp, kOpening, kCurtain, kWindow, kFall, kStained, kStall } what = kNothing;
        double wide = 0;            // of a fall, which comes over the crown of the wall
        int gate = 0;  // width of a gate above which the course begins on its cornice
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
        bool over_lamps = false;         // whether one has every lamp of the wall below in its middle, too,
        bool over_curtains = false;      // and everything that hangs there until a sword cuts it
    };

    // Through which light falls, for whoever lays that on the floor
    struct Opening {
        WallFrame::Side side = WallFrame::kNorth;
        double at = 0, across = 0;            // its middle along the wall, and the face of that
        double foot = 0, high = 0, half = 0;  // where it begins in the room's own height, how high it is from there, and half as wide
        bool outside = false;                 // The day or a storm is behind it. Otherwise only what goes by there (StoreyMoment)
    };

    std::vector<Corner> corners;  // four for each quad, as those of bodies (solids.h). One part comes after the other, and each ends before this quad:
    int mass = 0;                 // what lies around the room, below all walls,
    int walls = 0;                // of what rises that which stands behind whatever goes by up there,
    int rear = 0;                 // of what lies around the room that right behind the low walls in the south, whose stones have feet that reach out below their edge,
    int frame = 0;                // what stands before that and all the rest,
    int quads = 0;                // the great columns in the corners of the south, which stand before the room itself,
    int moving = 0;               // what goes by, around the place of its light (StoreyMoment),
    int over = 0;                 // and what lies over the ways out at its sides (Hall::bury).
    int mesh = 0;                 // the number in Graphics, once they are there
    bool is_wet = false;          // Water runs down in it. Only the shader of the lighter qualities wants to know that (storey_shaders.h)
    std::vector<Corner> water;    // what falls between what is behind and what is before (storm_drain.h),
    int drops = 0, falls = 0;     // so many quads, and their mesh
    std::vector<Run> runs;        // where it stands,
    double crown = 0;             // how high the crown of the walls below is,
    std::vector<Mark> marks;      // what is at them,
    int kind = 0;                 // and of which kind they are. All of that is for what goes along it
    struct Seam {
        double x, y;  // on the crown of the wall in the north
    };
    std::vector<Seam> seams;  // where a beat reaches down onto the stone
    std::vector<Lamp> lights;     // that nothing but it takes (Hall::lights),
    std::vector<size_t> of_light;  // the run that each of them is for. Empty: they are for all of it (Hall::lights_each),
    std::vector<Opening> openings;  // and where light falls through it (Hall::opens)
    std::vector<Lamp> lights_of(size_t run) const;  // those that are for this one, or for the one on whose wall it hangs
    // Quads that belong to one run, in this order. What lies around the room belongs to none, but the foot of a wall at the side comes with it.
    struct Part {
        int first, last;
        size_t run;
    };
    std::vector<Part> parts, pours;  // and those of the water
    ModelPieces pieces;              // all that stands
    // All shades of that, and all light that lies on something, where things stand free up there (Hall::stands_free), for an eye that goes around him
    struct Range {
        int first, last;
    };
    std::vector<Range> soft;
    // One of these columns. The light in the air behind it is not seen through it (Lens).
    struct Pillar {
        double left = 0, right = 0, y = 0, low = 0, high = 0;
        size_t run = 0;
    };
    std::vector<Pillar> pillars;

    // A wall at a side is only seen by an eye that is on its side of the room. From behind it would hide the room, or that which one comes from. On the way to
    // another hall the eye goes over it. Close to it the pier at its southern end hides all of the wall but the frames of its doors, so it is gone before that.
    static constexpr double kOver = 24;
    static bool is_seen(WallFrame::Side side, double at, double eye, bool passes) {
        return side == WallFrame::kNorth || (side == WallFrame::kWest ? eye - at : at - eye) > (passes ? kOver : 0);
    }
    // Over which column and row of the room an eye is, and how high. Only one behind the player has to tell more than the column: for no other one a wall stands in the south, or between two
    // halves of a room. It comes over them on its way to him and where he stands right before one. That leans back before it then, but the timbers of a roof stand out from there: whoever is
    // between them sees nothing else.
    struct Eye {
        double column, row, up = 0;  // over the floor
        double own_column;           // `column` is never behind a wall that leans. This one may be
        Leaning leaning;
        Eye(double x, double y = -1e9) : column(x), row(y), own_column(x) {}
        Eye(const Leaning& leans, double x, double y, double z) : column(leans.between(x)), row(y), up(std::max(z - leans.foot, 0.0)), own_column(x), leaning(leans) {}
        // Whether it is before one that goes across, and what stands out from that
        bool is_before(const Run& run) const {
            constexpr double kPosts = 5, kRoof = 36, kRafters = 8, kSlope = 0.11;  // so far that is, up to the roof and from there on (storey_house.cpp)
            const double in_roof = up - leaning.high() - kRoof, stands_out = column < run.from || column > run.to ? 0 : in_roof < 0 ? kPosts : kRafters + kSlope * in_roof;
            return run.out() * (row - run.at - leaning.reach_y(run.at, up)) > stands_out;
        }
        // From 0 to 1: how much it is among what hangs there. From below that is a ceiling. Whoever climbs into it would see nothing else. The wall may lean back, but the further out something
        // hangs the less it goes with that (Leaning::goes). So what counts is where the wall stands upright.
        double among(const Run& run) const {
            constexpr double kSoftly = 14, kRises = 8;
            if (run.hangs_out <= 0) return 0;
            return std::clamp((up - run.hangs_from) / kRises + 1, 0.0, 1.0) * std::clamp((run.hangs_out - run.out() * ((run.is_across() ? row : own_column) - run.at)) / kSoftly + 1, 0.0, 1.0);
        }
    };
    static bool is_seen(const Run& run, const Eye& eye, bool passes) {
        if (eye.among(run) >= 1) return false;
        if (run.side == WallFrame::kNorth && eye.leaning.cut_much > 0.001 && eye.row < run.at) return false;
        return run.side == WallFrame::kSouth || (run.is_across() && run.between) ? eye.is_before(run) : is_seen(run.side, run.at, eye.column, passes);
    }
    // Calls `draw(first, last)` for all quads from one to another that such an eye sees.
    template <typename Draw>
    void each_seen(int from, int to, const Eye& eye, bool passes, Draw&& draw) const {
        each_of(parts, from, to, eye, passes, draw);
    }
    // The same for those that lie on something as a shade or a light does (`soft`), or for all others. Where nobody has told them apart all are others.
    template <typename Draw>
    void each_lying(int from, int to, bool lies, Draw&& draw) const {
        for (const Range& there : soft) {
            const int first = std::max(there.first, from), last = std::min(there.last, to);
            if (first >= last) continue;
            if (lies) draw(first, last);
            else if (from < first) draw(from, first);
            from = last;
        }
        if (!lies && from < to) draw(from, to);
    }
    template <typename Draw>
    void each_pour(const Eye& eye, bool passes, Draw&& draw) const {
        each_of(pours, 0, drops, eye, passes, draw);
    }

private:
    template <typename Draw>
    void each_of(const std::vector<Part>& all, int from, int to, const Eye& eye, bool passes, Draw&& draw) const {
        for (const Part& part : all) {
            if (part.last <= from || is_seen(runs[part.run], eye, passes)) continue;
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
    uint8_t ground = 0;                    // what most of its floor is of (GroundStyle::Kind). 0: nothing that this knows
    bool fine = true;                      // false for the lighter qualities: the same shapes from fewer faces
    bool is_dark = false;                  // The game keeps the room dark, so only his lamp shows what rises: no light from outside, and nothing that shines by itself
    int room = -1;                         // its number on its floor, for what only one has (house_rooms.h)
    std::vector<Vector> hearths;           // the fires that burn in a hearth at a wall. Their smoke wants a way out
    uint32_t dice = 0;                     // for whatever shall not be the same in every room. They always fall alike for one, and are never those of the game
    std::vector<UpperStorey::Mark> cracks;  // that the game has drawn on the walls below, for whatever must not point at one. Of what it hides nobody is told here
    mutable std::shared_ptr<void> notes;   // what a floor works out in the first parts of what rises (Hall::raise) for the later ones. Its part 0 begins them anew
    Rectangle lava;                        // around all of the room's, far below. Empty for none
    std::vector<UpperStorey::Mark> taken;  // every tile of the walls below that is not bare or has a secret, of which nobody shall be told, or before which something stands
    std::shared_ptr<const StoreySite> above;  // Of a room that is seen from all around: the same for its walls as the game's own view has them. Not for those of that itself

    StoreySite(const Walls& given, std::vector<UpperStorey::Mark> what, int wall_kind);
    // Doors, also those that nobody has found yet, cracks, what is drawn or hangs on these walls, and what stands at their foot: pots, fires, chests, switches, furniture
    void find_taken(const RoomTiles& tiles);
    double foot_of(const UpperStorey::Run& run) const;  // where the floor ends before the wall below it
    const UpperStorey::Run* find_same(const StoreySite& other, const UpperStorey::Run& run) const;  // the one of these over the same edge of the floor as one of the other's, or nullptr
    // Whether there is nothing of that between two places below one of them. Where there is, no water runs down and no day comes in over it.
    bool is_bare(const UpperStorey::Run& run, double from, double to) const;
    // So many of the places along a run by lot, one in each equal part of it and none closer to the one before than `apart`. Whoever chooses them with a reason tells of
    // what nobody sees: if water always came in at the middle, one would know what it means that it does not.
    std::vector<double> draw_lots(const UpperStorey::Run& run, const std::vector<double>& places, int count, double apart) const;
};

// Where it can stand.
std::vector<UpperStorey::Run> find_upper_runs(const Walls& walls);
// The same for an eye behind the player, that stands on the floor: a wall on every side of that, wherever the lower ones have a face (ClosedWalls::find), also between two halves of a room.
std::vector<UpperStorey::Run> find_runs_around(const Walls& walls);
// What lies between the columns along one of them, and none of these closer to its ends than a corner wants. A wall at a side that has nothing of its own has
// what is opposite.
std::vector<UpperStorey::Bay> lay_bays(const UpperStorey::Run& run, const std::vector<UpperStorey::Mark>& marks, const UpperStorey::Rhythm& rhythm);
// The same for bays that fill all of a wall but `corner` at both ends: all are about as wide as `rhythm` has them, and where one as narrow as `narrow` has room beside a corner
// there is one more. None reaches into a corner, so beside one it may be narrower than all others, and a short wall has only one.
std::vector<UpperStorey::Bay> fill_with_bays(const UpperStorey::Run& run, const std::vector<UpperStorey::Mark>& marks, UpperStorey::Rhythm rhythm, double corner, double narrow);

// The bays of such a wall, as `lay(site, run)` has them. For an eye that goes around him the walls end elsewhere, and so others would come of that. What lets light or water in has one
// place in both views: these are the ones of the game's own, as far as this wall goes.
template <typename Lay>
auto lay_as_above(const StoreySite& site, const UpperStorey::Run& run, double corner, Lay&& lay) {
    const UpperStorey::Run* const own = site.above ? site.above->find_same(site, run) : nullptr;
    auto bays = own ? lay(*site.above, *own) : lay(site, run);
    if (!own) return bays;
    for (UpperStorey::Bay& bay : bays) bay.from = std::max(bay.from, run.from + corner), bay.to = std::min(bay.to, run.to - corner);
    bays.erase(std::remove_if(bays.begin(), bays.end(), [](const UpperStorey::Bay& bay) { return bay.to - bay.from < 1; }), bays.end());
    return bays;
}

// Builds one while the game goes on.
class StoreyBuilder {
public:
    StoreyBuilder(StoreySite site, const Hall& hall) : site_(std::move(site)), hall_(hall) {}
    static constexpr float kTakes = 500;  // one step, in thousandths of a millisecond on a PC (spare_time.h)
    bool step();                          // a portion. False: all of it is there
    UpperStorey take() { return std::move(storey_); }

private:
    enum Stage { kMass, kWalls, kEdges, kBefore, kFrame, kLooks, kBody, kPours, kDone };
    int count() const { return static_cast<int>(storey_.corners.size() / 4); }
    void plan();
    void add(void (*build)(const StoreySite& site, std::vector<Corner>& to));  // as Hall::Build
    void lose_in_the_dark(size_t from);

    const StoreySite site_;
    const Hall& hall_;
    UpperStorey storey_;
    std::vector<Corner> seam_;               // of what lies around the room: what comes after the walls
    std::vector<size_t> of_part_, of_before_, of_face_;  // the run to which each belongs, of what is built one part after the other
    Stage stage_ = kMass;
    int part_ = 0;   // of what is built one part after the other,
    int first_ = 0;  // and the first face of all these
};
UpperStorey build_upper_storey(const StoreySite& site, const Hall& hall);  // all at once

}  // namespace beyond
