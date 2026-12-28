// The four sides of whom the game only draws as its own eye in the south sees them: a soldier who walks to the north shows the back. For an eye that
// goes around the player it is who walks away from it. Which pictures show the same from four sides their names say: sEnemy_Rat_Walk_Up, _Right,
// _Down and _Left.
#pragma once

#include <unordered_map>
#include <vector>

#include "data/game.h"
#include "view/camera.h"

namespace beyond {

class Sides {
public:
    explicit Sides(const Game& game) : game_(game) {}

    void begin(bool jumped);  // a picture. After a jump of the camera nobody hesitates any more
    // So many quarters of a turn to the right the eye looks past the north when it looks at somebody there. It hesitates at the borders, so that nobody
    // turns to and fro.
    int quarter(int instance, double x, double y, const TiltedCamera& camera);
    // The picture that shows from there what this one shows from the south. Where there is none it stays, and -1 where there is nothing to be seen
    // from there: a face or a mouth.
    int seen(int sprite, int quarters);

    static constexpr int kWays = 4;  // up, right, down and left

private:
    void read_names();
    struct Side {
        int way = -1;           // to which it looks. Below 0: it has no other sides
        int all[kWays] = {-1, -1, -1, -1};
        bool is_part = false;   // of a face
    };

    const Game& game_;
    std::vector<Side> sides_;
    std::unordered_map<int, int> quarters_;  // of the instances
};

}  // namespace beyond
