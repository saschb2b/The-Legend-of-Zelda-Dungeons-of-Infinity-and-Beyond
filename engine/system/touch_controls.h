// The buttons that lie on a touch screen, for phones, tablets and the browser: where they are, what the fingers hold on them and how
// they look. Also where the game's picture goes, so that both have room.
//
// Plain data goes in and comes out, without SDL and OpenGL. Places are pixels of the window as the player sees it, y grows
// downwards. The sizes in the .cpp are units like those of a web page, because the buttons were made for one. A phone has
// TouchScreen::density pixels for each.
//
//     touch.set_screen(screen);                   whenever something of it may have changed
//     if (touch.down(finger, x, y)) return;       the finger belongs to the buttons and means nothing else
//     TouchControls::Held now = touch.take();     before each step
//     touch.set_aside(control);                   for each picture in which the game has no use for it
//     touch.set_faint(control);                   for each picture in which it lies over somebody who has to be seen
//     draw(touch.pieces(seconds));                for each picture
#pragma once

#include <cstdint>
#include <vector>

namespace beyond {

// What the system says about the window.
struct TouchScreen {
    int width = 0, height = 0;                     // pixels
    float density = 1;                             // pixels for a unit
    int left = 0, top = 0, right = 0, bottom = 0;  // so much of each edge is lost to a notch or round corners, in pixels
    bool still = false;                            // the player has asked the system for less movement
};

// A finger that a test puts on the screen: it lies there in the steps begin <= step < end, and slides to the second place in that time.
struct ScriptedFinger {
    int64_t begin = 0;
    int x = 0, y = 0;  // pixels
    int64_t end = 0;
    int end_x = x, end_y = y;
};

class TouchControls {
public:
    TouchControls();

    // In the order of their pictures. kSelect says PAUSE and kStart says BAG, for that is what they do.
    enum Control { kA, kB, kX, kY, kL, kR, kSelect, kStart, kStatus, kPad, kControls };

    void set_screen(const TouchScreen& screen);
    // The buttons are there from the first touch on, until the player presses a key or takes the mouse. While there is a
    // controller, they are not.
    bool shown() const { return wanted_ && !controller_ && !never_; }
    void show() { wanted_ = true; }
    // For a device with a touch screen that always has real buttons beside it.
    void show_never() { never_ = true; }
    void hide();
    void set_controller(bool there);
    // The game has no use for this one in the next picture: it fades away, presses nothing and leaves its place to something else.
    // It comes back by itself once a picture is drawn without this having been said again.
    void set_aside(Control control);
    // Somebody who has to be seen is behind this one in the next picture: one sees through it, and it works as always. It ends as the other does.
    void set_faint(Control control);

    // A finger touches the screen, moves or leaves. `finger` is any number that no other finger has at the time. True if it belongs
    // to the buttons. The finger that brings them up does too, but presses nothing.
    bool down(int64_t finger, float x, float y);
    bool move(int64_t finger, float x, float y);
    bool up(int64_t finger);
    // For the moments in which nobody tells how the fingers go on, as when the player looks at another app.
    void release_all();

    // Bits by GameMaker's numbers: bit 0 is gp_face1, bit 1 gp_face2 and so on up to bit 15 for gp_padr.
    struct Held {
        uint32_t now = 0;
        uint32_t begun = 0;   // pressed since the last take(), perhaps not held any more
        bool beside = false;  // since then a finger has come that lies on none of them. It may have brought them up
    };
    static constexpr uint32_t kUp = 1u << 12, kDown = 1u << 13, kLeft = 1u << 14, kRight = 1u << 15;
    static constexpr uint32_t kDirections = kUp | kDown | kLeft | kRight;
    static uint32_t all();  // of them. A controller has more
    Held take();
    // Whether a finger has come since then. It presses nothing as long as it stays.
    bool take_press();

    // The game's part of the window. It is all of it while the buttons are away.
    struct Part {
        int x = 0, y = 0, width = 0, height = 0;
    };
    Part game() const { return is_filled_ ? whole() : part(); }
    // So high something has to be that a finger is to meet, in pixels: 7 mm on a phone.
    float finger() const { return 44 * screen_.density; }
    // Held upright, the game is above, with 4:3, and the buttons are below it. Otherwise it has 16:9, and they lie over it and beside it.
    bool upright() const { return upright_; }
    // It may also have all of the window, for something that goes on behind the buttons. part() is its part without that.
    void fill(bool on) { is_filled_ = on; }
    bool is_filled() const { return is_filled_; }
    Part part() const { return shown() ? game_ : whole(); }

    // What to draw, one after the other: a place of touch/controls.png, or a part of it, and where it goes. That picture has eight
    // places in a row, all of them squares: the controls from kA to kStatus, one that is not used any more, the same ten pressed,
    // then the D-pad for up and left, up, up and right, left, nothing, right, down and left, down, down and right.
    struct Piece {
        int place = 0;
        float x = 0, y = 0, width = 0, height = 0;
        float opacity = 0;                             // 0 to 1
        float left = 0, top = 0, right = 1, bottom = 1;  // the part of the place. Mirrored if left is larger than right
    };
    // `time` is in seconds and must not go back.
    const std::vector<Piece>& pieces(double time);

    // The place of a control, for tests. A round one is a circle.
    struct Shape {
        float x = 0, y = 0, width = 0, height = 0;
        bool round = false;
        bool contains(float at_x, float at_y) const;
        bool touches(const Shape& other) const;
    };
    const Shape& shape(Control control) const { return shapes_[control]; }

private:
    struct Finger {
        int64_t number = 0;
        bool on_pad = false;   // it began there and stays with it, wherever it goes
        uint32_t held = 0;
        bool is_new = true;    // since the last take()
        bool is_idle = false;  // it only looks as if it pressed something
    };
    // A value that moves to another one.
    struct Glide {
        float from = 0, to = 0;
        double begin = 0, seconds = 0;
    };
    struct Look {
        int place = 0, before = 0;           // in the picture. The one goes over into the other
        Glide change, opacity, size;         // 0 to 1: of the change itself, and how much of being pressed there is in the others
        bool aside = false, faint = false;
        Glide away, clear;                   // 0 to 1
    };

    Part whole() const { return {0, 0, screen_.width, screen_.height}; }
    void arrange(float size);
    bool fits() const;
    void point(Finger& finger, float x, float y);
    uint32_t direction(float x, float y) const;
    void update();
    bool is_aside(int control) const { return aside_ >> control & 1; }
    bool is_faint(int control) const { return faint_ >> control & 1; }
    void take_aside();
    int resting_place(Control control) const;
    int present_place(Control control) const;
    void rest();
    void add(Control control, int place, float size, float opacity);

    TouchScreen screen_;
    bool upright_ = false;
    Part game_;
    Shape shapes_[kControls];
    float letters_[3] = {}, after_[3] = {};  // PAUSE, BAG and STATUS: size of the letters, room after the word, in pixels
    bool plain_status_ = false;              // it has only its word then, and no picture before it

    bool wanted_ = false, controller_ = false, never_ = false, is_filled_ = false;
    std::vector<Finger> fingers_;
    uint32_t held_ = 0, begun_ = 0, idle_ = 0;
    bool beside_ = false, came_ = false;
    uint32_t aside_ = 0, next_aside_ = 0;    // bits by Control, for the last picture and the next one
    uint32_t faint_ = 0, next_faint_ = 0;    // the same

    Look looks_[kControls];
    bool drawn_ = false;                     // whether the last picture had them
    std::vector<Piece> pieces_;
};

}  // namespace beyond
