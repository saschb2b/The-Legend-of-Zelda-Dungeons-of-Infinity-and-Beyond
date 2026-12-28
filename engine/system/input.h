// Everything that the player does, taken once before each step, so that it stays the same while the step's scripts run.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "system/controllers.h"
#include "system/echoes.h"
#include "system/keyboard.h"
#include "system/mouse_look.h"
#include "system/pointers.h"
#include "system/seats.h"
#include "system/touch_controls.h"
#include "system/touch_editor.h"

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

    // io_clear(): keys and mouse buttons of this player that are held down now do not count until they are let go and pressed again.
    void clear(int player = 0);

    // Any key, button, click or tap in the present step, wherever it is, but nothing that the system has for itself, and no stick that is pushed. Whoever
    // plays beside the first one has only one controller or the keys. And what players press to go back: Escape, or B on a controller.
    bool anything_pressed(int player = 0) const;
    bool back_pressed() const;
    // Whether a finger has come in the present step that lies on none of the buttons of the touch screen, or a click of the mouse.
    bool tapped_beside_buttons() const { return tapped_beside_; }

    // Whether the player's hand is at the mouse. The pointer is only in the way otherwise.
    bool mouse_in_use() const { return mouse_in_use_; }
    // Whether the last thing that somebody has pressed was a button of the mouse, and no key, no button of a controller and not the touch screen.
    bool clicks() const { return clicks_; }
    // Whether prompts show the buttons of a controller and no keys: one was used last, or nobody has used anything yet and one is there from the start.
    bool shows_controller(int player = 0) const;
    // The slot of the controller in the player's hands: the one that was used last, or the first one that is there. -1 for none, and
    // Controllers::kMissing for a lost one. Anybody else has always the same (seats), and none if he plays with keys.
    int controller_in_hand(int player = 0) const;
    // The controller in the player's hands has gone: it is switched off, empty or too far away. This is the number of that loss, from 1 on, until it is
    // back or the player has used anything else, be it only a finger. 0 while none is lost.
    int lost_controller() const { return hand_ == kNobody && last_controller_ == Controllers::kMissing ? losses_ : 0; }

    // --- Several heroes, each on a device of his own (engine/net) ----------------------------------------------------
    // Every device calculates the whole game. So no script of a hero feels this device any more: what each of them presses comes step by step from play(), also
    // for whoever sits here. What he presses is in held_here() after each step. It goes out first and comes back together with that of the others.

    // What one of them holds in one step, whatever with: a bit for each thing that a player can mean (NovaPartyWire_Verbs), and where his thumbs are, from
    // -kMostPush to kMostPush. Up and left are negative.
    struct Held {
        uint32_t down = 0;
        int16_t x = 0, y = 0, right_x = 0, right_y = 0;
        bool operator==(const Held& other) const {
            return down == other.down && x == other.x && y == other.y && right_x == other.right_x && right_y == other.right_y;
        }
    };
    static constexpr int kMostPush = 32767;
    static constexpr uint32_t kAway = 1u << 31;  // the controller of whoever sits there is off or empty
    Held held_here() const { return here_; }
    // Before begin_step(), in every step and for each hero. A hero who is not there yet comes in with it, as if somebody had taken up a second controller.
    void play(int player, const Held& held);
    // This one feels this device again. Whoever came over the wire has nobody any more who moves him, and goes home.
    void play_here(int player);
    bool is_played(int player) const { return player >= 0 && player < Seats::kMost && played_[static_cast<size_t>(player)].on; }
    bool plays_apart() const;  // any of them
    const Held& held(int player) const { return played_[static_cast<size_t>(player)].held; }
    // For the scripts that find out what is pressed at this device. As long as they listen their moment belongs to no hero.
    void listen(bool on) { listens_ = on; }
    void hold(const Held& held) { here_ = held; }
    // Whether the scripts of this player feel what is pressed there, the slot of a controller or Seats::kKeys. And whether mouse and fingers are his.
    bool feels(int player, int slot) const { return plays_apart() ? listens_ : seats.feels(player, slot); }
    bool points(int player) const { return plays_apart() ? listens_ : player == 0; }

    Keyboard keyboard;
    Pointers pointers;
    Controllers controllers;
    Seats seats;  // whose they are
    MouseLook look;
    // The buttons on the touch screen. While they are there, they are also a controller called "Touch" in the first slot.
    TouchControls touch;
    // While it is on, fingers go to it, and the player moves those buttons.
    TouchEditor editor{touch};

    // Fingers that a test puts on the screen, keys that it presses, and what it does with a mouse.
    void add_fingers(std::vector<ScriptedFinger> fingers) { fingers_ = std::move(fingers); }
    void add_keys(std::vector<ScriptedPress> keys) { keys_ = std::move(keys); }
    void add_mouse(std::vector<ScriptedMouse> mouse) { mouse_ = std::move(mouse); }

    // For take_events().
    void handle(const SDL_Event& event, const Window& window);
    void set_focus(bool focused);
    // The buttons on the touch screen find their places in the window and give the game its own.
    void arrange(Window& window);
    // Whether something goes on behind them that has all of the window (TouchControls::fill). The window knows it at once.
    void fill(bool on, Window& window);

private:
    static constexpr int kNobody = -2, kKeys = -1;  // or the slot of a controller

    bool give_finger(int64_t finger, float x, float y, bool comes, bool leaves);
    bool take_finger(const SDL_Event& event, const Window& window);
    void press_button(ScriptedFinger& finger, int64_t number);
    void play_fingers(int64_t step);
    void play_keys(int64_t step);
    void play_mouse(int64_t step);
    void follow_hand(int64_t step);
    void follow_loss();

    std::vector<ScriptedFinger> fingers_;
    std::vector<ScriptedPress> keys_;
    std::vector<ScriptedMouse> mouse_;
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
    struct Played {
        bool on = false;
        Held held;
        uint32_t before = 0;                     // what was down in the last step
    };
    std::array<Played, Seats::kMost> played_;    // over the wire
    Held here_;
    bool listens_ = false;
};

// Gives everything that has happened to the window and the input. To be called at least once in each turn of the program's loop
// and before each step.
void take_events(Window& window, Input& input);

}  // namespace beyond
