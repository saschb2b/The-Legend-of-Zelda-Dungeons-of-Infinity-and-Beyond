// The keyboard with GameMaker's key numbers, which are those of Windows: letters and digits have the number of their character,
// for example 65 for A, and 13 is Enter, 27 Escape, 32 the space bar, 37 to 40 the arrows.
#pragma once

#include <string>

#include "system/press.h"

union SDL_Event;

namespace beyond {

class Keyboard {
public:
    static constexpr int kNoKey = 0, kAnyKey = 1;  // may be asked for like keys

    // In the present step. Shift, control and alt have a number for both keys (16 to 18) and one for each side (160 to 165).
    bool down(int key) const;
    bool pressed(int key) const;
    bool released(int key) const;
    // The number of the key that was pressed last if it is still down, 0 if not. Shift, control and alt are 16 to 18.
    int key() const { return down(last_key_) ? last_key_ : kNoKey; }
    int last_key() const { return last_key_; }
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
    void handle(const SDL_Event& event);
    void set(int key, bool held);
    void tap(int key);  // is pressed and let go again
    void begin_step();
    void put_off();     // what was pressed in this step, to the next one (Press::put_off)
    bool take_press();  // that the game has not seen yet (Press::take_away)
    void release_all();
    void clear();

private:
    void type(const std::string& text);

    static constexpr int kKeys = 256;

    Press keys_[kKeys];
    int last_key_ = kNoKey;
    std::string coming_, typed_, last_character_;
};

}  // namespace beyond
