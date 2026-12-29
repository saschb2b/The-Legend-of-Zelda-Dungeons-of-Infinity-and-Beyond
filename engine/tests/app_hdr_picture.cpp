// Tries the picture for a display with HDR, without showing a window: what the display gets of it, what the player has chosen, and what happens while one plays.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

#include "tests/no_window.h"
#include "tests/picture_rig.h"

using namespace beyond;

namespace {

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
    rig.window.hdr.wanted = true;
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
    display.on = display.measured = true;
    display.white = 230;
    choice.wanted = true;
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
    // The brightest light is what the player has measured, or what the display says.
    const auto expect_light = [&](float wanted, const std::string& what) {
        rig.screen.begin();
        rig.gl.Disable(gl::kScissorTest);
        rig.gl.ClearColor(4, 4, 4, 1);
        rig.gl.Clear(gl::kColourBuffer);
        const WidePixels light = rig.screen.read_light();
        if (light.width == kWidth && light.height == kHeight) check_near(candelas(light, 5, 5, 0), wanted, what);
        else check(false, what + ": a picture");
        rig.screen.show();
    };
    expect_light(800, "the brightest of the display");
    choice.light = 450;
    expect_light(450, "the brightest that the player has measured");
    check(choice.says_white == 230 && choice.says_light == 800, "what the system says stays known");
    choice.light = 10000;
    expect_light(230 * 1000.0f / 203, "the brightest that the game has");
    choice.light = 0;
    expect_light(800, "and that of the display again");
    // The page to set it shows more than the display says it can do, for as long as it asks for that.
    choice.whole = HdrChoice::kSome;
    for (int i = 1; i < HdrChoice::kSome; i++) expect_light(230 * 1000.0f / 203, "all that the game has");
    expect_light(800, "and that of the display as soon as nobody asks any more");
    choice.wanted = false;
    expect(false, HdrChoice::kPossible, "the player wants no HDR");
    choice.wanted = true;
    expect(false, HdrChoice::kPossible, "nothing changes in the middle of a picture");
    rig.screen.show();
    expect_white(230, "but with the next one");
}

// A way to a display as the game uses it, that ends in a texture.
struct TriedWay final : HdrWay {
    struct Seen {
        int opened = 0, closed = 0, let_go = 0, shown = 0, turn = 0;
        bool is_open = false, is_outdated = false, fails = false, is_missing = false;
        float headroom = 4, announced = 0;
        uint32_t texture = 0, last = 0;
        int looks = 0;
    };
    explicit TriedWay(Seen& all) : seen(all) {}

    bool open(SDL_Window*, std::string& reason) override {
        reason = why;
        seen.opened++;
        seen.is_outdated = false;
        return seen.is_open = !seen.is_missing;
    }
    void close() override { seen.closed += std::exchange(seen.is_open, false); }
    void let_go() override {
        close();
        seen.let_go++;
    }
    int pictures_until_closed() const override { return 3; }
    bool is_open() const override { return seen.is_open; }
    bool is_outdated() const override { return seen.is_outdated; }
    uint32_t begin() override { return seen.texture; }
    int width() const override { return seen.turn == 90 ? kHeight : kWidth; }
    int height() const override { return seen.turn == 90 ? kWidth : kHeight; }
    int turn() const override { return seen.turn; }
    bool show() override { return !seen.fails && ++seen.shown; }
    bool show_again() override { return true; }
    uint32_t look_back() override { return seen.looks++, seen.last; }
    void announce(const HdrDisplay&, float brightest, float) override { seen.announced = brightest; }
    float headroom() override { return seen.headroom; }
    const std::string& reason() const override { return why; }
    std::string description() const override { return "a test"; }

    Seen& seen;
    std::string why = "it is a test";
};

