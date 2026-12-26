#include "system/pointers.h"

#include <SDL.h>

#include "system/window.h"

namespace beyond {

template <typename Asks>
bool Pointers::ask(int pointer, int button, Asks asks) const {
    if (!known(pointer)) return button == kNone;
    const Pointer& one = pointers_[pointer];
    if (button > kNone) return button < kButtons && asks(one.buttons[button]);
    for (const Press& press : one.buttons) {
        if (asks(press)) return button == kAny;
    }
    return button == kNone;
}

bool Pointers::down(int pointer, int button) const {
    return ask(pointer, button, [](const Press& one) { return one.down(); });
}
bool Pointers::pressed(int pointer, int button) const {
    return ask(pointer, button, [](const Press& one) { return one.pressed(); });
}
bool Pointers::released(int pointer, int button) const {
    return ask(pointer, button, [](const Press& one) { return one.released(); });
}

int Pointers::button() const {
    for (int button = kLeft; button < kButtons; button++) {
        if (down(0, button)) return button;
    }
    return kNone;
}

// The pointer that belongs to a finger, or one that is free. nullptr if there is none.
Pointers::Pointer* Pointers::find(int64_t finger, bool fresh) {
    for (Pointer& pointer : pointers_) {
        if (fresh ? !pointer.touched : pointer.touched && pointer.finger == finger) return &pointer;
    }
    return nullptr;
}

void Pointers::handle(const SDL_Event& event, const Window& window) {
    Pointer& mouse = pointers_[0];
    switch (event.type) {
        case SDL_MOUSEMOTION:
            mouse.next_x = static_cast<float>(event.motion.x);
            mouse.next_y = static_cast<float>(event.motion.y);
            window.mouse_to_picture(mouse.next_x, mouse.next_y);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
            constexpr Button kNumbers[] = {kNone, kLeft, kMiddle, kRight, kSide1, kSide2};
            if (event.button.button >= SDL_arraysize(kNumbers)) break;
            mouse.next_x = static_cast<float>(event.button.x);
            mouse.next_y = static_cast<float>(event.button.y);
            window.mouse_to_picture(mouse.next_x, mouse.next_y);
            mouse.buttons[kNumbers[event.button.button]].set(event.type == SDL_MOUSEBUTTONDOWN);
            break;
        }
        case SDL_MOUSEWHEEL:
            next_wheel_ += event.wheel.y;
            break;
        case SDL_FINGERDOWN:
        case SDL_FINGERMOTION:
        case SDL_FINGERUP: {
            float x = event.tfinger.x, y = event.tfinger.y;
            window.finger_to_picture(x, y);
            follow_finger(event.tfinger.fingerId, x, y, event.type == SDL_FINGERDOWN, event.type == SDL_FINGERUP);
            break;
        }
        default: break;
    }
}

void Pointers::follow_finger(int64_t finger, float x, float y, bool comes, bool leaves) {
    Pointer* const pointer = find(finger, comes);
    if (!pointer) return;
    pointer->next_x = x;
    pointer->next_y = y;
    pointer->finger = finger;
    pointer->touched = !leaves;
    pointer->buttons[kLeft].set(!leaves);
}

void Pointers::begin_step() {
    for (Pointer& pointer : pointers_) {
        pointer.x = pointer.next_x;
        pointer.y = pointer.next_y;
        for (Press& button : pointer.buttons) button.begin_step();
        if (!pointer.buttons[kLeft].pressed()) continue;
        give_tap(static_cast<double>(pointer.x), static_cast<double>(pointer.y));
        tap_pointer_ = static_cast<int>(&pointer - pointers_);
    }
    wheel_ = next_wheel_;
    next_wheel_ = 0;
}

void Pointers::give_tap(double x, double y) {
    tap_x_ = x;
    tap_y_ = y;
    tap_waits_ = true;
}

int Pointers::catch_tap(double x, double y, double width, double height) { return take_tap(x, y, width, height) < 0 ? -1 : tap_pointer_; }

double Pointers::take_tap(double x, double y, double width, double height) {
    if (!tap_waits_ || tap_x_ < x || tap_y_ < y || tap_x_ >= x + width || tap_y_ >= y + height) return -1;
    tap_waits_ = false;
    return (tap_x_ - x) / width;
}

bool Pointers::take_press() {
    bool any = false;
    for (Pointer& pointer : pointers_) {
        for (Press& button : pointer.buttons) any |= button.take_away();
    }
    return any;
}

void Pointers::release_all() {
    forget_tap();
    for (Pointer& pointer : pointers_) {
        pointer.touched = false;
        for (Press& button : pointer.buttons) button.set(false);
    }
}

void Pointers::clear() {
    for (Pointer& pointer : pointers_) {
        for (Press& button : pointer.buttons) button.clear();
    }
    wheel_ = next_wheel_ = 0;
    forget_tap();
}

}  // namespace beyond
