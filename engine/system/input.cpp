#include "system/input.h"

#include <SDL.h>

#include <algorithm>
#include <cstdlib>

#include "system/platform.h"
#include "system/window.h"

namespace beyond {

static constexpr int kEscape = 27;

bool Input::start(bool devices) {
    devices_ = devices;
    if (devices && made_for_fingers()) touch.show();
    // Fingers and mouse are told apart here.
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    return controllers.start(devices);
}

void Input::stop() { controllers.stop(); }

void Input::set_focus(bool focused) {
    if (focused == window_focused_) return;
    window_focused_ = focused;
    if (focused) return;
    lost_ = true;
    keyboard.release_all();
    pointers.release_all();
    controllers.release_all();
    touch.release_all();
}

void Input::begin_step(int64_t step) {
    const bool was_paused = paused_;
    paused_ = lost_;
    lost_ = false;
    focused_ = window_focused_ && !paused_ && !was_paused;
    tapped_ = finger_came_;
    finger_came_ = false;
    // A phone's key for going back is Escape, which every menu knows. The controller in use presses SELECT with it, which means the same,
    // so that the game's library for input stays with that one and does not change over to a keyboard that nobody has.
    if (goes_back_) keyboard.tap(kEscape);
    keyboard.begin_step();
    pointers.begin_step();
    for (size_t i = 0; i < script_.size(); i++) {
        const ScriptedFinger& finger = script_[i];
        const int64_t number = -1 - static_cast<int64_t>(i);
        if (finger.begin == step) {
            touch.down(number, static_cast<float>(finger.x), static_cast<float>(finger.y));
            tapped_ = true;
        }
        if (finger.end == step) touch.up(number);
    }
    const TouchControls::Held held = touch.take();
    tapped_beside_ = held.beside;
    controllers.set_touch(touch.shown(), held);
    if (goes_back_ && hand_ != kKeys) controllers.tap(std::max(hand_, 0), Controllers::kSelect);
    goes_back_ = false;
    controllers.begin_step(step, window_focused_);
    follow_hand();
}

// The game's library for input reads one device. When something is pressed on another one it changes over, but asks for the buttons there only
// from the next step on. A quick tap would be over by then. So the first press on another device lasts through two steps.
void Input::follow_hand() {
    const auto begun = [this](int hand) { return hand == kKeys ? keyboard.pressed(Keyboard::kAnyKey) : controllers.begun(hand); };
    if (hand_ >= 0 && !controllers.connected(hand_)) hand_ = kNobody;
    if (hand_ != kNobody && begun(hand_)) return;
    for (int hand = Controllers::kSlots - 1; hand >= kKeys; hand--) {  // it looks in this order, too
        if (!begun(hand)) continue;
        hand_ = hand;
        if (hand == kKeys) keyboard.hold_on();
        else controllers.hold_on(hand);
        return;
    }
}

bool Input::anything_pressed() const {
    return tapped_ || keyboard.pressed(Keyboard::kAnyKey) || pointers.pressed(0, Pointers::kAny) || controllers.anything_pressed();
}

bool Input::back_pressed() const {
    return keyboard.pressed(kEscape) || controllers.back_pressed();
}

void Input::arrange(Window& window) {
    touch.set_controller(controllers.any());
    touch.set_screen(window.touch_screen());
    window.show_game_in(touch.game());
}

void Input::clear() {
    keyboard.clear();
    pointers.clear();
}

// True if this is a finger on one of the buttons.
bool Input::take_finger(const SDL_Event& event, const Window& window) {
    if (event.type != SDL_FINGERDOWN && event.type != SDL_FINGERMOTION && event.type != SDL_FINGERUP) return false;
    float x = event.tfinger.x, y = event.tfinger.y;
    window.finger_to_window(x, y);
    const int64_t finger = event.tfinger.fingerId;
    if (event.type == SDL_FINGERDOWN) return touch.down(finger, x, y);
    return event.type == SDL_FINGERUP ? touch.up(finger) : touch.move(finger, x, y);
}

// Whether the player's hands are at a keyboard. Phones send keys too, for their volume.
static bool is_typed(SDL_Scancode key) {
    switch (key) {
        case SDL_SCANCODE_UNKNOWN:
        case SDL_SCANCODE_VOLUMEUP:
        case SDL_SCANCODE_VOLUMEDOWN:
        case SDL_SCANCODE_MUTE:
        case SDL_SCANCODE_AUDIOMUTE:
        case SDL_SCANCODE_POWER: return false;
        default: return true;
    }
}

void Input::handle(const SDL_Event& event, const Window& window) {
    if (!devices_) return;
    switch (event.type) {
        case SDL_MOUSEMOTION:
            if (event.motion.xrel != 0 || event.motion.yrel != 0) mouse_in_use_ = true;
            break;
        case SDL_KEYDOWN:
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_FINGERDOWN:
            mouse_in_use_ = false;
            finger_came_ |= event.type == SDL_FINGERDOWN;
            break;
        case SDL_CONTROLLERAXISMOTION:
            if (std::abs(event.caxis.value) > 16000) mouse_in_use_ = false;
            break;
        default: break;
    }
    controllers.handle(event, window_focused_);
    if (!window_focused_) return;
    if (take_finger(event, window)) return;
    if ((event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) && event.key.keysym.scancode == SDL_SCANCODE_AC_BACK) {
        goes_back_ |= event.type == SDL_KEYDOWN && !event.key.repeat;
        return;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN || (event.type == SDL_KEYDOWN && is_typed(event.key.keysym.scancode))) touch.hide();
    keyboard.handle(event);
    pointers.handle(event, window);
}

void take_events(Window& window, Input& input) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        window.handle(event);
        if (window.take_switch(event)) continue;
        input.set_focus(window.focused());
        input.arrange(window);
        input.handle(event, window);
    }
    if (!window.focused()) input.set_focus(false);  // on a phone it only counts after a while
    input.arrange(window);
    window.show_pointer(input.mouse_in_use());
}

}  // namespace beyond