// That of a phone has 10 bits for each colour.
struct PhoneState {
    HdrDisplay display;
    TriedWay::Seen seen;
};
struct Phone : PhoneState, Rig {
    uint32_t framebuffer = 0;
    static constexpr uint32_t kTenBits = 0x8059, kFourTogether = 0x8368;  // GL_RGB10_A2, GL_UNSIGNED_INT_2_10_10_10_REV

    explicit Phone(int turn) : Rig("0") {
        if (!ready) return;
        display.on = true;
        display.headroom = 1;
        seen.turn = turn;
        gl.GenTextures(1, &seen.texture);
        gl.BindTexture(gl::kTexture2D, seen.texture);
        const int width = turn == 90 ? kHeight : kWidth, height = turn == 90 ? kWidth : kHeight;
        gl.TexImage2D(gl::kTexture2D, 0, static_cast<int>(kTenBits), width, height, 0, gl::kRgba, kFourTogether, nullptr);
        gl.TexParameteri(gl::kTexture2D, gl::kMinFilter, gl::kNearest);
        gl.GenFramebuffers(1, &framebuffer);
        screen.take_way(std::make_unique<TriedWay>(seen), [this] { return display; });
        window.hdr.wanted = true;
    }
    ~Phone() {
        if (!ready) return;
        gl.DeleteFramebuffers(1, &framebuffer);
        gl.DeleteTextures(1, &seen.texture);
    }
    // Pictures until something is so, three seconds at most.
    template <class Ready>
    void wait_for(const Ready& is_so, const std::string& what) {
        for (int i = 0; i < 300 && !is_so(); i++) {
            SDL_Delay(10);
            screen.begin();
            draw();
            screen.show();
        }
        check(is_so(), what + ", with " + std::to_string(seen.announced) + " times white");
    }
    // What the display got last, its upper row first. Three numbers up to 1023 for each pixel
    std::vector<int> read() {
        std::vector<uint32_t> pixels(static_cast<size_t>(kWidth * kHeight));
        gl.BindFramebuffer(gl::kFramebuffer, framebuffer);
        gl.FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, seen.texture, 0);
        gl.ReadPixels(0, 0, seen.turn == 90 ? kHeight : kWidth, seen.turn == 90 ? kWidth : kHeight, gl::kRgba, kFourTogether, pixels.data());
        gl.BindFramebuffer(gl::kFramebuffer, 0);
        std::vector<int> numbers;
        for (const uint32_t pixel : pixels) {
            for (const int from : {0, 10, 20}) numbers.push_back(static_cast<int>(pixel >> from & 1023));
        }
        return numbers;
    }
};

// How bright an ordinary picture shows a number from 0 to 1, and the other way round, by the curve of sRGB.
double light_of(double number) { return number <= 0.04045 ? number / 12.92 : std::pow((number + 0.055) / 1.055, 2.4); }
double number_of(double light) { return light <= 0.0031308 ? light * 12.92 : 1.055 * std::pow(light, 1 / 2.4) - 0.055; }

