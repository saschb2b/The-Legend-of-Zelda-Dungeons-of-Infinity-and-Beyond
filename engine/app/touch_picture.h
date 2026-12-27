// What a phone shows besides the game: the buttons of system/touch_controls.h on top of everything, and the window around the game's
// picture where that does not fill it.
//
// These functions use OpenGL and leave its state changed, like those of Screen.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "draw/gl.h"
#include "system/touch_controls.h"
#include "system/window.h"

namespace beyond {

class TouchPicture {
public:
    // Needs the window's OpenGL context, like all others, and the file touch/controls.png. It is kept until stop(). False with a
    // reason if something is wrong with them, then only the buttons are missing.
    bool start(Bytes picture, std::string& error);
    bool started() const { return started_; }
    void stop();
    void forget() { *this = {}; }  // its context is gone with all that is in it. It can be started again

    // Into the framebuffer that is bound, which stands for the whole window. `time` is in seconds and moves the buttons. The game's picture may go on
    // around its part of the window, `is_full`. Then there are only these. `is_new`: the first picture of a step.
    void draw(TouchControls& touch, Window& window, double time, bool is_full, bool is_new);

private:
    // A corner of a triangle.
    struct Corner {
        float x, y;           // as OpenGL counts them, -1 to 1
        float u, v, opacity;  // the place in the picture
    };

    void add(float x, float y, float width, float height, float u, float v, float u_width, float v_height, float opacity);
    void draw_corners(uint32_t program, size_t first, size_t end);

    bool started_ = false;
    OpenGL gl_;
    uint32_t buttons_ = 0, around_ = 0;  // programs
    int game_place_ = -1, height_place_ = -1, light_place_ = -1;
    uint32_t texture_ = 0, buffer_ = 0;
    float row_height_ = 1;               // of a row of its places, compared to all of it
    float width_ = 1, height_ = 1;       // of the window
    double filled_ = -1000;              // when the game's picture filled it for the last time
    std::vector<Corner> corners_;
};

}  // namespace beyond
