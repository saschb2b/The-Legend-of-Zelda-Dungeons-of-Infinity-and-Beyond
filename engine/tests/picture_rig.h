// A small window that nobody sees, with the way of a picture to it, for the tests of app/screen.h and app/hdr_picture.h.
#pragma once

#include <SDL.h>

#include <cmath>
#include <string>
#include <vector>

#include "app/screen.h"
#include "tests/system_checks.h"

namespace beyond {

constexpr int kWidth = 320, kHeight = 240;
constexpr int kLeft = 40, kTop = 150, kSide = 20;  // of a white mark in the picture

struct Rig {
    Window window;
    Screen screen;
    OpenGL gl;
    bool ready = false;

    explicit Rig(const char* turn, int width = kWidth, int height = kHeight, const HdrChoice& hdr = {}) {
        SDL_setenv("BEYOND_TURN", turn, 1);
        WindowSettings settings;
        settings.title = "test";
        settings.width = width;
        settings.height = height;
        settings.full_screen = false;
        settings.hidden = settings.has_alpha = true;
        settings.hdr = hdr;
        std::string error;
        ready = window.open(settings, error) && screen.start(window, error) && gl.load(Window::find_function) == nullptr;
        check(ready, std::string("a window that is turned by ") + turn + ": " + error);
        constexpr uint32_t kAlphaBits = 0x0D55;
        int alpha = 0;
        if (ready) gl.GetIntegerv(kAlphaBits, &alpha);
        check(alpha > 0, "the window has an alpha");
    }
    ~Rig() {
        screen.stop();
        window.close();
    }

    // A dark red picture with the mark.
    void draw(float alpha = 1) {
        gl.Disable(gl::kScissorTest);
        gl.ClearColor(0.2f, 0, 0, alpha);
        gl.Clear(gl::kColourBuffer);
        gl.Enable(gl::kScissorTest);
        gl.Scissor(kLeft, kHeight - kTop - kSide, kSide, kSide);
        gl.ClearColor(1, 1, 1, alpha);
        gl.Clear(gl::kColourBuffer);
    }
    void spoil_window() {
        gl.BindFramebuffer(gl::kFramebuffer, 0);
        gl.Disable(gl::kScissorTest);
        gl.ClearColor(0, 0, 1, 1);
        gl.Clear(gl::kColourBuffer);
    }

    // What is in one of them, the lowest row first.
    std::vector<uint8_t> look_into(uint32_t framebuffer) {
        const int width = window.pixel_width(), height = window.pixel_height();
        std::vector<uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
        gl.BindFramebuffer(gl::kFramebuffer, framebuffer);
        gl.PixelStorei(gl::kPackAlignment, 1);
        gl.ReadPixels(0, 0, width, height, gl::kRgba, gl::kByte, pixels.data());
        return pixels;
    }

    // Looks for the mark in what the display gets, and gives the place in the picture where a finger on it would be.
    void find_mark(const std::string& name) {
        const int width = window.pixel_width(), height = window.pixel_height();
        const std::vector<uint8_t> pixels = look_into(0);
        double across = 0, down = 0;
        int count = 0, others = 0, clear = 0;
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                const uint8_t* pixel = &pixels[4 * (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x))];
                if (pixel[0] == 255 && pixel[1] == 255 && pixel[2] == 255) {
                    count++;
                    across += x + 0.5;
                    down += height - y - 0.5;
                } else if (pixel[0] != 51 || pixel[1] != 0 || pixel[2] != 0) {
                    others++;
                }
                clear += pixel[3] != 255;
            }
        }
        check_same(count, kSide * kSide, name + ", size of the mark");
        check_same(others, 0, name + ", pixels of another colour");
        check_same(clear, 0, name + ", pixels through which others shine");
        if (count == 0) return;
        float x = static_cast<float>(across / count / width), y = static_cast<float>(down / count / height);
        window.finger_to_picture(x, y);
        check(std::fabs(x - (kLeft + kSide / 2)) < 0.01f && std::fabs(y - (kTop + kSide / 2)) < 0.01f,
              name + ", a finger on the mark: " + std::to_string(x) + ", " + std::to_string(y));
    }
};

}  // namespace beyond
