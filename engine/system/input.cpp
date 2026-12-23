#include "system/input.h"

#include <SDL.h>

#include <cstdlib>

#include "system/window.h"

namespace beyond {

bool Input::start(bool devices) {
    devices_ = devices;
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
}

void Input::begin_step(int64_t step) {
    const bool was_paused = paused_;
    paused_ = lost_;
    lost_ = false;
    focused_ = window_focused_ && !paused_ && !was_paused;
    keyboard.begin_step();
    pointers.begin_step();
    controllers.begin_step(step, window_focused_);
}

void Input::clear() {
    keyboard.clear();
    pointers.clear();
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
            break;
        case SDL_CONTROLLERAXISMOTION:
            if (std::abs(event.caxis.value) > 16000) mouse_in_use_ = false;
            break;
        default: break;
    }
    controllers.handle(event, window_focused_);
    if (!window_focused_) return;
    keyboard.handle(event);
    pointers.handle(event, window);
}

void take_events(Window& window, Input& input) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        window.handle(event);
        input.set_focus(window.focused());
        input.handle(event, window);
    }
    window.show_pointer(input.mouse_in_use());
}

}  // namespace beyond
