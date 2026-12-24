// What shines a little by itself in the dark rooms of the mines: ore that catches the light of whoever walks by, and crystals at the foot of a
// wall. They tell where a room ends, and are always a part of its walls, so nobody takes them for anything else. Nothing of it is a line, for
// a crack in a wall says that a bomb opens it.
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
    bool are_there() const { return !veins_.empty() || !clusters_.empty(); }

    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        float dark = 1;                 // how dark the room is
        float time = 0;                 // steps
        bool has_link = false;
        float link_x = 0, link_y = 0;
    };
    void show(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const;

private:
    struct Vein {
        std::vector<Particle> specks;
        float own = 0;
    };
    struct Cluster {
        Particle foot;
        float own = 0;
    };

    bool add_vein(const WallFace& face, int seed);
    static bool is_seen(const TiltedCamera& camera, const Particle& place);
    static void show_vein(const Vein& vein, const Now& now, std::vector<Particle>& shown);
    static void show_cluster(const Cluster& cluster, const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces);

    const RoomModels& rooms_;
    std::vector<Vein> veins_;
    std::vector<Cluster> clusters_;
};

}  // namespace beyond
