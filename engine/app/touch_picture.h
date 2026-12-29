// What a phone shows besides the game: the buttons of system/touch_controls.h on top of everything, and the window around the game's
// picture where that does not fill it.
//
// These functions use OpenGL and leave its state changed, like those of Screen.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"
#include "draw/gl.h"
#include "draw/graphics.h"
#include "language/texts.h"
#include "system/touch_editor.h"
#include "system/window.h"

namespace beyond {

class TouchPicture {
public:
    // Needs the window's OpenGL context, like all others, and the file touch/controls.png. It is kept until stop(). False with a
    // reason if something is wrong with them, then only the buttons are missing.
    bool start(Bytes picture, std::string& error, const std::vector<uint8_t>& labels);
    bool started() const { return started_; }
    void stop();
    void forget() { *this = {}; }  // its context is gone with all that is in it. It can be started again

    // Gives PAUSE, BAG and STATUS their words in the language of these texts. `letters` is the file touch/letters.txt.
    void name(TouchControls& touch, const Texts& texts, std::string_view letters);
    const std::string& language() const { return language_; }  // that of the last time

    // Into the framebuffer that is bound, which stands for the whole window. `time` is in seconds and moves the buttons. While the editor is on, each of them has a
    // frame, and what is picked has a golden one with a handle. The game's picture may go on around its part of the window, `is_full`. Then there are only these.
    // What lies on a button is a surface of `graphics`, whose picture is complete. `is_new`: the first picture of a step.
    void draw(TouchControls& touch, const TouchEditor& editor, const Graphics& graphics, Window& window, double time, bool is_full, bool is_new);

private:
    // A corner of a triangle.
    struct Corner {
        float x, y;           // as OpenGL counts them, -1 to 1
        float u, v, opacity;  // the place in the picture
        float covers;         // 1, or 0 for what only adds its light
    };
    // A box with round corners, or the line around it. All of it is in pixels of the window.
    struct Mark {
        float x, y, width, height;
        uint32_t colour;  // 0xRRGGBB
        float opacity;
        float round = 0;  // the radius of its corners
        float line = 0;   // how wide the line is, or 0 for all of the box
        float soft = 1;   // so wide its edge is
        float turn = 0;   // around its middle, in degrees
    };

    void add(float x, float y, float width, float height, float u, float v, float u_width, float v_height, float opacity, float covers = 1);
    void draw_corners(uint32_t program, size_t first, size_t end);
    void add_mark(const Mark& mark);
    void add_ring(float x, float y, float radius, float line, uint32_t colour, float opacity, float soft = 1);
    void add_disc(const TouchControls::Disc& disc, bool still);
    void draw_things(const TouchControls& touch, const Graphics& graphics, size_t corner);
    void add_of_editor(Mark mark);
    void add_line(const TouchEditor::Line& line);
    void add_frame(const TouchControls::Shape& shape, float beside, uint32_t colour, float opacity);
    void add_handle(const TouchControls::Shape& handle, bool rises);
    void add_frames(const TouchControls& touch, const TouchEditor& editor);
    void draw_marks(size_t corner, size_t first, size_t end);

    bool started_ = false;
    OpenGL gl_;
    uint32_t buttons_ = 0, around_ = 0, marks_ = 0;  // programs
    int game_place_ = -1, height_place_ = -1, light_place_ = -1, shape_place_ = -1, soft_place_ = -1, colour_place_ = -1;
    uint32_t texture_ = 0, buffer_ = 0;
    float row_height_ = 1;               // of a row of its places, compared to all of it
    float width_ = 1, height_ = 1;       // of the window
    float unit_ = 1;                     // pixels
    double filled_ = -1000;              // when the game's picture filled it for the last time
    std::string language_, extra_;
    double drawn_ = -1000;               // when this was drawn for the last time
    float edits_ = 0;                    // how much there is of the editor, 0 to 1
    std::vector<Corner> corners_;
    std::vector<Mark> shapes_;           // with six corners each
};

}  // namespace beyond