// What a phone gets of a picture. Its numbers are parts of the brightest that the display shows at this moment.
void check_phone(float headroom) {
    const std::string name = "a phone with " + std::to_string(headroom) + " times white: ";
    Phone phone(0);
    if (!phone.ready) return;
    const float most = std::min(headroom, 1000.0f / 203);
    phone.seen.headroom = headroom;
    phone.wait_for([&] { return phone.seen.announced == most; }, name + "all the light that there is");
    phone.screen.begin();
    phone.gl.Enable(gl::kScissorTest);
    const auto fill = [&](int x, int y, int width, int height, float red, float green, float blue) {
        phone.gl.Scissor(x, kHeight - y - height, width, height);
        phone.gl.ClearColor(red, green, blue, 1);
        phone.gl.Clear(gl::kColourBuffer);
    };
    constexpr int kGreys = 256;
    for (int i = 0; i < kGreys; i++) {
        const float grey = static_cast<float>(i) / 255;
        fill(i, 0, 1, 10, grey, grey, grey);
    }
    constexpr float kShining = 1.6f, kGlaring = 4, kRed = 0.6f;
    fill(0, 10, 10, 10, kShining, kShining, kShining);
    fill(10, 10, 10, 10, kGlaring, kGlaring, kGlaring);
    fill(20, 10, 10, 10, kRed, 0, 0);
    phone.screen.show();
    const std::vector<int> numbers = phone.read();
    const auto times_white = [&](int x, int y, int colour) {
        return light_of(numbers[static_cast<size_t>(3 * (y * kWidth + x) + colour)] / 1023.0) * static_cast<double>(most);
    };
    // Paper, words and skin are those of every other app. Only of the darkest colours some become their neighbours, where 10 bits have hardly one number
    // for each.
    constexpr int kDark = 32;
    int changed = 0;
    for (int i = 0; i < kGreys; i++) {
        const int off = static_cast<int>(std::lround(number_of(times_white(i, 5, 0)) * 255)) - i;
        check(std::abs(off) <= (i < kDark ? 1 : 0), name + "a grey of " + std::to_string(i) + " is wrong by " + std::to_string(off));
        changed += off != 0;
    }
    check(changed <= (headroom > 4 ? 16 : 3), name + "greys that are another one: " + std::to_string(changed));
    const auto near = [&](double is, double wanted, const std::string& what) {
        check(std::fabs(is - wanted) < 0.01 * wanted + 0.002, name + what + ": " + std::to_string(is) + " times white instead of " + std::to_string(wanted));
    };
    const double top = static_cast<double>(most), shining = std::pow(kShining, 2.2), bent = std::max(1.0, 0.7 * top), left = std::max(top - bent, 0.001);
    for (int colour = 0; colour < 3; colour++) {
        near(times_white(5, 15, colour), shining <= bent ? shining : bent + left * (1 - std::exp((bent - shining) / left)), "what shines");
        near(times_white(15, 15, colour), top, "what glares, no more than the display has");
        constexpr double kParts[] = {0.8225, 0.0332, 0.0171};  // of an ordinary red the lights of Display P3
        near(times_white(25, 15, colour), light_of(static_cast<double>(kRed)) * kParts[colour], "a red");
    }
}

