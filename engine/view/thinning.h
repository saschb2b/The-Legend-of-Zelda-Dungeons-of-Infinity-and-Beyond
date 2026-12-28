// What stands between the player and an eye that goes around him (follower.h) goes, always the whole of it and within a quarter of a second, and comes back
// as softly: a pot, a tree, a hedge, a house, the frame of a door. What it leaves is its shadow and the shade at its foot, so one sees where it stands. Of an
// enemy enough stays to see what it does.
#pragma once

#include <algorithm>
#include <vector>

#include "view/camera.h"
#include "view/dodging.h"
#include "view/left_out.h"
#include "view/rooms.h"
#include "view/solid_things.h"
#include "view/things.h"

namespace beyond {

class Thinning {
public:
    using Box = Dodging::Box;
    // What belongs to a wall and is neither scenery of a room nor somebody: a light or a curtain, and what closes a door.
    enum Fixed { kOnWall = -1, kInDoor = -2 };
    struct Thing {
        Fixed kind;
        int number;  // the same in every picture
        Box box;
    };
    static int number_of(double x, double y) { return static_cast<int>(y) * 65536 + static_cast<int>(x); }  // of one there

    // Before a picture: he stands there. `jumped`: nothing eases over.
    void update(const RoomModels& rooms, const SolidThings& bodies, const std::vector<Stand>& stands, const std::vector<Thing>& things, const TiltedCamera& camera, double x, double y,
                double floor, int passed, bool jumped);
    void clear();

    struct Piece {
        // A whole thing of a room, somebody who stands there, or one of those things
        const RoomModel* room = nullptr;
        size_t whole = 0;
        int instance = 0, piece = 0;
        double far = 0;      // from the eye
        Box box{};           // of a whole thing
        float much = 0;      // so much of it is gone, from 0 to 1
        float on_way = 0;    // to that, in even steps,
        float wanted = 0;    // and as far as it goes
        int unasked = 0;     // steps since something wanted it to go
        bool is_there = false;
    };
    const std::vector<Piece>& all() const { return all_; }  // the furthest one first
    // How each of them goes and comes back. `update` does it for everything it finds, `wanted` says how much of it has to go, and `passed` counts the steps.
    void begin();
    void go(const Piece& piece, float wanted, int passed, bool jumped);
    void end();
    Dodging dodging;                                        // around what does not move
    float of(const Stand& stand) const { return of(stand.instance, stand.piece); }
    float of(const Thing& thing) const { return of(thing.number, thing.kind); }
    // Whether so little is left of somebody, or of a whole thing of a room, that nothing of it is seen in a floor either
    bool is_gone(const Stand& stand) const { return of(stand) > kGone; }
    bool is_gone(const RoomModel& room, size_t whole) const {
        return std::any_of(all_.begin(), all_.end(), [&](const Piece& one) { return one.room == &room && one.whole == whole && one.much > kGone; });
    }
    // Whether this is the frame of a way to another floor, and he stands before its opening or in it. He goes under its lintel, and no eye follows him there.
    static bool is_over_him(const std::vector<Door>& doors, const Box& frame, double x, double y);
    // Where the eye and he are, and what lies ahead and to the right of it
    struct Line {
        double eye[3], his[3], aside[2], ahead[2];
    };
    // Whether something that hangs on a wall is in the way. Beside him it covers nothing of him, however far it reaches into the room.
    static bool hides_from_wall(const Line& line, const Box& box) { return hides(line, box, {14, 0, 3}, true); }
    // Whether a house stands between that eye and somebody else who stands there. One that has gone hides nobody.
    bool has_house_before(const RoomModels& rooms, const TiltedCamera& camera, double x, double y, double floor) const;
    // How much is left of what burns or shines there: it goes with the thing of the room that carries it.
    float left_at(double x, double y) const;
    // The shade of what is gone gets faint, or it would lie there like a stain: the middle of each on the floor, half of its size, and how much its shade lacks.
    // Those that lack most come first. Not that of trees, which is the dark of the forest, nor of houses, which stand on ground of their own.
    struct Faint {
        float x = 0, y = 0, wide = 0, deep = 0, much = 0;
    };
    static constexpr int kFaint = 4;
    const Faint (&faint() const)[kFaint] { return faint_; }
    // Calls `draw(first, count)` for the quads of a part of a room that are not among them. What stands beside the picture or behind the eye is left out as well:
    // its corners would cost as much as others, and in the village they are most of all.
    template <typename Draw>
    void each_other(const RoomModel& room, uint32_t first, uint32_t count, Draw&& draw) const {
        if (const Rest* const rest = rest_of(room)) rest->left_out.each_other(first, count, draw);
        else draw(first, count);
    }
    // The same for the body of the one with this number in `stands`
    bool is_beside(size_t stand) const { return stand < beside_.size() && beside_[stand]; }
    // Whether anything between these rows of a room can be in the picture, and the blades of its meadow that can
    bool shows(const RoomModel& room, double top, double bottom) const;
    Props::Range seen_of(const RoomModel& room, Meadow::Layer layer, double from, double to) const;

private:
    static constexpr float kGone = 0.6f;
    struct Rest {  // of a room
        const RoomModel* room = nullptr;
        LeftOut left_out;
        double north = 0, south = 0;  // The picture shows its ground between these rows.
    };
    const Rest* rest_of(const RoomModel& room) const;
    void leave_out(const RoomModels& rooms, const SolidThings& bodies, const std::vector<Stand>& stands, const TiltedCamera& camera);
    static Box box_of(const SolidThings& bodies, const Stand& stand);
    float of(int instance, int piece) const;
    // How near something may be before it goes: to the eye, and to the way from there to him, of whom so much on both sides is looked for
    struct Care {
        double touches, early, beside;
    };
    static Line line_to(const TiltedCamera& camera, double x, double y, double floor);  // from that eye to somebody
    static double before(const Line& line, const Box& box, bool is_card);
    static bool hides(const Line& line, const Box& box, const Care& care, bool is_card = false);
    static bool hides(const Line& line, const Rectangle& house, double low, double high, double early);
    static bool touches(const Line& line, const Box& box, double near);
    static bool is_same(const Box& one, const Box& other);
    Piece* find(const Piece& like);
    void look_along(const TiltedCamera& camera, double x, double y, double floor, int passed, bool jumped);
    static Box trunk_of(const RoomModel& room, const Box& box);  // of the tree that stands there, or the box itself
    void find_faint();

    std::vector<Piece> all_;
    Faint faint_[kFaint];
    std::vector<Rest> rests_;
    std::vector<bool> beside_;
    Line now_{}, soon_[2]{};                     // and in a few steps, if both go on like this: halfway, and once it would be gone
    double eye_goes_[3] = {}, he_goes_[3] = {};  // in a step
};

}  // namespace beyond
