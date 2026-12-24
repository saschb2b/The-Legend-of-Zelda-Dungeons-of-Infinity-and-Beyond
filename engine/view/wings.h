// Small things with wings that live in a room: butterflies over a meadow, moths around a flame, and the shadows of birds that pass. They
// are only there to be looked at, and get out of everybody's way.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/chance.h"
#include "view/lighting.h"
#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/rooms.h"

namespace beyond {

class Wings {
public:
    explicit Wings(const RoomModels& rooms) : rooms_(rooms) {}

    void clear();

    // How many butterflies there are in a picture, whether moths come to flames, and how many steps lie between two flights of birds.
    struct Kinds {
        int butterflies = 0;
        bool moths = false;
        int birds = 0;
    };
    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        int steps = 1;
        bool has_link = false;
        float link_x = 0, link_y = 0;
    };
    void step(const Kinds& kinds, const Now& now);
    void draw(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const;

private:
    struct Insect {
        float x = 0, y = 0, z = 0;                 // in the room,
        float goal_x = 0, goal_y = 0, goal_z = 0;  // and where it wants to go
        float home_x = 0, home_y = 0, home_z = 0;  // of a moth: the flame
        float way = 0;                             // its heading
        float beat = 0, own = 0;                   // of its wings, and what tells it from others
        float rests = 0;                           // so many steps
        float size = 1;
        bool is_moth = false, wants_rest = false;
        Colour colour;
    };
    struct Bird {
        float x = 0, y = 0, across = 0, down = 0;
        float beat = 0;
    };

    void bring_butterfly(const Now& now, bool from_beside);
    void bring_moths(const Now& now);
    void bring_birds(const Now& now);
    void choose_goal(Insect& one, const Now& now);
    void fly(Insect& one, const Now& now);
    static void draw_insect(const Insect& one, const Colour& light, std::vector<ParticleDrawing::Piece>& pieces);
    static void draw_bird(const Bird& bird, std::vector<ParticleDrawing::Piece>& pieces);

    const RoomModels& rooms_;
    std::vector<Insect> insects_;
    std::vector<Bird> birds_;
    int until_birds_ = 400;
    Dice dice_;
};

}  // namespace beyond