// What Windows gets of a picture: the light itself, 1 for 80 candelas. Up to white it is the same that every other program has there.
void check_windows(float brightest) {
    const std::string name = "Windows with " + std::to_string(brightest) + " candelas: ";
    HdrDisplay display;
    display.on = display.takes_light = true;
    display.white = 240;
    display.brightest = brightest;
    TriedWay::Seen seen;
    Rig rig("0");
    if (!rig.ready) return;
    rig.gl.GenTextures(1, &seen.texture);
    rig.gl.BindTexture(gl::kTexture2D, seen.texture);
    rig.gl.TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgbaHalfFloats), kWidth, kHeight, 0, gl::kRgba, gl::kHalfFloat, nullptr);
    rig.gl.TexParameteri(gl::kTexture2D, gl::kMinFilter, gl::kNearest);
    rig.screen.take_way(std::make_unique<TriedWay>(seen), [&] { return display; });
    HdrChoice& choice = rig.window.hdr;
    choice.wanted = true;
    rig.screen.begin();
    check(rig.screen.is_bright(), name + "the game draws light brighter than white");
    rig.gl.Enable(gl::kScissorTest);
    const auto fill = [&](int x, int y, int width, int height, float red, float green, float blue) {
        rig.gl.Scissor(x, kHeight - y - height, width, height);
        rig.gl.ClearColor(red, green, blue, 1);
        rig.gl.Clear(gl::kColourBuffer);
    };
    constexpr int kGreys = 256;
    for (int i = 0; i < kGreys; i++) {
        const float grey = static_cast<float>(i) / 255;
        fill(i, 0, 1, 10, grey, grey, grey);
    }
    constexpr float kShining = 1.6f, kGlaring = 4, kRed = 0.6f;
    fill(0, 10, 10, 10, kShining, kShining, kShining);
    fill(10, 10, 10, 10, kGlaring, kGlaring, kGlaring);
    fill(20, 10, 10, 10, kRed, 0, 0);
    fill(30, 10, 10, 10, NAN, -0.5f, NAN);
    rig.screen.show();
    check_same(static_cast<int>(choice.state), static_cast<int>(HdrChoice::kShown), name + "what the window says");
    check_same(seen.shown, 1, name + "pictures on that way");
    std::vector<float> numbers(static_cast<size_t>(4 * kWidth * kHeight));
    uint32_t framebuffer = 0;
    rig.gl.GenFramebuffers(1, &framebuffer);
    rig.gl.BindFramebuffer(gl::kFramebuffer, framebuffer);
    rig.gl.FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, seen.texture, 0);
    rig.gl.ReadPixels(0, 0, kWidth, kHeight, gl::kRgba, gl::kFloat, numbers.data());  // the upper row first
    rig.gl.BindFramebuffer(gl::kFramebuffer, 0);
    const auto near = [&](int x, int y, int colour, double wanted, const std::string& what) {
        const double is = static_cast<double>(numbers[static_cast<size_t>(4 * (y * kWidth + x) + colour)]) * 80;
        // An ordinary window has a third as many steps there at the least.
        check(std::fabs(is - wanted) <= 0.004 * wanted + 0.001, name + what + ": " + std::to_string(is) + " candelas instead of " + std::to_string(wanted));
    };
    for (int i = 0; i < kGreys; i++) near(i, 5, i % 3, 240 * light_of(i / 255.0), "a grey of " + std::to_string(i));
    // One that cannot even do its own white gets a little more than that.
    const double most = std::max(std::min(static_cast<double>(brightest), 240 * 1000.0 / 203), 240 * 1.02), shining = 240 * std::pow(kShining, 2.2);
    const double bent = std::max(240.0, 0.7 * most), left = std::max(most - bent, most * 0.001);
    for (int colour = 0; colour < 3; colour++) {
        near(5, 15, colour, shining <= bent ? shining : bent + left * (1 - std::exp((bent - shining) / left)), "what shines");
        near(15, 15, colour, bent + left * (1 - std::exp((bent - 240 * std::pow(kGlaring, 2.2)) / left)), "what glares, no more than the display has");
        near(25, 15, colour, colour == 0 ? 240 * light_of(static_cast<double>(kRed)) : 0, "a red");
        near(35, 15, colour, 0, "what is no colour");
    }
    rig.gl.DeleteFramebuffers(1, &framebuffer);
    rig.gl.DeleteTextures(1, &seen.texture);
}

// On trial there: the program finds by itself whether its pictures get to the display.
void check_arriving() {
    Rig rig("0");
    if (!rig.ready) return;
    HdrDisplay display;
    display.on = display.takes_light = true;
    TriedWay::Seen seen;
    rig.gl.GenTextures(1, &seen.texture);
    rig.gl.BindTexture(gl::kTexture2D, seen.texture);
    rig.gl.TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgbaHalfFloats), kWidth, kHeight, 0, gl::kRgba, gl::kHalfFloat, nullptr);
    rig.screen.take_way(std::make_unique<TriedWay>(seen), [&] { return display; });
    HdrChoice& choice = rig.window.hdr;
    choice.wanted = true;
    const auto show = [&](uint32_t picture) {
        seen.last = picture;
        for (int i = 0; i < 100; i++) rig.screen.begin(), rig.screen.show();
    };
    show(7);
    show(8);
    check(seen.shown == 200 && seen.looks == 0 && !choice.arrives, "on trial: nobody looks back at a chip that is known");
    choice.looks = true;
    show(0);
    check(seen.looks == 3 && !choice.arrives, "on trial: a black picture is no sign");
    show(7);
    check(!choice.arrives, "on trial: one that stands still is none either");
    show(8);
    check(choice.arrives && !choice.stays, "on trial: light that moves has got there, and nobody has said that they see it");
    rig.gl.DeleteTextures(1, &seen.texture);
}

