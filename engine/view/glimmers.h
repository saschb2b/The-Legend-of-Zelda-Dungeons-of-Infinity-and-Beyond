// What shines a little by itself in the dark rooms of the mines: cracks with fire behind them, ore that catches the light of whoever walks by,
// crystals at the foot of a wall. They tell where a room ends, and are always a part of its walls, so nobody takes them for anything else.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/chance.h"
#include "view/lighting.h"
#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/rooms.h"
#include "view/wall_face.h"

namespace beyond {

class Glimmers {
public:
    explicit Glimmers(const RoomModels& rooms) : rooms_(rooms) {}

    void clear();
    void grow(const RoomModel& room, int place);  // always the same in the same one
    bool are_there() const { return !cracks_.empty() || !veins_.empty() || !clusters_.empty(); }

    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        float dark = 1;                 // how dark the room is
        float time = 0;                 // steps
        bool has_link = false;
        float link_x = 0, link_y = 0;
    };
    void show(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const;
    // A place in a crack, for an ember that comes out of it. False if there is none in the picture.
    bool find_fire(const Now& now, Dice& dice, Particle& place) const;

private:
    struct Crack {                       // or a branch of one
        struct Node {
            Particle at;
            float half = 0, heat = 0;    // how wide and how hot it is there
            float side_x = 0, side_y = 0, side_z = 0;  // the way across it on the face of the wall
        };
        std::vector<Node> nodes;
        float own = 0;
    };
    struct Vein {
        std::vector<Particle> specks;
        float own = 0;
    };
    struct Cluster {
        Particle foot;
        float own = 0;
    };

    // Along a wall, from `begin` pixels beside the foot of the face on, `part` of its height above it. It climbs by `lean` in every pixel.
    struct Course {
        float begin, length, part, lean, wide;
    };
    bool add_crack(const WallFace& face, int seed);
    bool run_crack(const WallFace& face, const Course& course, int seed);
    static void find_sides(Crack& crack, const WallFace& face);
    bool add_vein(const WallFace& face, int seed);
    static bool is_seen(const TiltedCamera& camera, const Particle& place);
    static float glows(const Crack& crack, const Now& now);  // how much, from 0 to 1
    static void show_crack(const Crack& crack, const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces);
    static void show_vein(const Vein& vein, const Now& now, std::vector<Particle>& shown);
    static void show_cluster(const Cluster& cluster, const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces);

    const RoomModels& rooms_;
    std::vector<Crack> cracks_;
    std::vector<Vein> veins_;
    std::vector<Cluster> clusters_;
};

}  // namespace beyond
