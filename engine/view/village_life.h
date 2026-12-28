// Who lives in the village besides its people: sparrows that pick at the ground and fly up as soon as somebody comes, and fish that one sees
// under the water of the river. In winter one sees now and then how the people there breathe. All of it is small and keeps away from everybody, like the rest of the quiet life (life.h).
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/chance.h"
#include "view/heroes.h"
#include "view/lighting.h"
#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/rooms.h"

namespace beyond {

struct Stand;

class VillageLife {
public:
    explicit VillageLife(const RoomModels& rooms) : rooms_(rooms) {}

    void clear();
    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        Heroes heroes = {};
        float much = 1;  // of everything, in this quality
    };
    void enter(const RoomModel& room, const Now& now);       // another room, and who is there
    void step(const Now& now, Particles& particles);         // one of the game's
    void breathe(const std::vector<Stand>& stands, Particles& particles) const;  // the same for everybody who is out in the cold
    void draw(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const;

private:
    struct Sparrow {
        enum Does { kPicks, kHops, kFlies, kAway } does = kPicks;
        Particle place;                          // where it is, with its floor
        float home_x = 0, home_y = 0;
        float from_z = 0, across = 0, down = 0, up = 0;
        float way = 1;                           // looks to the west below 0
        float beat = 0;                          // of its wings, or of its head
        int left = 0;                            // steps until it does something else
        float brown = 1;                         // no two are alike
    };
    struct Fish {
        float x = 0, y = 0, z = 0;
        Particle::Depth depth;
        float way = 0, wish = 0;                 // where it swims and where it wants to
        float fast = 0.1f, beat = 0, size = 1;
        int flees = 0;
    };

    bool is_quiet(const Now& now, float x, float y, float far) const;  // whether nobody is there
    struct Way {
        float across = 0, down = 0;
    };
    static Way away(const Now& now, float x, float y);
    static bool is_out(const Now& now, const Particle& place);         // of the picture
    static bool is_hidden(const Now& now, const Sparrow& one);         // at night, and from the rain
    bool is_water(float x, float y) const;
    void bring_sparrows(const RoomModel& room, const Now& now);
    void bring_fish(const RoomModel& room);
    void move(Sparrow& one, const Now& now);
    void fly_up(Sparrow& one, const Now& now);
    void swim(Fish& one, const Now& now, Particles& particles);
    static void draw_sparrow(const Sparrow& one, const Colour& light, std::vector<ParticleDrawing::Piece>& pieces);
    static void draw_fish(const Fish& one, std::vector<ParticleDrawing::Piece>& pieces);

    const RoomModels& rooms_;
    std::vector<Sparrow> sparrows_;
    std::vector<Fish> fish_;
    int clock_ = 0;
    Dice dice_;
};

}  // namespace beyond