// What happens there while one plays.
void check_moving() {
    HdrDisplay display;
    display.on = display.takes_light = true;
    TriedWay::Seen seen;
    Rig rig("0");
    if (!rig.ready) return;
    rig.gl.GenTextures(1, &seen.texture);
    rig.gl.BindTexture(gl::kTexture2D, seen.texture);
    rig.gl.TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgbaHalfFloats), kWidth, kHeight, 0, gl::kRgba, gl::kHalfFloat, nullptr);
    rig.gl.TexParameteri(gl::kTexture2D, gl::kMinFilter, gl::kNearest);
    rig.screen.take_way(std::make_unique<TriedWay>(seen), [&] { return display; });
    HdrChoice& choice = rig.window.hdr;
    choice.wanted = true;
    // The window comes to a display without HDR and back again.
    const auto show = [&](int count) {
        for (int i = 0; i < count; i++) {
            rig.screen.begin();
            rig.draw();
            rig.screen.show();
        }
    };
    const auto wait_until_open = [&](const std::string& what) {
        for (int i = 0; i < 400 && !seen.is_open; i++) SDL_Delay(10), show(1);
        check(seen.is_open, what);
    };
    show(1);
    check(seen.is_open, "Windows shows HDR");
    seen.is_outdated = true;
    display.on = false;
    show(3);
    check(!seen.is_open && rig.screen.is_bright(), "for a moment nobody knows what the other display can do");
    SDL_Delay(600);
    show(1);
    check(!rig.screen.is_bright() && choice.state == HdrChoice::kNowhere, "it has no HDR");
    display.on = true;
    wait_until_open("back on the first one it goes on");

    // A chip that begins anew is waited for. Where it never worked nobody tries again.
    seen.fails = true;
    show(1);
    seen.fails = false;
    check(choice.state == HdrChoice::kPossible, "a way that has worked may come back");
    show(3);
    check(!seen.is_open, "until then the window has the picture");
    wait_until_open("it is there again");
    // The game's OpenGL context is about to go, and with it all that belongs to it.
    rig.screen.rest();
    check(seen.let_go == 1 && !seen.is_open, "nothing of it stays behind");
    wait_until_open("in the next one it comes back");
    rig.gl.DeleteTextures(1, &seen.texture);
}

void check_missing() {
    HdrDisplay display;
    display.on = display.takes_light = true;
    TriedWay::Seen seen;
    seen.is_missing = true;
    Rig rig("0");
    if (!rig.ready) return;
    rig.screen.take_way(std::make_unique<TriedWay>(seen), [&] { return display; });
    rig.window.hdr.wanted = true;
    for (int i = 0; i < 3; i++) {
        rig.screen.begin();
        rig.draw();
        check(!rig.screen.is_bright() && rig.window.hdr.state == HdrChoice::kNowhere, "a driver that cannot do it: the game goes on without");
        rig.screen.show();
    }
    rig.find_mark("without a way to the display");
    check_same(seen.opened, 1, "nobody tries that again");
}

// Less light counts at once, more comes softly.
void check_headroom() {
    Headroom headroom;
    const auto expect = [&](float given, double now, float wanted, const std::string& what) {
        const float is = headroom.follow(given, now);
        check(std::fabs(is - wanted) < 0.001f && headroom.now() == is, what + ": " + std::to_string(is) + " instead of " + std::to_string(wanted));
    };
    expect(4, 100, 1.3195f, "the first picture, a tenth of a second at most");
    expect(4, 100.05, 1.5157f, "the next one");
    expect(4, 100.10, 1.7411f, "and the next");
    for (int i = 0; i < 10; i++) headroom.follow(4, 100.2 + i * 0.05);
    expect(4, 100.7, 4, "all of it after half a second");
    expect(1.5f, 100.71, 1.5f, "less counts at once");
    expect(0.5f, 100.72, 1, "white is always there");
    expect(NAN, 100.73, 1, "and also when nobody knows");
    expect(8, 90, 1, "a clock that goes back changes nothing");
}

