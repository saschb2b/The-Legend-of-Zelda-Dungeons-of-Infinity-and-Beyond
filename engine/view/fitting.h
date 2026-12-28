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
// `around`: for an eye behind the player (follower.h). There the best quality has some more than the largest screens, too: leaves, rails and slates go
// through the picture as it turns, and with one pixel for each of the screen they flicker. Without `fine` it has as many as for the other eye.
Fitting fit_to(const Size& shown, Quality quality, int steps, bool around = false, bool fine = true);
// What that eye shows in a window of this size. Its picture is as wide as the window, but one that is a pixel high for a moment, while somebody pulls it, shows
// the room drawn out.
Size not_too_long(const Size& window);

// Where a window shows the game's picture, in its pixels. Beside that the same camera goes on, so that no bars are left.
struct Placing {
    Size window;
    int left = 0, top = 0;
    Size shown;
    // So many pixels of the game the camera shows beside that at most, or it would be another place. A screen of 32:9 has 213 of them on each side, and a phone of
    // 9:21 nearly 480 below and 236 above. Higher up the camera would look along the ground, and as far as the horizon.
    static constexpr double kMostBeside = 520, kMostAbove = 280;
    static constexpr TiltedCamera::Sides most() { return {kMostBeside, kMostAbove, kMostBeside, kMostBeside}; }
    bool operator==(const Placing& other) const { return window == other.window && left == other.left && top == other.top && shown == other.shown; }
};
// Whether a window was turned, like that of a phone, and not pulled. In a browser it is not the same one lying down, because the bars there take another part of it.
constexpr bool was_turned(const Size& before, const Size& now) { return (now.width > now.height) != (before.width > before.height); }
// So much more the camera has to show on each side, for a scene with that many pixels for the game's picture: whole ones of these.
TiltedCamera::Sides sides_of(const Placing& placing, const Size& scene);

}  // namespace beyond
