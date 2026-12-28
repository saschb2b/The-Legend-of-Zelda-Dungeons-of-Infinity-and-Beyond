// Which threads (threads.h) run in the rooms of the picture, and when. Whoever builds a room says where it has any (RoomModel::threads). For one that has none this
// finds places: on its walls in the north, or in the light that falls through its windows and holes. What always runs has the same ones at each visit.
//
// A thread tells nothing. None comes down at a door, whether one knows of it or not. One that does not always run waits until nobody fights, comes where there is
// light and over nobody, and never while the player stands still: he may be looking at a wall, or feeling the air that comes out of it, and this is no answer.
#pragma once

#include <vector>

#include "view/heroes.h"
#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/quality.h"
#include "view/rare.h"
#include "view/rooms.h"
#include "view/threads.h"
#include "view/wall_face.h"

namespace beyond {

class Lighting;
struct Stand;

class RoomThreads {
public:
    explicit RoomThreads(const RoomModels& rooms) : rooms_(rooms) {}

    // How a floor has them (life.cpp)
    struct Habit {
        int many = 0;  // at most, in a room whose builder has none: two in an ordinary one. Of those that come now and then only one runs at a time
        Thread::Of of = Thread::kSand;
        ThreadPlace::When when = ThreadPlace::kAlways;
        enum Where : uint8_t {
            kOnWalls,  // those in the north,
            kOverWalls,  // with a wave of sand after them in lit rooms,
            kInLight,  // or through the light that falls into the room
        } where = kOnWalls;
        int apart = 60 * 60, more = 30 * 60;  // steps from one of those to the next that do not always run (Rare::Kind)
    };
    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        const std::vector<Stand>& stands;
        double time = 0;               // counts the steps
        int steps = 1;                 // since the last picture
        Heroes heroes = {};
        bool is_quiet = true;          // nobody fights here
        Quality quality = Quality::kBest;
    };
    void clear();
    void enter(const RoomModel& room, const Habit& habit, bool is_lair);  // another room
    void show(const RoomModel& room, const Habit& habit, const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces);
    // How far the sand on the ledges of a room has come, from 0 to 1 (SandWave): of this one, or of the one from which he has just come
    double wave(int room) const { return is_wave_ && rare_.where() == room ? SandWave::part(rare_.age()) : 0; }

private:
    struct Found {
        int room = -1;
        double when = 0;           // Those that always run have begun then.
        std::vector<ThreadPlace> places;
        int runs = -1;             // which one of the others does right now, or -1. Also of those that the room's builder has given it
    };
    static constexpr double kFire = 26;  // so close to one nothing comes down
    void look_for_walls(const RoomModel& room, const Habit& habit, const Now& now);
    void choose(const RoomModel& room, const Habit& habit, const Now& now);
    void add_falls(const RoomModel& room, const Now& now);
    static bool burns(const Lighting& lighting, double x, double y);
    void find_in_light(const RoomModel& room, const Habit& habit);
    static bool fits(const ThreadPlace& place, const Now& now);
    void look_for_next(const std::vector<ThreadPlace>& places, const Now& now);

    const RoomModels& rooms_;
    Found found_, before_;         // for this room and for the one from which he has come, as long as one sees that
    std::vector<WallFace> walls_;  // what is found while it looks for some,
    int column_ = -1;              // and how far that has come in the room, or -1
    int place_ = 0;                // the number of its dice
    Rare rare_;                    // when the next one comes that does not always run,
    int next_ = -1, looked_ = 0;   // where, if there is a place for it, and at which one it has looked last,
    bool is_wave_ = false;         // or whether it is a wave of them,
    int lasts_ = 0;                // and how long that takes
    Heroes were_;                  // where they were in the last picture,
    int stands_ = 0;               // and for how many steps all of them stand still
};

}  // namespace beyond
