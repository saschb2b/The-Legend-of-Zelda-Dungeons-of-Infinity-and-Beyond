// The keyboard with GameMaker's key numbers, which are those of Windows: letters and digits have the number of their character,
// for example 65 for A, and 13 is Enter, 27 Escape, 32 the space bar, 37 to 40 the arrows.
//
// A key has a second number for its place, whatever is written there: kPlaces and the number that it has on an American keyboard. W, A, S and D
// are for four fingers that lie beside each other, and on a French keyboard Z, Q, S and D are written there. So the player walks with
// kPlaces + 'W', and the signs of the game show name_at() that place.
#pragma once

#include <string>

#include "system/press.h"

union SDL_Event;

namespace beyond {

// Whether CTRL with a letter does something outside of the game that no program can prevent: in a browser CTRL and W closes the page.
#if defined(__EMSCRIPTEN__)
constexpr bool kControlLeaves = true;
#else
constexpr bool kControlLeaves = false;
#endif

class Keyboard {
public:
    static constexpr int kNoKey = 0, kAnyKey = 1;  // may be asked for like keys
    static constexpr int kPlaces = 256;            // where the numbers of the places begin

    // In the present step. Shift, control and alt have a number for both keys (16 to 18) and one for each side (160 to 165).
    bool down(int key) const;
    bool pressed(int key) const;
    bool released(int key) const;
    // Whether any key was pressed that is meant for the game, whatever it is. The system has some for itself: the one with its logo and all that is
    // pressed together with that, the one for a picture of the screen, and what is pressed together with Alt. So Alt only counts when it was alone,
    // and nobody knows that before it is let go.
    bool anything_pressed() const;
    // Whether somebody plays with it: letters, digits, arrows, Enter, the space bar, Shift or Control are down, and nothing else that a page or the system may be
    // meant by. `begins`: one of them was pressed in the present step.
    bool plays(bool begins = false) const;
    // The same, if it was one of those with which he walks.
    bool walks() const;
    // The number of the key that was pressed last if it is still down, 0 if not. Shift, control and alt are 16 to 18.
    int key() const { return down(last_key_) ? last_key_ : kNoKey; }
    int last_key() const { return last_key_; }
    // The other number of the key at a place, by what is written there now. It is the place again for a sign that has no number of its own.
    int key_at(int place) const;
    // And what is written there: a letter, a digit or a sign. The American one where our letters have no other.
    std::string name_at(int place) const;
    // What was typed since the step before, as UTF-8. The backspace key is the character 8. Phones and Wayland only report it
    // after show_on_screen(true). The game itself never asks for it.
    const std::string& typed() const { return typed_; }
    // The last character that was typed at any time.
    const std::string& last_character() const { return last_character_; }

    // keyboard_key_release(): the key counts as released until it is really let go and pressed again.
    void release(int key);

    // The keyboard that a system without a real one shows on its screen, as keyboard_virtual_show() wants it. Does nothing
    // where there is none.
    void show_on_screen(bool on);
    bool on_screen() const;

    // For Input.
    void start();  // when the window is there
    void handle(const SDL_Event& event);
    void set(int key, bool held);  // on an American keyboard
    void tap(int key);  // is pressed and let go again
    void begin_step();
    void put_off();     // what was pressed in this step, to the next one (Press::put_off)
    bool take_press();  // that the game has not seen yet (Press::take_away)
    void release_all();
    void clear();
    void take_alt() { is_alt_alone_ = false; }  // The window has changed its size with it.

private:
    void press(int key, int place, bool held);
    void type(const std::string& text);
    void follow_alt();

    static constexpr int kKeys = 2 * kPlaces;

    Press keys_[kKeys];
    int pressed_as_[kPlaces] = {};  // the number by what was written on the key at a place when it was pressed, 0 for none and for one that is not held
    int last_key_ = kNoKey;
    bool is_alt_alone_ = false;   // It is down, and nothing else was pressed since then,
    bool was_alt_alone_ = false;  // or that ended in the present step
    std::string coming_, typed_, last_character_;
};

}  // namespace beyond
