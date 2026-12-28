// Threads that run down somewhere in a room: dust out of a shelf, sand over the lip of a wall, single flakes through a beam of light, a leaf that sails
// down. Each runs from a line to a line. Whoever builds the room says where these are, of what it is, how much of it runs and when (RoomModel::threads).
//
// Nothing of it is kept. Where everything is follows from the clock alone, and while nothing runs it costs nothing.
//
// Plain data in and out, so it can be tested by itself. thread_drawing.h shows them.
#pragma once

#include <cstdint>
#include <vector>

#include "view/mood.h"
#include "view/particles.h"
#include "view/vector.h"

namespace beyond {

struct Thread {
    enum Of : uint8_t {
        kDust,    // soft and slow. The air carries it a little to the side
        kSand,    // gets faster and faster, and opens into streaks
        kFlakes,  // of snow, few of them. Not in the smallest quality
        kLeaves,  // one that sails to and fro, lies there for a while and is gone. In two hundred steps of `lasts` there is one more
    };
    static constexpr double kAlways = 1e6;  // steps

    Of of = kSand;
    Vector from[2], to[2];      // the line where it begins, from one end to the other, and that where it lands. Both ends may be the same
    double much = 1;            // how much of it runs, from 0 to 1
    double since[2] = {kAlways, kAlways};  // so many steps ago it has begun at both ends of its line. Below 0: not yet
    double lasts = 0;           // so many steps it runs. 0: for good
    double apart = 6.5;         // pixels from one of its strands to the next
    bool falls = false;         // or all of the line runs, as one veil of sand
    double drifts = 0;          // so far the air has carried it to the east where it lands
    double cone = 0;            // the height of the cone on whose tip it lands (sand_cone.h), or 0. Without one a flat heap grows there, which stays for a while
    bool brings_cone = false;   // nobody has built that cone, so it is shown with the thread
    Colour colour;              // in white light
    uint8_t seed = 0;           // tells it from others
    Particle::Depth depth;      // in which part of the picture it is

    // One as thin as a finger from a place to another one below it, in its usual colour: dust for two seconds, sand and flakes for good, or a single leaf.
    static Thread down(Of of, const Vector& from, const Vector& to, uint8_t seed);

    double steps() const;       // so many something needs from the first line to the second
    static constexpr double kSettles = 400, kLies = 260;  // so many after the last of it has landed nothing is left of its heap, or of a leaf
    double ends() const;        // After so many all is over.
};

// A thread of dust or sand is made of some strands beside each other, and a fall of some that touch. This is one of them, as it is now: places of it from above to below.
struct ThreadStrand {
    static constexpr int kPlaces = 5;
    struct Place {
        Vector at;
        double left = 0;        // so many steps ago what is there has set off,
        double part = 0;        // that part of its way it has come,
        double much = 0;        // and so much there is of it. The thin places of a fall are gone first
        double half = 0.5;      // of its width
    } places[kPlaces];
    Vector end;                 // where it lands
    double since = 0;           // so many steps ago it has begun. Below 0: not yet
    int seed = 0;
};
int strands_of(const Thread& thread);
// Whether anything is falling in the one with this number. `time` counts the steps.
bool find_strand(const Thread& thread, int number, double time, ThreadStrand& strand);

// A leaf so many steps after it has set out. It swings to one side and back, turns over now and then, and lies on its lower side where it lands. The light
// there decides on its colour.
Particle leaf_of(const Thread& thread, int number, double age);

// What is worked out for one of its strands or grains alone. All of it is from 0 to 1.
double own_of(const Thread& thread, int number, int which);  // always the same number for the same one
double there_of(const Thread& thread, int number);  // Where only a part of a thread runs some strands are gone, and the others are as thick as before.
double flow_of(const Thread& thread, int number, double since);  // how much sets off so many steps after its strand has begun

// Sand on a ledge gets loose from one end of its wall to the other. It rises there, and behind that it runs over the lip everywhere at once, until no
// more comes. One number says how far all this has come, from 0 to 1: with it the mesh of that sand knows how high it is at each place, and the threads
// below know since when they run. At both ends of the number everything lies still.
struct SandWave {
    static constexpr double kSwells = 50, kCrosses = 240, kRuns = 180;  // steps: at one place before it runs, from one end to the other, and how long it runs
    static constexpr int kLasts = 900;                                  // all of it, until nothing is left of the heaps (Rare::Kind)
    static double part(double age) { return age < 0 ? 0 : age < kLasts ? age / kLasts : 1; }  // so many steps after it has begun
    // Of a place, from 0 at the one end to 1 at the other: since when it runs there, below 0 not yet, and how much higher the sand lies, from 0 to 1.
    static double since(double part, double place) { return part * kLasts - kSwells - place * kCrosses; }
    static double rises(double part, double place);
    static float sunlight(double part);  // the fraction that still reaches the room through the dust
};
// The last of these for the shader of a mesh. A test compares both.
constexpr const char* kSandWave = R"(
float sand_rises(float part, float place) {
    float since = part * 900.0 - 50.0 - place * 240.0;
    return smoothstep(-50.0, 0.0, since) * (1.0 - smoothstep(20.0, 180.0, since));
}
)";

// Where one may run in a room, and when. Life lets it (life.h).
struct ThreadPlace {
    enum When : uint8_t {
        kAlways,
        kRarely,                // now and then the one next to the player, if there is light and nobody fights. It has to end (Thread::lasts)
        kInWave,                // now and then all of them, one after the other
    };
    Thread thread;
    When when = kAlways;
    double along[2] = {0, 1};   // where both ends of its line are in that wave
};
// Falls of a wave along a wall, uneven as chance has it: 3 to 9 wide, and 6 to 18 from one to the next. `whole` has the edge that they run over, from one end to the
// other, and the foot of the wall below. Both are in the wave from `begins` to `ends`. Nothing may come over what is in `closed`, parts of that line from 0 to 1: a door, a
// flame, or a thread that always runs.
struct ClosedPart {
    double from = 0, to = 0;
};
std::vector<ThreadPlace> falls_along(const Thread& whole, double begins, double ends, const std::vector<ClosedPart>& closed);

}  // namespace beyond
