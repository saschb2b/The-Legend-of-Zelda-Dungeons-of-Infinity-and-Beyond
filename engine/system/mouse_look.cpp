#include "system/mouse_look.h"

#include <SDL.h>

namespace beyond {

MouseLook::Way MouseLook::take() {
    asked_ = true;
    return now_;
}

bool MouseLook::handle(const SDL_Event& event) {
    if (!catches_ || event.type != SDL_MOUSEMOTION) return false;
    move(event.motion.xrel, event.motion.yrel);
    return true;
}

void MouseLook::move(double x, double y) {
    next_.x += x;
    next_.y += y;
}

void MouseLook::begin_step() {
    catches_ = asked_;
    asked_ = false;
    now_ = catches_ ? next_ : Way();
    next_ = {};
}

void MouseLook::let_go() {
    asked_ = catches_ = false;
    next_ = now_ = {};
}

}  // namespace beyond
