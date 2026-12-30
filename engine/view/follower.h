// The eye behind the player: another way to play than from above. The scripts say where it wants to be (NovaThird.gml), and this finds a place for it.
//
// It never leaves a closed room. The less room there is behind him, the nearer it comes and the further it climbs, until it looks down as far as today's
// view does. Only from there on it goes out over the wall, and only that wall leans back for it (leaning.h). Through a door it goes right behind him,
// low and in the middle of the way. Where the scripts want it to look from above it stands wherever that is, as today's view does. Outside it keeps out of
// cliffs and houses. Nothing of all this begins or ends with a jolt.
#pragma once

#include "view/camera.h"
#include "view/dodging.h"
#include "view/door.h"
#include "view/eye_rooms.h"
#include "view/leaning.h"

namespace beyond {

class Follower {
public:
    struct Wish {
        double turn = 0, down = 14;     // as in TiltedCamera::Follow
        double away = 96, high = 30;    // from the player to the eye, and how high over the floor below him the middle of the picture is
        double view = 53;
        double door = -1;               // the way, like `turn`, in which it looks when he goes through a door or is about to. Below 0: he does not
        double holds = 0;               // so far before him is the one he holds on to. 0: he holds on to nobody
        double talks = 0;               // and so far who talks with him
        bool through = false;           // walls do not matter
        int shoulder = -1;              // global.NovaShoulder: 0 (or undefined) left default, 1 right
    };
    // Before a picture: he is there, on a floor of that height. `jumped`: nothing eases over.
    void update(const EyeRooms& rooms, double x, double y, double floor, const Wish& wish, double aspect, bool jumped, int passed);
    // Its next picture is the first one from there.
    void begin() { begins_ = true; }
    const TiltedCamera::Follow& eye() const { return eye_; }
    const Leaning& leaning() const { return leaning_; }
    Dodging::Walk walk() const;  // he does there
    // The way between two rooms through which it goes behind him: the middle of that, how much of the eye is on it, and how far he has come out of it again,
    // both from 0 to 1.
    struct Way {
        double x = 0, y = 0;
        bool across = false;  // to the west or east
        double much = 0, out = 0;
        // Where the wall ends out of which he comes, along the way, and whether that grows (1) or falls (-1) behind it. 0: he comes out of none
        double exit = 0;
        int leads = 0;
    };
    const Way& way() const { return way_there_; }
    // Outside it cannot get out of a cliff, or not far enough from him, and inside it goes from over a wall into a way through that, or back: from 0 to 1. Then
    // what is before him has to go (Scene::opens).
    double in_wall() const { return in_wall_; }

private:
    // Goes to where it belongs and neither starts nor stops with a jolt. After 6 / `quickness` steps it is there.
    struct Soft {
        double at = 0, speed = 0;
        void go(double to, double quickness, int passed, bool at_once = false);
    };
    struct Sight {
        double way, hidden, within;  // how far back it can go. From 0 to 1: how much of him something hides then, and how much of the whole way is in a cliff
    };
    // A door through which he goes: from the face of one wall to that of the next, as places along the way
    struct Passage {
        bool across = false;    // to the west or east
        int out = 1;            // whether these grow on the way
        double middle = 0, face = 0, exit = 0, turn = 0;
        bool vaulted = false;   // high enough to see the chamber from outside its door
        bool towards = false;   // he comes towards the eye
    };
    // What a place asks for: how far away the eye is, how far it looks down, and how high the middle of the picture is
    struct Pose {
        double away, down, high;
    };
    // How far it is from him to the walls on the side of the eye. `corner`: they are those of a corner between the two
    struct Reach {
        double across, down;
        bool corner;
    };
    struct ShoulderPose {
        double away, down, high, right;
        bool locked;
    };
    struct ShoulderSpace {
        double aside, back;
    };
    static double ways_apart(double from, double to);
    static double free_to(const EyeRooms& rooms, int here, double x, double y, double across, double down, double most);
    static Pose climbed(const Wish& wish, double back);
    static double deep_in(const EyeRooms& rooms, int here, double x, double y);
    Sight sight(const EyeRooms& rooms, double x, double y, const Wish& wish, double down) const;
    double off_houses(const EyeRooms& rooms, const Wish& wish) const;
    double room_behind(const EyeRooms& rooms, int here, double x, double y, const Wish& wish, double least, double most) const;
    double wall_obstruction(const EyeRooms& rooms, int here, double from_x, double from_y, double eye_x, double eye_y) const;
    ShoulderPose shoulder_pose(const Wish& wish, bool jumped, int passed);
    ShoulderSpace shoulder_space_inside(const EyeRooms& rooms, int here, double turn_deg, double sh_right, double sh_level, double sh_min_level) const;
    ShoulderSpace shoulder_space_outside(const EyeRooms& rooms, double turn_deg, double sh_right, double sh_level, double sh_min_level, double eye_z) const;
    void look_for_door(const EyeRooms& rooms, double x, double y, const Wish& wish, double furthest);
    bool can_see(const EyeRooms& rooms, int here, double x, double y) const;
    void lean_for_eye(const EyeRooms& rooms, int here, double (&low)[Leaning::kSides], double (&above)[Leaning::kSides]) const;
    Reach reach_to(const EyeRooms& rooms, int here, double x, double y) const;
    void look_under_lintel(double his, double level, double much);
    void lean_walls(const EyeRooms& rooms, int here, bool jumped, int passed, bool allow_lean = true);
    void look_ahead(const Wish& wish, double climbs, bool jumped, int passed, double most_ahead = 64.0, double head_high = 26.0);
    void look_into_room(const EyeRooms& rooms, int here, const Wish& wish, double much, bool jumped, int passed);
    void follow_inside(const EyeRooms& rooms, int here, double his_x, double his_y, const Wish& wish, bool jumped, int passed);
    void follow_outside(const EyeRooms& rooms, const Wish& wish, bool jumped, int passed);
    void see_everything(const EyeRooms& rooms);
    void look_for_place(const EyeRooms& rooms, int here, double his_x, double his_y, bool jumped);

