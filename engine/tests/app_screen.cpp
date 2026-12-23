// Tries the way of a picture to the display, without showing a window: turned displays, pictures that are shown again, and
// reading them for screenshots.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <cmath>

#include "app/screen.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr int kWidth = 320, kHeight = 240;
constexpr int kLeft = 40, kTop = 150, kSide = 20;  // of a white mark in the picture

struct Rig {
    Window window;
    Screen screen;
    OpenGL gl;
    bool ready = false;

    explicit Rig(const char* turn) {
        SDL_setenv("BEYOND_TURN", turn, 1);
        WindowSettings settings;
        settings.title = "test";
        settings.width = kWidth;
        settings.height = kHeight;
        settings.full_screen = false;
        settings.hidden = true;
        std::string error;
        ready = window.open(settings, error) && screen.start(window, error) && gl.load(Window::find_function) == nullptr;
        check(ready, std::string("a window that is turned by ") + turn + ": " + error);
    }
    ~Rig() {
        screen.stop();
        window.close();
    }

    // A dark red picture with the mark.
    void draw() {
        gl.Disable(gl::kScissorTest);
        gl.ClearColor(0.2f, 0, 0, 1);
        gl.Clear(gl::kColourBuffer);
        gl.Enable(gl::kScissorTest);
        gl.Scissor(kLeft, kHeight - kTop - kSide, kSide, kSide);
        gl.ClearColor(1, 1, 1, 1);
        gl.Clear(gl::kColourBuffer);
    }
    void spoil_window() {
        gl.BindFramebuffer(gl::kFramebuffer, 0);
        gl.Disable(gl::kScissorTest);
        gl.ClearColor(0, 0, 1, 1);
        gl.Clear(gl::kColourBuffer);
    }

    // Looks for the mark in what the display gets, and gives the place in the picture where a finger on it would be.
    void find_mark(const std::string& name) {
        const int width = window.pixel_width(), height = window.pixel_height();
        std::vector<uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
        gl.BindFramebuffer(gl::kFramebuffer, 0);
        gl.ReadPixels(0, 0, width, height, gl::kRgba, gl::kByte, pixels.data());
        double across = 0, down = 0;
        int count = 0, others = 0;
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
            }
        }
        check_same(count, kSide * kSide, name + ", size of the mark");
        check_same(others, 0, name + ", pixels of another colour");
        if (count == 0) return;
        float x = static_cast<float>(across / count / width), y = static_cast<float>(down / count / height);
        window.finger_to_picture(x, y);
        check(std::fabs(x - (kLeft + kSide / 2)) < 0.01f && std::fabs(y - (kTop + kSide / 2)) < 0.01f,
              name + ", a finger on the mark: " + std::to_string(x) + ", " + std::to_string(y));
    }
};

void check_turn(const char* turn) {
    const std::string name = std::string("turned by ") + turn;
    Rig rig(turn);
    if (!rig.ready) return;
    rig.screen.begin();
    rig.draw();
    const Pixels pixels = rig.screen.read();
    check(pixels.width == kWidth && pixels.height == kHeight, name + ", size of a screenshot");
    const auto red_and_green = [&](int x, int y) {
        const uint8_t* pixel = &pixels.rgba[4 * static_cast<size_t>(y * kWidth + x)];
        check_same<int>(pixel[3], 255, name + ", nothing shines through");
        return pixel[0] * 1000 + pixel[1];
    };
    check_same(red_and_green(kLeft, kTop), 255255, name + ", first pixel of the mark in a screenshot");
    check_same(red_and_green(kLeft + kSide - 1, kTop + kSide - 1), 255255, name + ", its last pixel");
    check_same(red_and_green(kLeft - 1, kTop), 51000, name + ", the one before");
    check_same(red_and_green(kLeft, kTop + kSide), 51000, name + ", the one below");

    rig.screen.show(true);
    rig.find_mark(name);
    for (int i = 0; i < 2; i++) {
        rig.spoil_window();
        check(rig.screen.show_again(), name + ", again");
        rig.find_mark(name + ", shown again");
    }
    // The next picture does not find anything of the old one in its way.
    rig.screen.begin();
    rig.draw();
    rig.screen.show(false);
    rig.find_mark(name + ", next picture");
}

void check_not_kept() {
    Rig rig("0");
    if (!rig.ready) return;
    check(!rig.screen.show_again(), "there is nothing to show again at the beginning");
    rig.screen.begin();
    rig.draw();
    rig.screen.show(false);
    check(!rig.screen.show_again(), "a picture that was not kept cannot be shown again");
}

}  // namespace

int main(int, char**) {
    SDL_setenv("SDL_VIDEODRIVER", "offscreen", 1);  // whatever the caller says: nothing may appear
    for (const char* turn : {"0", "90", "180", "270"}) check_turn(turn);
    check_not_kept();
    SDL_Quit();
    return result();
}
