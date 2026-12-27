// Tries how the buttons on the touch screen are drawn, without showing a window: with a picture in which every place has a colour
// of its own, so that each pixel says where it came from.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <cmath>
#include <string>

#include "app/screen.h"
#include "app/touch_picture.h"
#include "tests/no_window.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Controls = TouchControls;
struct Colour {
    int red, green, blue;
};
constexpr Colour kGame = {200, 100, 40};  // of the game's picture

// Red says which place it is, green and blue say where in it.
Colour colour_of(int place) { return {8 * place + 4, 128, 128}; }

// The controls are rectangles, as large as in the real picture, which is four times as large. Around them it has a colour that
// nobody must see.
std::vector<uint8_t> make_picture() {
    constexpr int kSide = 64;
    constexpr float kWide[] = {72, 72, 72, 72, 104.4f, 104.4f, 105.39f, 88.75f, 112.27f, 52};
    Pixels picture;
    picture.width = 8 * kSide;
    picture.height = 4 * kSide;
    for (int y = 0; y < picture.height; y++) {
        for (int x = 0; x < picture.width; x++) {
            const int place = y / kSide * 8 + x / kSide, right = x % kSide, down = y % kSide;
            const float unit = place < 20 ? kSide / 155.15f : kSide / 256.0f, wide = place < 20 ? kWide[place % 10] : 197.84f;
            const float high = place < 20 ? place % 10 < 4 ? 72 : 52 : 197.84f, middle = kSide / 2 - 0.5f;
            const bool inside = std::fabs(static_cast<float>(right) - middle) < unit * wide / 2 &&
                                std::fabs(static_cast<float>(down) - middle) < unit * high / 2;
            const int values[] = {8 * place + 4, right * 4 + 2, down * 4 + 2, 255}, others[] = {255, 255, 0, 0};
            for (const int value : inside ? values : others) picture.rgba.push_back(static_cast<uint8_t>(value));
        }
    }
    return write_png(picture);
}

struct Rig {
    Window window;
    Screen screen;
    OpenGL gl;
    Controls touch;
    TouchPicture picture;
    bool ready = false;

    Rig(const TouchScreen& size, const char* turn) {
        SDL_setenv("BEYOND_TURN", turn, 1);
        WindowSettings settings;
        settings.title = "test";
        settings.width = size.width;
        settings.height = size.height;
        settings.full_screen = false;
        settings.hidden = settings.pretends = true;
        settings.touch = size;
        std::string error;
        ready = window.open(settings, error) && screen.start(window, error) && gl.load(Window::find_function) == nullptr;
        check(ready, "a window: " + error);
        touch.show();
        touch.set_use(Controls::kPage);
        touch.set_screen(window.touch_screen());
        window.show_game_in(touch.game());
    }
    ~Rig() {
        picture.stop();
        screen.stop();
        window.close();
        SDL_setenv("BEYOND_TURN", "", 1);
    }

    // The game's picture with the buttons on top.
    Pixels draw(double time, bool is_full = false) {
        screen.begin();
        gl.Disable(gl::kScissorTest);
        gl.ClearColor(1, 0, 1, 1);  // what nobody draws over
        gl.Clear(gl::kColourBuffer);
        const Controls::Part& part = window.game();
        gl.Enable(gl::kScissorTest);
        gl.Scissor(part.x, window.whole_height() - part.y - part.height, part.width, part.height);
        gl.ClearColor(kGame.red / 255.0f, kGame.green / 255.0f, kGame.blue / 255.0f, 1);
        gl.Clear(gl::kColourBuffer);
        picture.draw(touch, window, time, is_full, true);
        return screen.read();
    }
};

Colour at(const Pixels& pixels, float x, float y) {
    const uint8_t* pixel = &pixels.rgba[4 * (static_cast<size_t>(y) * static_cast<size_t>(pixels.width) + static_cast<size_t>(x))];
    return {pixel[0], pixel[1], pixel[2]};
}
bool same(Colour a, Colour b, int most) {
    return std::abs(a.red - b.red) <= most && std::abs(a.green - b.green) <= most && std::abs(a.blue - b.blue) <= most;
}
std::string text(Colour one) {
    return std::to_string(one.red) + " " + std::to_string(one.green) + " " + std::to_string(one.blue);
}
Colour mix(Colour below, Colour above, float opacity) {
    const auto part = [&](int a, int b) {
        return static_cast<int>(std::lround(static_cast<float>(a) * (1 - opacity) + static_cast<float>(b) * opacity));
    };
    return {part(below.red, above.red), part(below.green, above.green), part(below.blue, above.blue)};
}

