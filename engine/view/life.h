// The quiet life of a room, which goes on while nobody does anything: dust in the light, drops from a wet ceiling, sand that trickles off a
// wall, embers over every flame, butterflies. Each floor has its own. Nothing of it tells anything. So it is small and dim, keeps away from
// whatever stands there, and never looks like something that can be picked up.
#pragma once

#include <cstdint>
#include <vector>

#include "view/camera.h"
#include "view/chance.h"
#include "view/glimmers.h"
#include "view/glowworms.h"
#include "view/heroes.h"
#include "view/lighting.h"
#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/quality.h"
#include "view/room_threads.h"
#include "view/rooms.h"
#include "view/season_air.h"
#include "view/season_life.h"
#include "view/steam.h"
#include "view/things.h"
#include "view/village_life.h"
#include "view/wall_face.h"
#include "view/wings.h"

namespace beyond {

struct Habits;

class Life {
public:
    explicit Life(const RoomModels& rooms)
        : rooms_(rooms), threads_(rooms), glimmers_(rooms), wings_(rooms), village_(rooms), season_(rooms), guests_(rooms) {}

    // What reaches the room from the air above it. Keep rolling for pollen and petals before deciding whether
    // to let them in: the same dice choose the sparks at the next hearth.
    struct Air {
        bool sheltered = false;
        static Air of(const RoomModel& room) { return {room.relief.indoors && (room.floor == 0 || room.floor == 6)}; }
        Wings::Kinds wings(Wings::Kinds kinds) const {
            if (sheltered) kinds.butterflies = kinds.birds = 0;
            return kinds;
        }
        void drift(Particles& particles, const Particle& one) const {
            if (!sheltered) particles.add(one);
        }
    };

    void open(Quality quality);
    void clear();

    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        const std::vector<Stand>& stands;
        float time = 0;                // counts the steps as in the shaders
        int steps = 1;                 // of the game since the last picture. None while it waits, and then all of this does
        Heroes heroes = {};
        Particles::Ground ground = {};  // what falls falls on that
        bool is_quiet = true;          // Nobody whom one sees is after him, no door has come down, and it is no boss's room.
        Props::Hot kettle = {};        // over his own fire, if that burns
    };
    void step(const Now& now);

    const std::vector<Particle>& particles() const { return particles_.all(); }
    const std::vector<Particle>& shown() const { return shown_; }  // only in this picture
    const std::vector<ParticleDrawing::Piece>& pieces() const { return pieces_; }
    double sand_wave(int room) const { return threads_.wave(room); }  // how far the sand on the ledges of this room has come, from 0 to 1 (SandWave)

private:
    struct Leak {               // a place of the ceiling from which it drips
        Particle below;         // on the floor
        bool on_water = false;
        int every = 200, from = 0;
    };
    struct Stream {             // of steam that comes out of the foot of a wall for a moment
        WallFace wall;
        int left = 0;
    };
    void enter(const RoomModel& room, const Habits& habits, const Now& now);
    VillageLife::Now in_the_village(const Now& now) const;
    SeasonAir::Now in_the_season(const Now& now) const;
    SeasonLife::Now for_a_while(const Now& now) const;
    bool is_even_around(const Leak& leak) const;
    const Habits& habits_of(const RoomModel& room, const Lighting& lighting) const;
    bool now_and_then(float every);  // in one of so many steps
    bool find_free(const Now& now, Particle& place);

    void float_through(const Habits& habits, const Now& now);
    void drip(const Now& now);
    void run(const Habits& habits, const Now& now);
    void bubble(const Now& now);
    Glimmers::Now in_the_dark(const Now& now) const;
    void flutter(Particle& leaf);  // sets how it falls and lets it go
    void lose_leaf(const Now& now);
    void carry_petal(const Now& now);
    void show_dust(const Habits& habits, const Now& now);

    const RoomModels& rooms_;
    Quality quality_ = Quality::kBest;
    float much_ = 1;            // of everything, in this quality
    int place_ = -1;            // the room for which the next three were found
    std::vector<Leak> leaks_;
    std::vector<Stream> streams_;
    RoomThreads threads_;
    Glimmers glimmers_;
    Steam steam_;
    Glowworms glowworms_;
    int64_t clock_ = 0;         // steps
    Particles particles_{160};
    std::vector<Particle> shown_;
    std::vector<ParticleDrawing::Piece> pieces_;
    Air air_;
    Wings wings_;
    VillageLife village_;
    SeasonAir season_;
    SeasonLife guests_;
    Dice dice_;
};

}  // namespace beyond
