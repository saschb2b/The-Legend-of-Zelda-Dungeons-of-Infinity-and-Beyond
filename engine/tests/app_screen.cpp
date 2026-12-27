// Tries the way of a picture to the display, without showing a window: turned displays, pictures that are shown again, and
// reading them for screenshots.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <algorithm>
#include <cmath>

#include "app/screen.h"
#include "tests/no_window.h"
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

    explicit Rig(const char* turn, int width = kWidth, int height = kHeight) {
        SDL_setenv("BEYOND_TURN", turn, 1);
        WindowSettings settings;
        settings.title = "test";
        settings.width = width;
        settings.height = height;
        settings.full_screen = false;
        settings.hidden = settings.has_alpha = true;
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

// How bright one of the three colours of a pixel is that a display with HDR gets, in candelas for a square metre.
double candelas(const WidePixels& light, int x, int y, int colour) {
    const double power = std::pow(light.rgb[static_cast<size_t>(3 * (y * light.width + x) + colour)] / 65535.0, 1 / 78.84375);
    return 10000 * std::pow(std::max(power - 0.8359375, 0.0) / (18.8515625 - 18.6875 * power), 1 / 0.1593017578125);
}

void check_near(double is, double wanted, const std::string& what) {
    check(std::fabs(is - wanted) < 0.01 * wanted + 0.05, what + ": " + std::to_string(is) + " candelas instead of " + std::to_string(wanted));
}

// What a display with HDR gets of a picture. White has 203 candelas there, and a colour goes on above it with the same curve.
void check_hdr() {
    Rig rig("0");
    if (!rig.ready) return;
    check(!rig.screen.is_bright(), "there is no HDR here");
    rig.screen.begin();
    rig.draw();
    const Pixels before = rig.screen.read();
    HdrDisplay display;
    display.on = true;
    for (const float brightest : {5000.0f, 800.0f}) {
        display.brightest = brightest;
        rig.screen.pretend(display);
        rig.screen.begin();
        check(rig.screen.is_bright() && rig.screen.framebuffer() != 0, "a picture for HDR has a canvas of its own");
        rig.draw();
        check(rig.screen.read().rgba == before.rgba, "which looks as in the window");
        // Two corners shine as bright as nothing in a window can, one of them more than any display.
        constexpr float kShining = 1.6f, kGlaring = 4;
        rig.gl.Scissor(0, 0, 10, 10);
        rig.gl.ClearColor(kShining, kShining, kShining, 1);
        rig.gl.Clear(gl::kColourBuffer);
        rig.gl.Scissor(kWidth - 10, 0, 10, 10);
        rig.gl.ClearColor(kGlaring, kGlaring, kGlaring, 1);
        rig.gl.Clear(gl::kColourBuffer);
        check_same(rig.screen.count_wrong(), 0, "pixels that are no colour");
        const Pixels cut = rig.screen.read();
        check(cut.rgba[4 * static_cast<size_t>((kHeight - 1) * kWidth)] == 255, "in an ordinary picture that is white");
        const WidePixels light = rig.screen.read_light();
        if (light.width != kWidth || light.height != kHeight || light.rgb.size() != static_cast<size_t>(3 * kWidth * kHeight)) return check(false, "the size of what the display gets");
        for (int colour = 0; colour < 3; colour++) {
            check_near(candelas(light, kLeft + 1, kTop + 1, colour), 203, "white");
            // Of the dark red some is green for the wide colours: 0.6274, 0.0691 and 0.0164 of it are the three.
            constexpr double kParts[] = {0.6274, 0.0691, 0.0164};
            check_near(candelas(light, 5, 5, colour), 203 * std::pow(0.2, 2.2) * kParts[colour], "a dark red");
            check_near(candelas(light, 2, kHeight - 2, colour), 203 * std::pow(kShining, 2.2), "what shines");
            check_near(candelas(light, kWidth - 2, kHeight - 2, colour), std::min(brightest, 1000.0f), "what glares, no more than was announced");
        }
        // What is no number does not reach the display, and a test finds it.
        rig.gl.Enable(gl::kScissorTest);
        rig.gl.Scissor(0, 0, 10, 10);
        rig.gl.ClearColor(NAN, NAN, NAN, NAN);
        rig.gl.Clear(gl::kColourBuffer);
        rig.gl.Scissor(kWidth - 10, 0, 10, 10);
        rig.gl.ClearColor(0.5f, -0.5f, 0.5f, 1);
        rig.gl.Clear(gl::kColourBuffer);
        check_same(rig.screen.count_wrong(), 200, "pixels that are no colour in two corners");
        const WidePixels dark = rig.screen.read_light();
        check_near(candelas(dark, 2, kHeight - 2, 0), 0, "what is no number");
        rig.screen.begin();
        rig.draw();
        rig.screen.show();
        check(!rig.screen.show_again(), "there is nobody to show it again");
        rig.find_mark("a picture for HDR in the window");
    }
}

// What the player chooses for such a display is done before the next picture, and the window knows what came of it.
void check_choice() {
    Rig rig("0");
    if (!rig.ready) return;
    HdrChoice& choice = rig.window.hdr;
    // Whether the next picture is one for HDR, and what is said about that then
    const auto expect = [&](bool bright, HdrChoice::State state, const std::string& what) {
        rig.screen.begin();
        rig.draw();
        check_same(rig.screen.is_bright(), bright, what);
        check_same<int>(choice.state, state, what + ", what the window says");
    };
    const auto expect_white = [&](float wanted, const std::string& what) {
        expect(true, HdrChoice::kShown, what);
        const WidePixels light = rig.screen.read_light();
        if (light.width == kWidth && light.height == kHeight) check_near(candelas(light, kLeft + 1, kTop + 1, 0), wanted, what);
        else check(false, what + ": a picture");
        rig.screen.show();
    };
    expect(false, HdrChoice::kNowhere, "a display without HDR");
    rig.screen.show();
    HdrDisplay display;
    display.on = true;
    display.white = 230;
    rig.screen.pretend(display);
    expect_white(230, "the white of other programs");
    choice.white = 120;
    expect_white(120, "a white of the player's own");
    choice.white = 3;
    expect_white(80, "one that nobody could see");
    choice.white = 4000;
    expect_white(500, "one that would be too much for every eye");
    choice.white = 0;
    expect_white(230, "that of other programs again");
    choice.wanted = false;
    expect(false, HdrChoice::kPossible, "the player wants no HDR");
    choice.wanted = true;
    expect(false, HdrChoice::kPossible, "nothing changes in the middle of a picture");
    rig.screen.show();
    expect_white(230, "but with the next one");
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
    check_hdr();
    check_choice();
    SDL_Quit();
    return result();
}
