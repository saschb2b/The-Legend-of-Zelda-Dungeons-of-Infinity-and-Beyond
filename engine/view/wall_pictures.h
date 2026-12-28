// What hangs on the walls of a dungeon and changes while one looks at it: lights with two bowls of fire, and curtains of roots that a sword
// cuts. In the hall of the arcade these are the signs of glass tubes (arcade_neon.h). The game has them as things whose pictures lie flat on
// the wall. Here are their bodies.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/vector.h"
#include "view/wall_frame.h"
#include "view/wall_roots.h"
#include "view/walls.h"

namespace beyond {

struct WallPicture {
    enum Kind : uint8_t { kLit, kDark, kCurtain, kCut, kCutOverDoor, kNeon };
    const char* sprite;
    Kind kind;
    WallFrame::Side side;

    bool is_light() const { return kind <= kDark; }
    bool is_curtain() const { return kind >= kCurtain && kind <= kCutOverDoor; }
    // The upper left corner of its sprite, if this is where the game has the lamp of such a light: at the outer edge of its wall.
    void corner_of(double& x, double& y) const;
    // The same light without its fire.
    const WallPicture& put_out() const;
    // Where it hangs, if this is the upper left corner of its sprite. False if there is no wall.
    bool find_frame(const Walls& walls, double left, double top, WallFrame& frame) const;
    // The part of its drawing that has all the colours of its body, in the room.
    Rectangle coloured(const WallFrame& frame) const;
    // Which of its shapes it has there, on a wall of this kind (wall_styles.h). Two curtains beside each other should not be the same. Twice the number of the fires
    // before one comes to that (root_fires.h).
    int shape_of(const WallFrame& frame, int wall_kind) const;
    // Four corners for each face, in the order of solids.h, and the faces in that in which they have to be drawn. `fine` is as for models. A curtain that
    // has been cut falls as `fall` says (wall_roots.h).
    void add_faces(const WallFrame& frame, int shape, bool fine, std::vector<Corner>& to, const RootFall& fall = {}, int gate = 0) const;
    // The foot of each of the two flames of a light. One that would be in another wall is not there.
    static constexpr int kFlames = 2;
    static bool has_flame(const WallFrame& frame, int number);
    static Vector flame(const WallFrame& frame, int number);
    static double flame_height(const WallFrame& frame);
};

constexpr int kWallPictures = 31;
extern const WallPicture kWallPictureTable[kWallPictures];

}  // namespace beyond
