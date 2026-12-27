// Tries signs in the picture that say what a button of the touch screen does, as "Lift A" at a pot: a finger on one is a finger on that button.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system/touch_controls.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Controls = TouchControls;
constexpr uint32_t kA = 1u << 1, kB = 1u << 0;
const TouchScreen kPhone{2400, 1080, 3, 90, 0, 90, 63}, kUpright{1080, 2400, 3, 0, 90, 0, 63}, kTablet{2048, 1536, 2};

struct Rig {
    Controls touch;
    Controls::Shape sign;
    Controls::Control control = Controls::kA;
    Controls::Use use = Controls::kPlay;
    bool has_sign = true;
    double time = 0;

    Rig(const TouchScreen& screen, float size, const Controls::Shape& the_sign) : sign(the_sign) {
        touch.set_screen(screen);
        touch.show();
        touch.choose({false, size, 0.5f});
        draw();
    }
    void draw() {
        time += 1.0 / 60;
        touch.set_use(use);
        if (has_sign) touch.set_sign(control, sign);
        touch.pieces(time);
    }
    uint32_t held() { return touch.take().now; }
    uint32_t tap(float x, float y) {  // what it presses
        touch.down(9, x, y);
        const uint32_t now = held();
        touch.up(9);
        touch.take();
        return now;
    }
};

// Everywhere on three screens: a sign is as large as a finger, whatever comes down right on a button means that, and nothing else changes.
void check_places() {
    for (const TouchScreen& screen : {kPhone, kUpright, kTablet}) {
        for (const float size : {0.8f, 1.0f, 1.5f}) {
            Controls without;
            without.set_screen(screen);
            const Controls::Part game = without.part();
            for (int i = 0; i < 12; i++) {
                const float x = static_cast<float>(game.x) + static_cast<float>(game.width) * (0.08f + 0.07f * static_cast<float>(i));
                const float y = static_cast<float>(game.y) + static_cast<float>(game.height) * (0.15f + 0.05f * static_cast<float>((i * 5) % 15));
                const Controls::Shape sign = {x, y, 50 * screen.density, 18 * screen.density};
                Rig rig(screen, size, sign), plain(screen, size, sign);
                plain.has_sign = false;
                plain.draw();
                const std::string name = std::to_string(screen.width) + " x " + std::to_string(screen.height) + ", sign " + std::to_string(i) + ", size " + std::to_string(size);
                const float finger = rig.touch.finger(), middle_x = x + sign.width / 2, middle_y = y + sign.height / 2;
                for (float at_x = middle_x - 1.2f * finger; at_x < middle_x + 1.2f * finger; at_x += 9) {
                    for (float at_y = middle_y - 0.8f * finger; at_y < middle_y + 0.8f * finger; at_y += 9) {
                        bool right_on = false;
                        float nearest = 1e9f;
                        for (int control = 0; control < Controls::kControls; control++) {
                            const float away = rig.touch.shape(static_cast<Controls::Control>(control)).away(at_x, at_y);
                            right_on |= away <= 0;
                            nearest = std::min(nearest, away);
                        }
                        const uint32_t now = rig.tap(at_x, at_y), usual = plain.tap(at_x, at_y);
                        const bool near = std::fabs(at_x - middle_x) <= 9 * finger / 14 - 1 && std::fabs(at_y - middle_y) <= finger / 2 - 1;
                        const bool beyond = std::fabs(at_x - middle_x) > 9 * finger / 14 + 1 || std::fabs(at_y - middle_y) > finger / 2 + 1;
                        if (right_on || beyond) check_same(now, usual, name + ": a button, or nothing at all, stays what it is");
                        else if (sign.contains(at_x, at_y)) check_same(now, kA, name + ": a finger on the sign");
                        else if (near && sign.away(at_x, at_y) < nearest) check_same(now, kA, name + ": and one a little beside it");
                    }
                }
            }
        }
    }
}

// The finger holds the button for as long as it lies there, wherever it goes and whatever becomes of the sign.
void check_time() {
    const Controls::Shape sign = {1100, 400, 150, 54};
    Rig rig(kPhone, 1, sign);
    check(rig.touch.down(1, 1150, 420), "a finger on a sign belongs to the buttons");
    const Controls::Held first = rig.touch.take();
    check(first.now == kA && first.begun == kA && !first.beside, "it presses A at once, and no page hears it");
    check(rig.touch.is_on_sign(), "it is on a sign");
    rig.has_sign = false;
    rig.draw();
    check_same(rig.held(), kA, "the sign has gone, but not the finger");
    rig.touch.move(1, 1500, 700);
    check_same(rig.held(), kA, "nor does it let go on its way");
    rig.touch.up(1);
    check(rig.held() == 0 && !rig.touch.is_on_sign(), "it leaves");
    check_same(rig.tap(1150, 420), 0u, "and without a sign there is nothing");

    // Not on a page, not during a message, and not for a button that has gone.
    rig.has_sign = true;
    for (const Controls::Use use : {Controls::kPage, Controls::kMessage, Controls::kShow}) {
        rig.use = use;
        rig.draw();
        check_same(rig.tap(1150, 420), 0u, "there is only a sign while the game is played");
    }
    rig.use = Controls::kPlay;
    rig.draw();
    check_same(rig.tap(1150, 420), kA, "there it is again");
    rig.touch.set_aside(Controls::kA);
    rig.draw();
    check_same(rig.tap(1150, 420), 0u, "A is away");
    rig.draw();
    rig.control = Controls::kB;
    rig.draw();
    check_same(rig.tap(1150, 420), kB, "it may mean another button");

    // A thumb steers on, and a second finger on the button itself does no harm.
    const Controls::Shape &pad = rig.touch.shape(Controls::kPad), &b = rig.touch.shape(Controls::kB);
    rig.touch.down(1, pad.x + 0.85f * pad.width, pad.y + pad.height / 2);
    rig.touch.down(2, 1150, 420);
    check_same(rig.held(), kB | Controls::kRight, "he walks to the right and presses B");
    rig.touch.down(3, b.x + b.width / 2, b.y + b.height / 2);
    rig.touch.up(3);
    check_same(rig.held(), kB | Controls::kRight, "the button itself in between");
    rig.touch.release_all();
    check(rig.held() == 0, "nobody is there any more");

    // The first touch only brings the buttons.
    rig.touch.hide();
    rig.touch.down(1, 1150, 420);
    check(rig.held() == 0, "a sign from before the keys were used");
}

}  // namespace

int main() {
    check_places();
    check_time();
    return result();
}
