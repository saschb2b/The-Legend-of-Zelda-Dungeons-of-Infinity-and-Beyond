// The game's picture for a display with HDR, where a colour can be brighter than white.
//
// In place of the window the game gets a canvas whose numbers go on above 1. 1 is the white of ordinary programs, as in the window, and the same curve
// goes on above it: 1.65 shines three times as bright. So everything looks as it does in the window but for what somebody draws brighter. A shader
// makes of that what the way to the display takes, and system/hdr_way.h brings it there. In Steam's Game Mode those are candelas for a square metre in the
// wide colours of ITU-R BT.2020, on Windows the light itself. On a phone they are parts of the brightest that its display can show at this moment (headroom.h).
//
// As long as there is no such display nothing of that exists. Steam lets the player switch HDR at any time, and a phone may show its picture on another
// screen, so it looks once a second. If the way there is lost the game goes on in the window, and the log says why.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "app/headroom.h"
#include "core/png.h"
#include "draw/gl.h"
#include "system/hdr_display.h"
#include "system/hdr_way.h"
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
    // For tests: this is the way to the display, and this tells what that can do.
    void take_way(std::unique_ptr<HdrWay> way, std::function<HdrDisplay()> look);

    // Before every picture: does what the player has chosen (Window::hdr) and says what came of it. Whether the game draws on the canvas may change
    // here, and only here.
    void follow();
    bool is_on() const { return is_on_; }
    // Whether it draws light that is brighter than white. It goes on with that while the way to the display is made anew: the shaders for an ordinary
    // picture may not be translated yet, and the game would stand still for them.
    bool is_bright() const { return is_bright_; }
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
    bool show_again() { return is_on_ && way_ && way_->is_open() && way_->show_again(); }
    uint32_t texture() const { return texture_; }  // with the picture
    // After a picture has come to the window: closes the way to the display if it is not used any more. Before that an old picture would flash up.
    void leave();
    // An app on a phone is about to leave the display, and its window goes with it. Or the OpenGL context goes. After that everything begins anew.
    void rest();

private:
    void open();
    void close(const std::string& why);
    void forget_failures();
    bool make_programs();
    void resize();
    bool is_phone() const { return display_.headroom > 0; }
    float white() const { return is_phone() ? 1 : display_.white; }
    float brightest(bool whole = false) const;  // `whole`: whatever the display says it can do
    void announce();
    void look_back();
    void tell_headroom(double now);
    void draw_light(int width, int height, int turn, bool upside_down);

    const OpenGL* gl_ = nullptr;
    Window* window_ = nullptr;
    HdrDisplay display_, pretended_;
    HdrChoice chosen_;          // that it has done
    std::unique_ptr<HdrWay> way_;
    std::function<HdrDisplay()> look_;
    int in_window_ = 0;         // pictures that went there since it is no longer on
    Headroom headroom_;
    struct {
        float rests = 0, is_known = 0;  // The first is what the display gives for some time already, the second what the log says of that,
        double since = 0;
        int count = 0;                  // so many times until now
    } told_;
    bool can_be_ = false;       // Somebody could show it here.
    bool is_on_ = false, is_bright_ = false, pretends_ = false;
    bool gave_up_ = false;      // until the player switches HDR off and on again, or
    double tries_again_ = 0;    // until this moment, in seconds, if it is not 0
    int failures_ = 0;
    int taken_ = 0;             // so many pictures by the display, up to the number at which the log says that it holds
    uint32_t tried_ = 0, last_seen_ = 0;  // the pictures while HDR is on trial, and what the display had when the program looked last
    double next_look_ = 0;      // at the display
    uint32_t texture_ = 0, framebuffer_ = 0, target_ = 0;
    int width_ = 0, height_ = 0;  // of the canvas
    uint32_t program_ = 0, corners_ = 0;
    int turn_place_ = -1, rows_place_ = -1, bend_place_ = -1;
};

}  // namespace beyond
