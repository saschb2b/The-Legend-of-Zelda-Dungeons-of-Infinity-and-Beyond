// Everything that the player does, taken once before each step, so that it stays the same while the step's scripts run.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "system/controllers.h"
#include "system/echoes.h"
#include "system/keyboard.h"
#include "system/pointers.h"
#include "system/touch_controls.h"

namespace beyond {

class Input {
public:
    // Starts listening to keys and controllers, when the window is there. Without `devices` only the scripted one counts, so that a test does not depend on what is
    // plugged in or typed. False if SDL cannot do it, then the keyboard still works.
    bool start(bool devices);
    // Has to be called at the end.
    void stop();

    // Takes what has happened since the step before. Steps count from 0.
    void begin_step(int64_t step);
    // While the game waits for its next step (App::linger): whether the player has pressed anything since the last one, or looks at another window. The
    // game never sees that press. What was held down before goes on as it is, and whatever is let go is let go. A test that plays presses nothing here.
    bool take_press();

    // os_is_paused(): the window lost the focus since the step before. Everything counts as let go then and stays so until the
    // focus is back.
    bool paused() const { return paused_; }
    // window_has_focus(). Always false for one more step after paused(), because the game's input library waits for that to
    // believe in the focus again.
    bool focused() const { return focused_; }

    // io_clear(): keys and mouse buttons that are held down now do not count until they are let go and pressed again.
    void clear();

    // Any key, button, click or tap in the present step, wherever it is, but nothing that the system has for itself, and no stick that is pushed. And
    // what players press to go back: Escape, or B on a controller.
    bool anything_pressed() const;
    bool back_pressed() const;
    // Whether a finger has come in the present step that lies on none of the buttons of the touch screen, or a click of the mouse.
    bool tapped_beside_buttons() const { return tapped_beside_; }

    // Whether the player's hand is at the mouse. The pointer is only in the way otherwise.
    bool mouse_in_use() const { return mouse_in_use_; }
    // Whether the last thing that somebody has pressed was a button of the mouse, and no key, no button of a controller and not the touch screen.
    bool clicks() const { return clicks_; }
    // Whether prompts show the buttons of a controller and no keys: one was used last, or nobody has used anything yet and one is there from the start.
    bool shows_controller() const;
    // The slot of the controller in the player's hands: the one that was used last, or the first one that is there. -1 for none, and
    // Controllers::kMissing for a lost one.
    int controller_in_hand() const;
    // The controller in the player's hands has gone: it is switched off, empty or too far away. This is the number of that loss, from 1 on, until it is
    // back or the player has used anything else, be it only a finger. 0 while none is lost.
    int lost_controller() const { return hand_ == kNobody && last_controller_ == Controllers::kMissing ? losses_ : 0; }

    Keyboard keyboard;
    Pointers pointers;
    Controllers controllers;
    // The buttons on the touch screen. While they are there, they are also a controller called "Touch" in the first slot.
    TouchControls touch;

    // Fingers that a test puts on the screen, and keys that it presses.
    void add_fingers(std::vector<ScriptedFinger> fingers) { fingers_ = std::move(fingers); }
    void add_keys(std::vector<ScriptedPress> keys) { keys_ = std::move(keys); }

    // For take_events().
    void handle(const SDL_Event& event, const Window& window);
    void set_focus(bool focused);
    // The buttons on the touch screen find their places in the window and give the game its own.
    void arrange(Window& window);
    // Whether something goes on behind them that has all of the window (TouchControls::fill). The window knows it at once.
    void fill(bool on, Window& window);

private:
    static constexpr int kNobody = -2, kKeys = -1;  // or the slot of a controller

    bool take_finger(const SDL_Event& event, const Window& window);
    void press_button(ScriptedFinger& finger, int64_t number);
    void play_fingers(int64_t step);
    void play_keys(int64_t step);
    void follow_hand(int64_t step);
    void follow_loss();

    std::vector<ScriptedFinger> fingers_;
    std::vector<ScriptedPress> keys_;
    Echoes echoes_;
    bool devices_ = false;
    bool window_focused_ = true;  // right now
    bool lost_ = false;           // since the last step
    bool paused_ = false, focused_ = true;
    bool mouse_in_use_ = false, clicks_ = false;
    bool is_blind_click_ = false;                // since the last step, one came while the pointer was hidden
    bool finger_came_ = false, tapped_ = false;  // since the last step, and before the present one
    bool tapped_beside_ = false;                 // the same, if it was none of the buttons
    bool goes_back_ = false;                     // since the last step
    bool clicked_ = false;                       // the same, with a mouse
    int hand_ = kNobody;                         // where the player has pressed something last,
    int last_controller_ = -1;                   // and on which controller. Controllers::kMissing if that has gone
    int losses_ = 0;                             // so often one has
    bool from_start_ = false;                    // one was there when the game began, or it is part of the device
};

// Gives everything that has happened to the window and the input. To be called at least once in each turn of the program's loop
// and before each step.
void take_events(Window& window, Input& input);

}  // namespace beyond
