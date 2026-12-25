// The game's picture for a display with HDR, where a colour can be brighter than white.
//
// In place of the window the game gets a canvas whose numbers go on above 1. 1 is the white of ordinary programs, as in the window, and the same curve
// goes on above it: 1.65 shines three times as bright. So everything looks as it does in the window but for what somebody draws brighter. A shader
// makes of that what the display takes, candelas for a square metre and the wide colours of ITU-R BT.2020, and system/hdr_screen.h brings it there.
//
// As long as there is no such display nothing of that exists. Steam lets the player switch HDR at any time, so it looks once a second. If the way
// there is lost the game goes on in the window, and the log says why.
#pragma once

#include <cstdint>
#include <string>

#include "core/png.h"
#include "draw/gl.h"
#include "system/hdr_display.h"
#include "system/hdr_screen.h"
#include "system/window.h"

namespace beyond {

class HdrPicture {
public:
    // How bright the brightest of the game becomes, as so many times white. Displays that cannot do that get it softly bent into what they can.
    static constexpr float kBrightest = 1000.0f / 203;

    // All of them need the window's OpenGL context and leave its state changed.
    void start(const OpenGL& gl, Window& window);
    void stop();
    // For tests: from now on the game draws as for this display, but the picture goes nowhere. read_light() gives it.
    void pretend(const HdrDisplay& display);
    const HdrDisplay* pretended() const { return pretends_ ? &pretended_ : nullptr; }

    // Before every picture: does what the player has chosen (Window::hdr) and says what came of it. Whether the game draws on the canvas may change
    // here, and only here.
    void follow();
    bool is_on() const { return is_on_; }
    // Binds the canvas in the size of the window, and gives the framebuffer.
    uint32_t begin();
    // As it would be in the window: 4 bytes for each pixel, the lowest row first, and nothing brighter than white.
    void read(uint8_t* rgba) const { gl_->read_bright(0, 0, width_, height_, rgba); }
    // What the display gets, or would get.
    WidePixels read_light();
    // For tests: how many pixels of the canvas are what no window can show, no number at all, below 0 or with an alpha beyond 1.
    int count_wrong() const;

    // Brings it to the display and waits as Window::swap() does. False if it did not get there: then it has to go to the window, and is_on() says
    // whether the next one can be drawn here.
    bool show();
    bool show_again() { return is_on_ && way_.is_open() && way_.show_again(); }
    uint32_t texture() const { return texture_; }  // with the picture
    // After a picture has come to the window: closes the way to the display if it is not used any more. Before that an old picture would flash up.
    void leave();

private:
    void open();
    void close(const std::string& why);
    bool make_programs();
    void resize();
    float brightest() const;
    void announce();
    void draw_light(int width, int height, bool upside_down);

    const OpenGL* gl_ = nullptr;
    Window* window_ = nullptr;
    HdrDisplay display_, pretended_;
    HdrChoice chosen_;          // that it has done
    HdrScreen way_;
    bool can_be_ = false;       // Somebody could show it here.
    bool is_on_ = false, pretends_ = false;
    bool gave_up_ = false;      // until the player switches HDR off and on again
    double next_look_ = 0;      // at the display, in seconds
    uint32_t texture_ = 0, framebuffer_ = 0, target_ = 0;
    int width_ = 0, height_ = 0;  // of the canvas
    uint32_t program_ = 0, corners_ = 0;
    int turn_place_ = -1, rows_place_ = -1, bend_place_ = -1;
};

}  // namespace beyond