// What happens to it while one plays.
void check_way() {
    Phone phone(90);
    if (!phone.ready) return;
    TriedWay::Seen& seen = phone.seen;
    HdrChoice& choice = phone.window.hdr;
    // Whether the next picture goes that way. For a moment without it the game goes on drawing as if it did.
    constexpr bool kForNow = true;
    const auto expect = [&](bool there, HdrChoice::State state, const std::string& what, bool for_now = false) {
        const int before = seen.shown;
        phone.spoil_window();
        phone.screen.begin();
        check_same(phone.screen.is_bright(), there || for_now, what + ", light brighter than white");
        phone.draw();
        phone.screen.show();
        check_same<int>(choice.state, state, what + ", what the window says");
        check_same(seen.shown - before, there && !seen.fails ? 1 : 0, what + ", pictures on that way");
        if (!there || seen.fails) phone.find_mark(what + ", in the window");
    };
    expect(true, HdrChoice::kShownOnPhone, "a phone");
    check(seen.opened == 1 && seen.announced < 1.4f, "it begins near white: " + std::to_string(seen.announced));
    // The mark is where it belongs on a display that is built upright.
    // Turned clockwise its left side is above, and its lower one on the left.
    const std::vector<int> numbers = phone.read();
    int inside = 0, all = 0;
    for (int y = 0; y < kWidth; y++) {
        for (int x = 0; x < kHeight; x++) {
            const bool is_mark = numbers[static_cast<size_t>(3 * (y * kHeight + x) + 1)] > 800;
            all += is_mark;
            inside += is_mark && y >= kLeft && y < kLeft + kSide && x >= kHeight - kTop - kSide && x < kHeight - kTop;
        }
    }
    check(inside == kSide * kSide && all == inside, "pixels of the mark, turned by 90 degrees: " + std::to_string(inside) + " of " + std::to_string(all));
    phone.wait_for([&] { return seen.announced == 4; }, "after a while it has all the light of the display");
    seen.headroom = 1.5f;
    expect(true, HdrChoice::kShownOnPhone, "a phone in the sun");
    check(seen.announced == 1.5f, "less light counts at once");
    seen.headroom = 9;
    phone.wait_for([&] { return seen.announced > 4; }, "more light comes");
    check(std::fabs(seen.announced - 1000.0f / 203) < 0.01f || seen.announced < 1000.0f / 203, "but no more than the game needs");

    // The window changes. Its pictures go there until that way is closed, or an old one would be seen for a moment.
    seen.is_outdated = true;
    for (int i = 0; i < 3; i++) {
        check_same(seen.closed, 0, "it is still open");
        expect(false, HdrChoice::kShownOnPhone, "a phone that is turned", kForNow);
    }
    check_same(seen.closed, 1, "then it is closed");
    phone.wait_for([&] { return seen.is_open; }, "and it comes again");
    expect(true, HdrChoice::kShownOnPhone, "a phone that was turned");
    check_same(seen.opened, 2, "opened once more");

    // Another app comes, and this one goes on later.
    phone.screen.rest();
    check(!seen.is_open && seen.closed == 2, "closed before the window goes");
    expect(true, HdrChoice::kShownOnPhone, "back again");
    check(seen.opened == 3 && seen.announced < 1.4f, "with little light at first: " + std::to_string(seen.announced));

    choice.wanted = false;
    for (int i = 0; i < 3; i++) expect(false, HdrChoice::kPossible, "the player wants no HDR");
    check_same(seen.closed, 3, "nobody needs it any more");
    choice.wanted = true;
    choice.may_come = false;
    expect(false, HdrChoice::kPossible, "what is drawn does not expect it");
    check(std::exchange(choice.needs_context, false) && !seen.is_open, "so everything has to be made again");
    choice.may_come = true;
    choice.wanted = false;
    expect(false, HdrChoice::kPossible, "the player wants no HDR again");
    choice.wanted = true;
    expect(true, HdrChoice::kShownOnPhone, "the player wants it");
    check(!choice.needs_context, "and whoever switches it on once more needs no other context");

    // A phone can be busy, so it is tried three times.
    for (int i = 0; i < 3; i++) {
        seen.fails = true;
        expect(true, i < 2 ? HdrChoice::kPossible : HdrChoice::kNowhere, "a way that fails");
        seen.fails = false;
        for (int j = 0; j < 3; j++) expect(false, i < 2 ? HdrChoice::kPossible : HdrChoice::kNowhere, "for now nobody tries again", i < 2);
        check(!seen.is_open, "and it is closed");
        if (i < 2) phone.wait_for([&] { return seen.is_open; }, "a few seconds later it is there again");
    }
    phone.screen.rest();
    expect(true, HdrChoice::kShownOnPhone, "when the player is back it works again");
    phone.display.on = false;
    choice.white = 100;  // so that it looks at once
    for (int i = 0; i < 3; i++) expect(false, HdrChoice::kNowhere, "another display without HDR");
    check(!seen.is_open, "nothing is left of it");
}

