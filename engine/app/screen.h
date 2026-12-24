// The way of a finished picture to the display.
//
// Usually the game draws right into the window. Two things need more: a display that is built in on its side gets the picture
// turned, and a display that is faster than the game gets the same picture several times. For both the picture is kept in a
// texture.
//
// These functions use OpenGL and leave its state changed. Code that remembers the state itself has to be told: call them between
// Graphics::suspend() and resume().
#pragma once

#include <cstdint>
#include <string>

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
    const char* language() const { return gl_.takes_es_shaders ? "GLSL ES 1.00" : "GLSL 1.20"; }  // that shaders are given to it in

    // Before the game draws a picture: follows the window's size and binds the framebuffer to draw into.
    void begin();
    // What was drawn into the whole window since begin().
    Pixels read();
    // Shows the picture. With `keep` it can be shown again afterwards.
    void show(bool keep);
    // Shows the last picture once more, if it was kept. False if not.
    bool show_again();
    // Waits until the graphics chip has drawn everything that it was told to.
    void wait();

private:
    std::string text(uint32_t what) const;
    void resize();
    void paint();

    Window* window_ = nullptr;
    OpenGL gl_;
    void(BEYOND_GL_CALL* copy_)(uint32_t target, int level, int to_x, int to_y, int x, int y, int width, int height) = nullptr;
    void(BEYOND_GL_CALL* finish_)() = nullptr;
    uint32_t window_framebuffer_ = 0;  // 0 on most systems
    uint32_t program_ = 0, corners_ = 0;
    int turn_place_ = -1;
    uint32_t texture_ = 0, framebuffer_ = 0;
    int width_ = 0, height_ = 0;       // of the texture
    bool turned_ = false;
    bool kept_ = false;
};

}  // namespace beyond
