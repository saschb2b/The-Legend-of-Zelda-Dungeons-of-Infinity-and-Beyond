#include "system/input.h"

#include <SDL.h>

#include <algorithm>
#include <cstdlib>

#include "system/platform.h"
#include "system/vita.h"
#include "system/window.h"

namespace beyond {

static constexpr int kEscape = 27;
static constexpr int64_t kStart = 180;  // steps, in which some systems still find controllers

bool Input::start(bool devices) {
    devices_ = devices;
    if (devices && made_for_fingers()) touch.show();
    if (has_buttons_beside_screen()) touch.show_never();
#if defined(__ANDROID__)
    else if (touch.shown()) controllers.share_touch();
#endif
    if (!devices && environment("BEYOND_TEST_ANDROID_TOUCH") == "1") controllers.share_touch();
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
    if (controllers.shares_touch()) finger_came_ = goes_back_ = false;
    echoes_.forget();
    keyboard.release_all();
    pointers.release_all();
    look.let_go();
    controllers.release_all();
    touch.release_all();
    editor.release_all();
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
    play_mouse(step);
    play_fingers(step);
    keyboard.begin_step();
    pointers.begin_step();
    look.begin_step();
    // While the pointer was hidden nobody saw what lies below it. Such a click only shows it.
    if (is_blind_click_) pointers.forget_tap();
    is_blind_click_ = false;
    // On a page, a question or a message a finger only means what it touches there. Beside a real controller it brings up no buttons.
    const bool brings_buttons = tapped_ && seats.accepts_touch() && !touch.has_page() && !touch.shown();
    if (brings_buttons) touch.set_controller(false);
    const TouchControls::Held held = touch.take();
    tapped_beside_ = held.beside || pointers.pressed(0, Pointers::kLeft);
    controllers.set_touch(touch.shown(), held);
    if (goes_back_ && hand_ != kKeys) controllers.tap(std::max(hand_, 0), Controllers::kSelect);
    controllers.begin_step(step, window_focused_);
    // One that is back is still his.
    seats.begin_step(controllers, keyboard, hand_ == kNobody ? last_controller_ : hand_ == kKeys ? Seats::kKeys : hand_);
    if (controllers.shares_touch() && touch.shown() && !plays_apart()) {
        for (int slot = 0; slot < Controllers::kSlots; slot++) {
            if (!controllers.connected(slot) || controllers.is_touch(slot) || !seats.feels(0, slot)) continue;
            // Going back on the phone also sends a synthetic SELECT. Only a fresh press on his pad takes the screen back.
            if (controllers.starts(slot) && !goes_back_ && focused_) {
                touch.set_controller(true);
                controllers.set_touch(false, {});
                break;
            }
            if (brings_buttons) controllers.put_down(slot);
        }
    }
    goes_back_ = false;
    follow_hand(step);
}

// True if it belongs to the buttons on the touch screen.
bool Input::give_finger(int64_t finger, float x, float y, bool comes, bool leaves) {
    if (editor.is_on()) return comes ? editor.down(finger, x, y) : leaves ? editor.up(finger) : editor.move(finger, x, y);
    if (comes && controllers.shares_touch() && !touch.shown() && seats.accepts_touch() && !touch.has_page()) {
        touch.show();  // the first tap only brings the buttons, and does not also click on the game
        return true;
    }
    return comes ? touch.down(finger, x, y) : leaves ? touch.up(finger) : touch.move(finger, x, y);
}

// One that is to press a button comes down in its middle. The stick has to be pushed from there, the D-pad is pressed beside it.
void Input::press_button(ScriptedFinger& finger, int64_t number) {
    const TouchControls::Shape& shape = touch.shape(static_cast<TouchControls::Control>(finger.control));
    const float x = shape.x + shape.width / 2, y = shape.y + shape.height / 2;
    finger.x = static_cast<int>(x + 0.3f * shape.width * static_cast<float>(finger.right));
    finger.y = static_cast<int>(y + 0.3f * shape.width * static_cast<float>(finger.down));
    finger.end_x += finger.x;
    finger.end_y += finger.y;
    if (touch.choice().stick && give_finger(number, x, y, true, false)) give_finger(number, static_cast<float>(finger.x), static_cast<float>(finger.y), false, false);
    else give_finger(number, static_cast<float>(finger.x), static_cast<float>(finger.y), true, false);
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
        if (give_finger(number, x, y, comes, leaves)) continue;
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

void Input::play_mouse(int64_t step) {
    for (const ScriptedMouse& one : mouse_) {
        if (step < one.begin || step > one.end) continue;
        if (one.button == Pointers::kNone) {
            if (step < one.end) look.move(one.x, one.y);
        } else if (step == one.begin || step == one.end) {
            pointers.press(one.button, step == one.begin);
            clicked_ |= step == one.begin;
        }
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
    // While two play a click may come of the second one's controller, because Steam makes a mouse of its pads. It takes nothing out of the first one's hands
    const bool are_keys_his = seats.player_of(Seats::kKeys) == 0;
    const bool typed = (keyboard.pressed(Keyboard::kAnyKey) && seats.feels(0, Seats::kKeys)) || (clicked_ && are_keys_his && !(hand_ >= 0 && seats.several()));
    clicked_ = false;
    from_start_ |= controllers.any() && (step < kStart || controllers.are_built_in());
    if ((hand_ >= 0 && !controllers.connected(hand_)) || (hand_ == kKeys && !are_keys_his)) hand_ = kNobody;
    follow_loss();
    const auto take = [&](int hand) {
        hand_ = hand;
        if (are_keys_his) keyboard.put_off();
        if (hand != kKeys) controllers.take_up(hand), last_controller_ = hand;
    };
    if (seats.taken_up() != Seats::kNone) {
        take(seats.taken_up() == Seats::kKeys ? kKeys : seats.taken_up());
        return;
    }
    const auto begun = [&](int hand) { return hand == kKeys ? typed : controllers.begun(hand) || (hand_ == kNobody && tapped_ && touch.shown() && seats.accepts_touch() && controllers.is_touch(hand)); };
    if (hand_ != kNobody && begun(hand_)) return;
    for (int hand = Controllers::kSlots - 1; hand >= kKeys; hand--) {  // it looks in this order, too
        if (!begun(hand) || (hand != kKeys && !seats.feels(0, hand))) continue;
        take(hand);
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
bool Input::shows_controller(int player) const {
    if (player > 0 && !plays_apart()) return seats.slot_of(player) != Seats::kKeys;
    if (hand_ != kNobody) return hand_ != kKeys;
    return last_controller_ == Controllers::kMissing || (controllers.any() && (from_start_ || last_controller_ >= 0));
}

int Input::controller_in_hand(int player) const {
    if (player > 0 && !plays_apart()) return seats.slot_of(player) == Seats::kKeys ? -1 : seats.slot_of(player);
    if (last_controller_ == Controllers::kMissing || (controllers.connected(last_controller_) && seats.player_of(last_controller_) == 0)) return last_controller_;
    for (int slot = 0; slot < Controllers::kSlots; slot++) {
        if (controllers.connected(slot) && seats.player_of(slot) == 0) return slot;
    }
    return -1;
}

bool Input::anything_pressed(int player) const {
    if (is_played(player)) return (held(player).down & ~played_[static_cast<size_t>(player)].before & ~kAway) != 0;
    for (int slot = 0; slot < Controllers::kSlots; slot++) {
        if (seats.feels(player, slot) && controllers.anything_pressed(slot)) return true;
    }
    return (seats.feels(player, Seats::kKeys) && keyboard.anything_pressed()) || (player == 0 && (tapped_ || pointers.pressed(0, Pointers::kAny)));
}

// --- Several heroes, each on a device of his own ----------------------------------------------------------------------

void Input::play(int player, const Held& held) {
    if (player < 0 || player >= Seats::kMost) return;
    Played& one = played_[static_cast<size_t>(player)];
    one.before = one.on ? one.held.down : 0;
    one.held = held;
    one.on = true;
    seats.play_apart(true);
}

void Input::play_here(int player) {
    if (player < 0 || player >= Seats::kMost) return;
    played_[static_cast<size_t>(player)] = {};
    if (plays_apart()) return;
    seats.play_apart(false);
    here_ = {};
    listens_ = false;
}

bool Input::plays_apart() const {
    return std::any_of(played_.begin(), played_.end(), [](const Played& one) { return one.on; });
}

bool Input::back_pressed() const {
    return keyboard.pressed(kEscape) || controllers.back_pressed();
}

void Input::arrange(Window& window) {
    // A finger can take the first hero again when somebody beside him takes up a controller.
    const bool using_touch = controllers.shares_touch() && controllers.is_touch(hand_) && !plays_apart();
    touch.set_controller(controllers.any() && !((seats.accepts_touch() || using_touch) && touch.shown()));
    touch.set_screen(window.touch_screen());
    if (editor.is_on()) editor.follow_window();
    window.show_game_in(touch.game());
    tell_in_game(touch.is_in_game());
}

void Input::fill(bool on, Window& window) {
    touch.fill(on);
    if (touch.shown()) window.show_game_in(touch.game());
}

// Whoever plays over a wire has none of these.
void Input::clear(int player) {
    if (plays_apart()) return;
    if (seats.player_of(Seats::kKeys) == player) keyboard.clear();
    if (player == 0) pointers.clear();
}

// True if this is a finger on one of the buttons.
bool Input::take_finger(const SDL_Event& event, const Window& window) {
    if (event.type != SDL_FINGERDOWN && event.type != SDL_FINGERMOTION && event.type != SDL_FINGERUP) return false;
    float x = event.tfinger.x, y = event.tfinger.y;
    window.finger_to_window(x, y);
    if (event.type == SDL_FINGERDOWN) controllers.forget_keys();
    return give_finger(event.tfinger.fingerId, x, y, event.type == SDL_FINGERDOWN, event.type == SDL_FINGERUP);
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
    if (controllers.shares_touch()) {
        if ((event.type == SDL_FINGERDOWN || event.type == SDL_FINGERUP || event.type == SDL_FINGERMOTION) &&
            (!window_focused_ || event.tfinger.touchId == SDL_MOUSE_TOUCHID)) return;
        if ((event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) && event.button.which == SDL_TOUCH_MOUSEID) return;
    }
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
    if (!window_focused_ || look.handle(event)) return;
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
#if defined(__vita__)
    vita_events();
#endif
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
    window.catch_pointer(input.look.catches());
}

}  // namespace beyond
