// What moves in the village in spring and in autumn, besides all that always does (life.h): petals and leaves that fall from the trees, some that dance in a corner for a while, and more of
// them on the river, which carries them away. In autumn many lie in loose heaps, on those that the ground shows (leaf_fall.h), and scatter as soon as somebody runs through. They lie where
// they come down until one leaves the room.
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

struct LeafFall;

class SeasonAir {
public:
    explicit SeasonAir(const RoomModels& rooms) : rooms_(rooms) {}

    void clear();
    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        Heroes heroes = {};
        float much = 1;                                // of everything, in this quality
    };
    // Whether leaves or petals of a season fall there, instead of those of every day
    static bool is_there(const RoomModel& room) { return room.fall[0] || room.fall[1]; }
    void enter(const RoomModel& room, const Now& now);
    void step(const Now& now, Particles& particles);  // one of the game's
    void draw(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const;

private:
    struct Whirl {
        Particle middle;                               // on the floor
        float light = 1;
        int began = -10000;
    };
    const LeafFall* fall_at(float x, float y, float& much) const;  // what lies there, and how thick
    bool find_leaf(const Now& now, float least, Particle& leaf);   // a place in the picture where so much lies, with the colour of one from there
    void colour(const LeafFall& fall, Particle& leaf, float light);
    float light_at(const Now& now, const Particle& place) const;   // on what lies there, beside something that flies
    void add_heap(const LeafFall& fall, const Particle& middle, int count, float light);
    void shed(const Now& now, Particles& particles);
    void kick(const Now& now, const Heroes::Place& hero, Particles& particles);
    void move(Particle& leaf) const;
    void draw_whirl(std::vector<Particle>& shown) const;
    void draw_drift(const Now& now, std::vector<ParticleDrawing::Piece>& pieces) const;
    void draw_smoke(const RoomModel& room, const Now& now, std::vector<ParticleDrawing::Piece>& pieces) const;

    const RoomModels& rooms_;
    std::vector<Particle> loose_;
    Whirl whirl_;
    Heroes last_;                                      // where they were
    int clock_ = 0;
    Dice dice_;
};

}  // namespace beyond
