// How large the scene is drawn for a screen. Plain numbers in and out, so it can be tested by itself.
#pragma once

#include "view/camera.h"
#include "view/quality.h"

namespace beyond {

struct Size {
    int width = 0, height = 0;
    bool operator==(const Size& other) const { return width == other.width && height == other.height; }
    bool operator!=(const Size& other) const { return !(*this == other); }
};

// So many pixels of a canvas show one of the game.
struct Density {
    float across = 1, down = 1;
};

struct Fitting {
    Size scene;     // the canvas on which it is drawn
    Size finished;  // what the lens makes of it, for the place on the screen where the game shows the room
    bool operator!=(const Fitting& other) const { return scene != other.scene || finished != other.finished; }
};

// Whole numbers of pixels for one of the game which just fill a place of this size.
int steps_in(const Size& shown);

// For a room that is shown in this size. The finished picture has as many pixels as that, so nobody has to stretch it. So has the scene
// in full quality, and more in the best one. The others have less to do: 2 to 4 pixels of the scene for one of the game.
// With fewer steps than the screen could show the scene is coarser.
constexpr int kLeastSteps = 2, kPlainSteps = 4;
// Where the smallest quality takes too long with two, it has a single one. What is drawn in pixels then lies on whole ones of the scene
// (TiltedCamera::in_pixels), so it stays as sharp as in the flat picture, and the lens has done with it before it is enlarged (Lens::Sources).
constexpr int kCoarseSteps = 1;
Fitting fit_to(const Size& shown, Quality quality, int steps);

// Where a window shows the game's picture, in its pixels. Beside that the same camera goes on, so that no bars are left.
struct Placing {
    Size window;
    int left = 0, top = 0;
    Size shown;
    // So many pixels of the game the camera shows beside that at most, or it would be another place. A screen of 32:9 has 213 of them on each side, and a phone of
    // 9:21 nearly 480 below and 236 above. Higher up the camera would look along the ground, and as far as the horizon.
    static constexpr double kMostBeside = 520, kMostAbove = 280;
};
// So much more the camera has to show on each side, for a scene with that many pixels for the game's picture: whole ones of these.
TiltedCamera::Sides sides_of(const Placing& placing, const Size& scene);

}  // namespace beyond