#if !defined(_WIN32) && !defined(__APPLE__)  // many computers have only one kind of OpenGL there
// As on Windows: HDR needs an ordinary OpenGL, and the game only takes one when the player wants it.
void check_change() {
    SDL_setenv("BEYOND_OPENGL", "hdr", 1);
    HdrChoice before;
    before.wanted = false;
    Rig rig("0", kWidth, kHeight, before);
    if (!rig.ready) return;
    HdrChoice& choice = rig.window.hdr;
    HdrDisplay display;
    display.on = display.measured = true;
    display.white = 230;
    rig.screen.pretend(display);
    const auto expect = [&](bool bright, bool needs, HdrChoice::State state, const std::string& what) {
        rig.screen.begin();
        rig.draw();
        check_same(rig.screen.is_bright(), bright, what);
        check_same(choice.needs_context, needs, what + ", whether it takes another OpenGL");
        check_same<int>(choice.state, state, what + ", what the window says");
        const bool is_embedded = rig.screen.driver().rfind("OpenGL ES", 0) == 0;
        check_same(is_embedded, !choice.may_come, what + ", which one it is: " + rig.screen.driver());
        rig.screen.show();
    };
    check(rig.window.can_lose_context(), "copies are kept for it");
    expect(false, false, HdrChoice::kPossible, "the player does not want it");
    choice.wanted = true;
    expect(false, true, HdrChoice::kPossible, "the player wants it");
    std::string error;
    rig.window.lose_context();
    check(rig.screen.renew(error) && !rig.gl.load(Window::find_function), "the other OpenGL: " + error);
    expect(true, false, HdrChoice::kShown, "in the other OpenGL");
    choice.wanted = false;
    expect(false, false, HdrChoice::kPossible, "the player does not want it any more");
    choice.wanted = true;
    expect(true, false, HdrChoice::kShown, "and now again");
}
#endif

}  // namespace

int main() {
    show_nothing();
    check_hdr();
    check_choice();
    for (const float headroom : {1.0f, 1.3f, 2.0f, 4.0f, 8.0f}) check_phone(headroom);
    check_headroom();
    check_way();
#if !defined(_WIN32) && !defined(__APPLE__)
    check_change();
    SDL_setenv("BEYOND_OPENGL", "", 1);
#endif
    for (const float brightest : {5000.0f, 1000.0f, 500.0f, 200.0f}) check_windows(brightest);
    check_arriving();
    check_moving();
    check_missing();
    SDL_Quit();
    return result();
}