    TiltedCamera::Follow eye_;
    Leaning leaning_;
    Passage passage_;
    Way way_there_;
    bool begins_ = true, passes_ = false, was_inside_ = false;
    double x_ = 0, y_ = 0;  // around which it goes: where he was a moment ago, or a little ahead of where he walks
    double his_x_ = 0, his_y_ = 0, ahead_x_ = 0, ahead_y_ = 0;  // where he was in the last picture, and so far ahead
    double walks_x_ = 0, walks_y_ = 0;                          // so far he walks in a step
    double turned_ = 0, turns_ = 0;                             // which way the eye looked in the last picture, and so far it turns in a step
    double free_x_ = 0, free_y_ = 0;  // the last place of his with room around it: in a door, or with his back to a wall, there is none
    double floor_ = 0, high_ = 30, in_wall_ = 0, back_hold_ = 0, aside_hold_ = 0;
    double cut_much_ = 0, cut_hold_ = 0, lock_blend_ = 0, dodge_away_ = 0, dodge_rises_ = 0;
    bool dodge_own_ = false;
    int last_sh_sign_ = 0;
    Soft way_, more_, ledge_pitch_;    // Outside: from him to the eye, and so much further down than it wants to it looks by now
    Soft aside_;                       // It goes around a place so far beside him.
    Soft back_, door_;                                      // Inside: so far behind him it is, from 0 to 1 how much of a door there is,
    Soft lean_low_[Leaning::kSides];  // how much each of the four walls leans back,
    Soft looks_ahead_;                 // and so far before him lies what it looks at,
    Soft into_ahead_, into_beside_;    // or so far before him and to the right of him, into the room, where it looks from above
};

}  // namespace beyond
