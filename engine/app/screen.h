// The way of a finished picture to the display.
//
// Usually the game draws right into the window. Two things need more: a display that is built in on its side gets the picture
// turned, and a display that is faster than the game gets the same picture several times. For both the game draws into a texture,
// and that is painted over the window as often as it is needed. So a picture and its repetition take the same way and cannot differ.
// Nothing is ever copied out of the window to be shown again: on a Radeon with Windows 11 such copies came back brighter than the
// picture was, and the title flickered white. A display with HDR has a way of its own (hdr_picture.h).
//
// These functions use OpenGL and leave its state changed. Code that remembers the state itself has to be told: call them between
// Graphics::suspend() and resume().
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "app/hdr_picture.h"
#include "core/png.h"
#include "draw/gl.h"
#include "system/window.h"

namespace beyond {

class Screen {
public:
    // Needs the window's OpenGL context, and so do all others. False with a reason if something is missing.
    // Afterwards the framebuffer is bound that stands for the window from now on. On a turned display that is not 0.
    bool start(Window& window, std::string& error);
    void stop();
    // The same with a new context in place of one that was lost
    bool renew(std::string& error);

    // Who made the driver, what draws, and the version of OpenGL with that of the driver, in the driver's words.
    std::string maker() const { return text(gl::kVendor); }
    std::string chip() const;
    std::string driver() const { return text(gl::kVersion); }
#if defined(BEYOND_SDL_FLAT)
    const char* language() const { return "SDL geometry"; }
#else
    const char* language() const { return gl_.takes_es_shaders ? "GLSL ES 1.00" : "GLSL 1.20"; }  // that shaders are given to it in
#endif
    // Whether the pictures after this one may have to be shown again.
    void keep(bool on) { keeps_ = on; }
    // Before anybody draws something of a picture: follows the window's size and binds the framebuffer to draw into, which can be another one in the
    // next picture.
    void begin();
    void clear();  // makes all of it black, where nobody else draws anything
    uint32_t framebuffer() const { return bound_; }
    // Whether colours that go on above 1 are brighter than white there, because the display has HDR.
    bool is_bright() const { return hdr_.is_bright(); }
    // For tests: draws as for such a display, whatever is there.
    void pretend(const HdrDisplay& display) { hdr_.pretend(display); }
    void take_way(std::unique_ptr<HdrWay> way, std::function<HdrDisplay()> look) { hdr_.take_way(std::move(way), std::move(look)); }
    // What was drawn into the whole window since begin().
    Pixels read();
    WidePixels read_light() { return hdr_.read_light(); }  // and what a display with HDR gets of it
    int count_wrong() const { return hdr_.count_wrong(); }  // pixels of that which are no colour
    void show();
    // Shows the last picture once more, if it was kept. False if not.
    bool show_again();
    // An app on a phone is about to leave the display.
    void rest() { hdr_.rest(); }
    // Waits until the graphics chip has drawn everything that it was told to.
    void wait();
    void start_chip();  // It begins at once with that, and not only when the picture is shown.

private:
    std::string text(uint32_t what) const;
    bool resize();
    void paint(uint32_t texture, const Companion* lower = nullptr);
    void make_opaque();

    Window* window_ = nullptr;
    OpenGL gl_;
    void(BEYOND_GL_CALL* finish_)() = nullptr;
    void(BEYOND_GL_CALL* flush_)() = nullptr;
    uint32_t window_framebuffer_ = 0;  // 0 on most systems
    uint32_t bound_ = 0;
    uint32_t program_ = 0, corners_ = 0;
    int turn_place_ = -1;
    uint32_t texture_ = 0, framebuffer_ = 0;
    int width_ = 0, height_ = 0;       // of the texture
    bool can_paint_ = false;           // The driver can draw into it.
    bool is_among_windows_ = false;    // Others may lie behind it.
    bool turned_ = false;
    bool keeps_ = false;
    bool is_aside_ = false;            // This picture is drawn into the texture.
    bool kept_ = false;                // The texture has the picture that was shown last.
    bool begun_ = false;               // a picture that is not shown yet
    HdrPicture hdr_;
};

}  // namespace beyond
