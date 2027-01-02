// Tries the way of a picture to the display, without showing a window: turned displays, pictures that are shown again, and
// reading them for screenshots.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <vector>

#include "tests/no_window.h"
#include "tests/picture_rig.h"

using namespace beyond;

namespace {

void check_turn(const char* turn) {
    const std::string name = std::string("turned by ") + turn;
    Rig rig(turn);
    if (!rig.ready) return;
    rig.screen.keep(true);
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

    rig.screen.show();
    rig.find_mark(name);
    for (int i = 0; i < 2; i++) {
        rig.spoil_window();
        check(rig.screen.show_again(), name + ", again");
        rig.find_mark(name + ", shown again");
    }
    // The next picture does not find anything of the old one in its way.
    rig.screen.keep(false);
    rig.screen.begin();
    rig.draw();
    rig.screen.show();
    rig.find_mark(name + ", next picture");
}

// A display that is faster than the game gets each picture several times. All of them are the same, whatever the driver has in the window, and nothing
// shines through one. The second one was a copy out of the window once. On a Radeon with Windows 11 it came back brighter, and the title flickered white.
// A driver that copies well would hide that. So the window is spoilt before each of them is shown, and whoever takes a picture out of it is found anywhere.
void check_repeated() {
    Rig rig("0");
    if (!rig.ready) return;
    constexpr float kHalf = 0.5f;
    for (int i = 0; i < 2; i++) {
        const std::string name = i == 0 ? "a picture that is shown again" : "one after another that was not";
        rig.screen.keep(true);
        rig.screen.begin();
        const uint32_t canvas = rig.screen.framebuffer();
        check(canvas != 0, name + " is drawn beside the window");
        rig.draw(kHalf);
        rig.screen.keep(false);
        rig.screen.begin();
        check_same(rig.screen.framebuffer(), canvas, name + " stays there until it is shown");
        rig.spoil_window();
        rig.screen.show();
        rig.find_mark(name);
        for (int again = 0; again < 3; again++) {
            rig.spoil_window();
            check(rig.screen.show_again(), name + ", again");
            rig.find_mark(name + ", again");
        }
        rig.screen.begin();
        check_same(rig.screen.framebuffer(), 0u, "one that is not shown again goes right into the window");
        rig.draw(kHalf);
        rig.screen.show();
        rig.find_mark("one that is not shown again");
        check(!rig.screen.show_again(), "and nobody shows the one before it");
    }
    // Before the first picture of the game there is nothing to see. That is black, and not what happens to be in the window.
    for (const bool keeps : {false, true}) {
        rig.spoil_window();
        rig.screen.keep(keeps);
        rig.screen.begin();
        rig.screen.clear();
        rig.screen.show();
        const std::vector<uint8_t> pixels = rig.look_into(0);
        size_t black = 0;
        for (size_t i = 0; i < pixels.size(); i += 4) black += pixels[i] == 0 && pixels[i + 1] == 0 && pixels[i + 2] == 0 && pixels[i + 3] == 255;
        check_same(black, pixels.size() / 4, "black pixels where nobody draws");
    }
}

// On its way to the display a large picture loses nothing: every column has a red of its own and every row a green, with other ones beside it.
void check_every_pixel() {
    constexpr int kWide = 2560, kHigh = 1440;
    Rig rig("0", kWide, kHigh);
    if (!rig.ready) return;
    rig.screen.keep(true);
    rig.screen.begin();
    rig.gl.Enable(gl::kScissorTest);
    const auto draw_line = [&](int at, bool is_row) {
        const float light = static_cast<float>(at * 101 % 256) / 255;
        rig.gl.ColorMask(!is_row, is_row, 1, 1);
        rig.gl.ClearColor(light, light, 0, 1);
        if (is_row) rig.gl.Scissor(0, at, kWide, 1);
        else rig.gl.Scissor(at, 0, 1, kHigh);
        rig.gl.Clear(gl::kColourBuffer);
    };
    for (int x = 0; x < kWide; x++) draw_line(x, false);
    for (int y = 0; y < kHigh; y++) draw_line(y, true);
    rig.gl.ColorMask(1, 1, 1, 1);
    const std::vector<uint8_t> drawn = rig.look_into(rig.screen.framebuffer());
    check(drawn[4 * 7] == 7 * 101 % 256 && drawn[4 * 7 * kWide + 1] == 7 * 101 % 256, "the lines of a large picture");
    rig.screen.show();
    check(rig.look_into(0) == drawn, "a large picture comes to the window as it was drawn");
    rig.spoil_window();
    check(rig.screen.show_again() && rig.look_into(0) == drawn, "and so it does when it is shown again");
}

void check_companion() {
    Rig rig("0");
    if (!rig.ready) return;
    rig.screen.keep(true);
    rig.screen.begin();
    rig.draw();
    const Pixels upper = rig.screen.read();
    // A script surface begins at the top. Its first row is green and the last is blue.
    Companion& lower = rig.window.companion;
    lower.width = kWidth;
    lower.height = kHeight;
    const uint8_t rows[] = {0, 255, 0, 255, 0, 0, 255, 255};
    uint32_t texture = 0;
    rig.gl.GenTextures(1, &texture);
    rig.gl.BindTexture(gl::kTexture2D, texture);
    rig.gl.TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgba), 1, 2, 0, gl::kRgba, gl::kByte, rows);
    rig.gl.TexParameteri(gl::kTexture2D, gl::kMinFilter, gl::kNearest);
    rig.gl.TexParameteri(gl::kTexture2D, gl::kMagFilter, gl::kNearest);
    lower.texture = texture;
    SDL_setenv("BEYOND_TEST_COMPANION", "1", 1);
    const Pixels picture = rig.screen.read();
    check(picture.rgba[1] == 255 && picture.rgba[picture.rgba.size() - 2] == 255, "the second display is the right way up");
    SDL_setenv("BEYOND_TEST_COMPANION", "upper", 1);
    check(rig.screen.read().rgba == upper.rgba, "the two displays have separate pictures");
    rig.screen.show();
    check(lower.texture == 0, "the next picture needs a new surface from the game");
    rig.gl.DeleteTextures(1, &texture);
}

void check_not_kept() {
    Rig rig("0");
    if (!rig.ready) return;
    check(!rig.screen.show_again(), "there is nothing to show again at the beginning");
    rig.screen.begin();
    rig.draw();
    rig.screen.show();
    check(!rig.screen.show_again(), "a picture that was not kept cannot be shown again");
}

}  // namespace

int main(int, char**) {
    show_nothing();
    for (const char* turn : {"0", "90", "180", "270"}) check_turn(turn);
    check_not_kept();
    check_repeated();
    check_every_pixel();
    check_companion();
    SDL_Quit();
    return result();
}