void check_picture(const TouchScreen& size, const char* turn) {
    const std::string name = std::to_string(size.width) + " x " + std::to_string(size.height) + " turned by " + turn;
    Rig rig(size, turn);
    if (!rig.ready) return;
    std::string error;
    const std::vector<uint8_t> file = make_picture();
    check(rig.picture.start({file.data(), file.size()}, error) && rig.picture.started(), name + ": " + error);
    const Pixels nothing_held = rig.draw(0);
    check(nothing_held.width == size.width && nothing_held.height == size.height, name + ", size");

    // Around the game's picture nothing is left as it was, and in the game's picture nothing changes but where the buttons are.
    const Controls::Part game = rig.window.game();
    int untouched = 0, changed = 0;
    for (int y = 0; y < size.height; y++) {
        for (int x = 0; x < size.width; x++) {
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            const Colour is = at(nothing_held, px, py);
            untouched += same(is, {255, 0, 255}, 0);
            bool near = false;
            for (int i = 0; i < Controls::kControls; i++) {
                const Controls::Shape& shape = rig.touch.shape(static_cast<Controls::Control>(i));
                near |= std::fabs(px - shape.x - shape.width / 2) < shape.width / 2 + 40 &&
                        std::fabs(py - shape.y - shape.height / 2) < shape.height / 2 + 40;
            }
            if (near) continue;
            if (x >= game.x && x < game.x + game.width && y >= game.y && y < game.y + game.height) changed += !same(is, kGame, 1);
            else if (!rig.touch.upright()) changed += !same(is, {0, 0, 0}, 1);
            else changed += is.blue < is.red && !(is.red > 150 && y == game.y + game.height);
        }
    }
    check_same(untouched, 0, name + ", pixels that nobody drew");
    check_same(changed, 0, name + ", pixels of another colour far from the buttons");

    for (int i = 0; i < Controls::kControls; i++) {
        const Controls::Control control = static_cast<Controls::Control>(i);
        const Controls::Shape& shape = rig.touch.shape(control);
        const float x = shape.x + shape.width / 2, y = shape.y + shape.height / 2;
        if (control >= Controls::kSelect && control <= Controls::kStatus) continue;  // the middle of their picture is elsewhere
        const bool on_game = x > static_cast<float>(game.x) && x < static_cast<float>(game.x + game.width) &&
                             y > static_cast<float>(game.y) && y < static_cast<float>(game.y + game.height);
        const Colour below = rig.touch.upright() ? Colour{17, 41, 53} : on_game ? kGame : Colour{0, 0, 0};
        const Colour is = at(nothing_held, x, y);
        const Colour rest = mix(below, colour_of(control == Controls::kPad ? 24 : i), rig.touch.upright() ? 0.78f : 0.48f);
        const std::string what = name + ", control " + std::to_string(i);
        check(same(is, rest, rig.touch.upright() ? 12 : 6), what + ": " + text(is) + " instead of " + text(rest));
        rig.touch.down(1, x, y - (control == Controls::kPad ? 0.3f * shape.height : 0));
        rig.draw(10 * i + 1);
        const Colour held = at(rig.draw(10 * i + 2), x, y), pressed = colour_of(control == Controls::kPad ? 21 : i + 10);
        check(same(held, pressed, 6), what + " held: " + text(held) + " instead of " + text(pressed));
        rig.touch.up(1);
        rig.draw(10 * i + 3);
    }
    const Pixels later = rig.draw(1000);
    check(later.rgba == nothing_held.rgba, name + ", in the end all is as it was");
}

// The place of the title goes on behind the buttons. After that the game has its own part again, and what is around it comes out of the dark.
void check_filled() {
    Rig rig({360, 640, 1, 0, 0, 0, 0}, "0");
    if (!rig.ready) return;
    std::string error;
    const std::vector<uint8_t> file = make_picture();
    check(rig.picture.start({file.data(), file.size()}, error), error);
    const auto corner = [&](double time) { return at(rig.draw(time), 2, 636); };  // of the window, where no button is
    const auto fill = [&](bool on) {
        rig.touch.fill(on);
        rig.window.show_game_in(rig.touch.game());
    };
    const Colour around = corner(0);
    check(around.blue > 20 && !same(around, kGame, 40), "below the game is something of its own: " + text(around));
    fill(true);
    check(same(corner(10), kGame, 1), "but not while the picture goes on there");
    fill(false);
    check(same(corner(10), {0, 0, 0}, 1), "then it is dark");
    const Colour half = corner(10.3);
    check(half.blue > 5 && half.blue < around.blue - 5, "and gets lighter: " + text(half));
    check(same(corner(11), around, 0), "until it is as before");
    // The view shows rooms in the whole window, and scripts keep their part.
    const Pixels full = rig.draw(12, true);
    const Controls::Shape& a = rig.touch.shape(Controls::kA);
    check(same(at(full, 2, 636), {255, 0, 255}, 0), "what the view has drawn there stays");
    check(!same(at(full, a.x + a.width / 2, a.y + a.height / 2), {255, 0, 255}, 40), "with the buttons over it");
    check(same(corner(12), {0, 0, 0}, 1), "after that it is dark again");
}

void check_broken() {
    Rig rig({640, 480, 1, 0, 0, 0, 0}, "0");
    if (!rig.ready) return;
    std::string error;
    const uint8_t nonsense[] = {1, 2, 3};
    check(!rig.picture.start({nonsense, sizeof nonsense}, error) && !error.empty(), "a picture that is none: " + error);
    check(rig.picture.started(), "it is not tried again in every step");
    const Pixels pixels = rig.draw(0);
    const Controls::Shape& a = rig.touch.shape(Controls::kA);
    check(same(at(pixels, a.x + a.width / 2, a.y + a.height / 2), kGame, 1), "then the buttons are missing");
    check(same(at(pixels, 1, 1), {0, 0, 0}, 0), "but nothing else");
    rig.picture.stop();
    check(!rig.picture.started(), "stopped");
    const std::vector<uint8_t> file = make_picture();
    check(rig.picture.start({file.data(), file.size()}, error), "it works again afterwards");
    rig.picture.stop();
    rig.picture.stop();
}

}  // namespace

int main(int, char**) {
    show_nothing();
    for (const char* turn : {"0", "90", "180", "270"}) check_picture({640, 480, 1, 0, 0, 0, 0}, turn);
    check_picture({900, 400, 1.5f, 40, 0, 30, 20}, "0");
    check_picture({360, 640, 1, 0, 20, 0, 20}, "0");
    check_picture({540, 960, 1.5f, 0, 0, 0, 0}, "0");
    check_filled();
    check_broken();
    SDL_Quit();
    return result();
}
