#include "system/input.h"

#include <SDL.h>

#include <algorithm>
#include <cstdlib>

#include "system/platform.h"
#include "system/window.h"

namespace beyond {

static constexpr int kEscape = 27;
static constexpr int64_t kStart = 180;  // steps, in which some systems still find controllers

bool Input::start(bool devices) {
    devices_ = devices;
    if (devices && made_for_fingers()) touch.show();
    if (has_buttons_beside_screen()) touch.show_never();
    // Fingers and mouse are told apart here.
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    keyboard.start();
    return controllers.start(devices);
}

void Input::stop() { controllers.stop(); }

void Input::set_focus(bool focused) {
    if (focused == window_focused_) return;
    window_focused_ = focused;
    if (focused) return;
    lost_ = true;
    echoes_.forget();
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
    play_keys(step);
    play_fingers(step);
    keyboard.begin_step();
    pointers.begin_step();
    // While the pointer was hidden nobody saw what lies below it. Such a click only shows it.
    if (is_blind_click_) pointers.forget_tap();
    is_blind_click_ = false;
    const TouchControls::Held held = touch.take();
    tapped_beside_ = held.beside || pointers.pressed(0, Pointers::kLeft);
    controllers.set_touch(touch.shown(), held);
    if (goes_back_ && hand_ != kKeys) controllers.tap(std::max(hand_, 0), Controllers::kSelect);
    goes_back_ = false;
    controllers.begin_step(step, window_focused_);
    follow_hand(step);
}

// One that is to press a button comes down in its middle. The stick has to be pushed from there, the D-pad is pressed beside it.
void Input::press_button(ScriptedFinger& finger, int64_t number) {
    const TouchControls::Shape& shape = touch.shape(static_cast<TouchControls::Control>(finger.control));
    const float x = shape.x + shape.width / 2, y = shape.y + shape.height / 2;
    finger.x = finger.end_x = static_cast<int>(x + 0.3f * shape.width * static_cast<float>(finger.right));
    finger.y = finger.end_y = static_cast<int>(y + 0.3f * shape.width * static_cast<float>(finger.down));
    if (touch.choice().stick && touch.down(number, x, y)) touch.move(number, static_cast<float>(finger.x), static_cast<float>(finger.y));
    else touch.down(number, static_cast<float>(finger.x), static_cast<float>(finger.y));
}

void Input::play_fingers(int64_t step) {
    for (size_t i = 0; i < fingers_.size(); i++) {
        ScriptedFinger& finger = fingers_[i];
        const int64_t number = -1 - static_cast<int64_t>(i), end = finger.more.empty() ? finger.end : finger.more.back().step;
        if (step < finger.begin || step > end) continue;
        const bool comes = step == finger.begin, leaves = step == end;
        tapped_ |= comes;
        if (comes && finger.control >= 0) {
            press_button(finger, number);
            continue;
        }
        ScriptedFinger::Stop from = {finger.begin, finger.x, finger.y}, to = {finger.end, finger.end_x, finger.end_y};
        for (size_t stop = 0; stop < finger.more.size() && step > to.step; stop++) from = to, to = finger.more[stop];
        const float way = to.step > from.step ? static_cast<float>(step - from.step) / static_cast<float>(to.step - from.step) : 0;
        const float x = static_cast<float>(from.x) + way * static_cast<float>(to.x - from.x);
        const float y = static_cast<float>(from.y) + way * static_cast<float>(to.y - from.y);
        if (comes ? touch.down(number, x, y) : leaves ? touch.up(number) : touch.move(number, x, y)) continue;
        const TouchControls::Part game = touch.game();
        pointers.follow_finger(number, x - static_cast<float>(game.x), y - static_cast<float>(game.y), comes, leaves);
    }
}

void Input::play_keys(int64_t step) {
    for (const ScriptedPress& key : keys_) {
        if (key.begin == step) touch.hide();
        if (key.begin == step || key.end == step) keyboard.set(key.button, key.begin == step);
    }
}

bool Input::take_press() {
    bool any = finger_came_ || goes_back_ || lost_;
    finger_came_ = goes_back_ = clicked_ = false;
    any |= keyboard.take_press();
    any |= pointers.take_press();
    any |= controllers.take_press(window_focused_);
    any |= touch.take_press();
    return any;
}

// The game's library for input reads one device. When something is down on another one it changes over, but asks for the buttons there only from the
// next step on. So the first press on another device lasts through two steps, and scripts that ask for it themselves hear of it in the second one as
// well. Otherwise Escape would close a page in the first and open another one in the second.
void Input::follow_hand(int64_t step) {
    const bool typed = keyboard.pressed(Keyboard::kAnyKey) || clicked_;
    clicked_ = false;
    from_start_ |= controllers.any() && (step < kStart || controllers.are_built_in());
    const auto begun = [&](int hand) { return hand == kKeys ? typed : controllers.begun(hand); };
    if (hand_ >= 0 && !controllers.connected(hand_)) hand_ = kNobody;
    follow_loss();
    if (hand_ != kNobody && begun(hand_)) return;
    for (int hand = Controllers::kSlots - 1; hand >= kKeys; hand--) {  // it looks in this order, too
        if (!begun(hand)) continue;
        hand_ = hand;
        keyboard.put_off();
        if (hand != kKeys) controllers.take_up(hand), last_controller_ = hand;
        return;
    }
}

// One that is back has not been used again yet, so it can be lost once more.
void Input::follow_loss() {
    if (last_controller_ == Controllers::kMissing) {
        last_controller_ = hand_ == kNobody && !tapped_ ? controllers.find_missing() : -1;
    } else if (hand_ == kNobody && controllers.miss(last_controller_)) {
        last_controller_ = Controllers::kMissing;
        losses_++;
    }
}

// A mouse that only moves counts for nothing: Steam moves it with the controllers that have a trackpad, and when it starts a game. Who waits for a
// controller still sees its buttons.
bool Input::shows_controller() const {
    if (hand_ != kNobody) return hand_ != kKeys;
    return last_controller_ == Controllers::kMissing || (controllers.any() && (from_start_ || last_controller_ >= 0));
}

int Input::controller_in_hand() const {
    if (last_controller_ == Controllers::kMissing || controllers.connected(last_controller_)) return last_controller_;
    for (int slot = 0; slot < Controllers::kSlots; slot++) {
        if (controllers.connected(slot)) return slot;
    }
    return -1;
}

bool Input::anything_pressed() const {
    return tapped_ || keyboard.anything_pressed() || pointers.pressed(0, Pointers::kAny) || controllers.anything_pressed();
}

bool Input::back_pressed() const {
    return keyboard.pressed(kEscape) || controllers.back_pressed();
}

void Input::arrange(Window& window) {
    touch.set_controller(controllers.any());
    touch.set_screen(window.touch_screen());
    window.show_game_in(touch.game());
}

void Input::fill(bool on, Window& window) {
    touch.fill(on);
    if (touch.shown()) window.show_game_in(touch.game());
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
    if (event.type == SDL_FINGERDOWN) {
        controllers.forget_keys();
        return touch.down(finger, x, y);
    }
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
    if (!devices_ || echoes_.take(event, controllers.may_type(), controllers.may_point())) return;
    switch (event.type) {
        case SDL_MOUSEMOTION:
            if (event.motion.xrel != 0 || event.motion.yrel != 0) mouse_in_use_ = true;
            break;
        case SDL_MOUSEBUTTONDOWN:
            is_blind_click_ |= !mouse_in_use_;
            mouse_in_use_ = clicks_ = true;
            clicked_ |= window_focused_;
            break;
        case SDL_MOUSEWHEEL: clicked_ |= window_focused_; break;
        case SDL_KEYDOWN:
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_FINGERDOWN:
            mouse_in_use_ = clicks_ = false;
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
    SDL_PumpEvents();
    input.controllers.look();
    // A key comes after the button that it is the echo of, but SDL reports the keys first.
    while (input.controllers.any_types() && SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_JOYAXISMOTION, SDL_FINGERDOWN - 1) > 0) input.handle(event, window);
    while (SDL_PollEvent(&event)) {
        window.handle(event);
        if (window.take_switch(event)) {
            input.keyboard.take_alt();
            continue;
        }
        input.set_focus(window.focused());
        input.arrange(window);
        input.handle(event, window);
    }
    if (!window.focused()) input.set_focus(false);  // on a phone it only counts after a while
    input.arrange(window);
    window.show_pointer(input.mouse_in_use());
}

}  // namespace beyond
