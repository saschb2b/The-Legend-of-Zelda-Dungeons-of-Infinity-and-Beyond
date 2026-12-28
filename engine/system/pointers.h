// The mouse and the fingers on a touch screen, as GameMaker's mouse_* and device_mouse_* functions see them.
//
// Pointer 0 is the mouse and also the first finger, the others are further fingers. Places are pixels of the picture.
#pragma once

#include <cstdint>

#include "system/press.h"

union SDL_Event;

namespace beyond {

class Window;

class Pointers {
public:
    static constexpr int kPointers = 11;
    // The buttons by GameMaker's numbers. The first two may be asked for like the others.
    enum Button { kAny = -1, kNone = 0, kLeft = 1, kRight = 2, kMiddle = 3, kSide1 = 4, kSide2 = 5 };

    // In the present step. A finger is the left button. A pointer that does not exist stands at 0, 0 and has no buttons.
    float x(int pointer) const { return known(pointer) ? pointers_[pointer].x : 0; }
    float y(int pointer) const { return known(pointer) ? pointers_[pointer].y : 0; }
    bool down(int pointer, int button) const;
    bool pressed(int pointer, int button) const;
    bool released(int pointer, int button) const;
    // The number of a button of pointer 0 that is down, 0 if none is.
    int button() const;
    // Whether the wheel was turned away from the player, or towards him.
    bool wheel_up() const { return wheel_ > 0; }
    bool wheel_down() const { return wheel_ < 0; }

    // Whether a finger or a click has come to this part of the picture: how far from its left edge, 0 to 1, or less than 0 if not. The last one
    // waits until somebody has taken it, or until the next picture is drawn.
    double take_tap(double x, double y, double width, double height);
    void forget_tap() { tap_waits_ = false; }
    // How many pictures there have been. The game tells the end of each one.
    int64_t picture() const { return picture_; }
    void end_picture() { forget_tap(), picture_++; }
    // The same for a list that can be pulled: the pointer it came from, or -1, so that one can see where that goes. If it stays a tap after all,
    // give_tap() lets it wait once more.
    int catch_tap(double x, double y, double width, double height);
    void give_tap(double x, double y);

    // For Input.
    void handle(const SDL_Event& event, const Window& window);
    void press(int button, bool down) { pointers_[0].buttons[button].set(down); }  // wherever the mouse is
    void begin_step();
    // A finger comes to this place of the picture, moves or leaves, by any number that no other one has at the time.
    void follow_finger(int64_t finger, float x, float y, bool comes, bool leaves);
    bool take_press();  // that the game has not seen yet (Press::take_away)
    void release_all();
    void clear();

private:
    static constexpr int kButtons = 6;

    struct Pointer {
        float x = 0, y = 0;
        float next_x = 0, next_y = 0;
        Press buttons[kButtons];
        bool touched = false;
        int64_t finger = 0;
    };

    static bool known(int pointer) { return pointer >= 0 && pointer < kPointers; }
    Pointer* find(int64_t finger, bool fresh);
    template <typename Asks>
    bool ask(int pointer, int button, Asks asks) const;

    Pointer pointers_[kPointers];
    int wheel_ = 0, next_wheel_ = 0;
    double tap_x_ = 0, tap_y_ = 0;
    int tap_pointer_ = 0;
    bool tap_waits_ = false;
    int64_t picture_ = 0;
};

}  // namespace beyond
