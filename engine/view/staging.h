// Stages the turning points of the game: who dies, goes down a stair, opens a chest or meets a boss gets a light of his own, and the
// room around him steps back.
//
// It only looks at what the game does anyway, before every picture, and takes no time of its own. Each kind of moment is one of the
// functions below. It has a few numbers that go softly to and fro, and adds its part to the stage.
#pragma once

#include <cstdint>
#include <string_view>

#include "view/rooms.h"
#include "view/stage.h"

namespace beyond {

struct Instance;
class Value;
class World;

class Staging {
public:
    Staging(World& world, const RoomModels& rooms);

    // Before a picture. After a jump of the camera nothing goes on that belongs to the place before.
    void update(bool jumped);
    void clear();
    const Stage& stage() const { return stage_; }

    // Whom it knows: the hero, what plays his death and his return, the night in front of the castle, the frog there, a message, and the
    // place where the castle's wall can be blown open.
    enum Actor { kLink, kDeath, kRevival, kIntro, kFrog, kMessage, kWallDoor, kActors };

private:
    // --- What the game says ------------------------------------------------------------------------------------------
    Instance* find(Actor actor) const;  // the first one, or nullptr
    static double read(Instance* of, std::string_view name, double otherwise = 0);
    double global(std::string_view name, double otherwise = 0) const;
    int state() const;                  // what the hero does, by the game's numbers. -1 without him
    Place place_of(Instance& thing) const;
    int floor() const;                  // the game's number of it
    bool saves() const;                 // whether this is a room between two floors

    // --- The ways: staging.cpp ---------------------------------------------------------------------------------------
    void go_down();
    void close_circle();
    // --- The first minutes: staging_beginning.cpp --------------------------------------------------------------------
    bool is_flash() const;              // a lightning, for as long as the game's
    void begin_adventure();
    void show_castle();
    void meet_frog();
    void talk();
    void open_wall();
    void arrive();
    // --- What becomes of the hero: staging_states.cpp ----------------------------------------------------------------
    void die();

    World& world_;
    const RoomModels& rooms_;
    int objects_[kActors] = {};
    Stage stage_;
    Place hero_;                        // where he stands
    int64_t time_ = 0;                  // counts the pictures

    Ease arrives_;                      // he comes down the stairs
    Ease opens_{1};                     // the night, after the beginning of an adventure
    Ease strikes_;                      // a lightning, and what is left of its light
    Ease near_frog_, talks_;
    Place speaker_;
    Ease shines_;                       // the light from inside the castle
    Place hole_;                        // the foot of the opening in its wall, seen from where he comes from
    bool is_open_ = false;
    Ease storm_;                        // the cold light that comes into the castle with him
    bool from_storm_ = false;
    float leads_ = -1;                  // which way that hole leads in: to the north
    Ease hurt_;
    Spotlight dying_;
    Ease lives_;                        // the light in which he comes back
};

}  // namespace beyond
