// Flakes of gold in the rock of the dark rooms of the mines, which flash in the light of whoever walks by with a lamp. They are always a part of its walls, and in the
// dark one sees nothing of them. Nothing of it is a line, for a crack in a wall says that a bomb opens it.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/chance.h"
#include "view/heroes.h"
#include "view/lighting.h"
#include "view/particles.h"
#include "view/rooms.h"
#include "view/wall_face.h"

namespace beyond {

class Glimmers {
public:
    explicit Glimmers(const RoomModels& rooms) : rooms_(rooms) {}

    void clear();
    void grow(const RoomModel& room, int place);  // always the same in the same one
    bool are_there() const { return !veins_.empty(); }

    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        float dark = 1;                 // how dark the room is
        Heroes heroes = {};
    };
    void show(const Now& now, std::vector<Particle>& shown) const;

private:
    struct Vein {
        std::vector<Particle> specks;
    };

    bool add_vein(const WallFace& face, int seed);
    static bool is_seen(const TiltedCamera& camera, const Particle& place);
    static void show_vein(const Vein& vein, const Now& now, std::vector<Particle>& shown);

    const RoomModels& rooms_;
    std::vector<Vein> veins_;
};

}  // namespace beyond
