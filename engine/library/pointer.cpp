// Mouse and fingers: GameMaker's mouse_*, device_mouse_* and the like. The numbers of pointers and buttons are in
// system/pointers.h. The input counts in pixels of the window, scripts also ask for the place in the room or in the GUI.
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

const Pointers& pointers(Call& call) { return call.engine().input.pointers; }

// --- Buttons ---------------------------------------------------------------------------------------------------------

Value mouse_check_button(Call& call) { return pointers(call).down(0, call.whole(0)) ? 1 : 0; }
Value mouse_wheel_up(Call& call) { return pointers(call).wheel_up() ? 1 : 0; }
Value mouse_wheel_down(Call& call) { return pointers(call).wheel_down() ? 1 : 0; }
Value read_mouse_button(Call& call) { return pointers(call).button(); }

Value device_mouse_check_button(Call& call) { return pointers(call).down(call.whole(0), call.whole(1)) ? 1 : 0; }
Value device_mouse_check_button_pressed(Call& call) { return pointers(call).pressed(call.whole(0), call.whole(1)) ? 1 : 0; }
Value device_mouse_check_button_released(Call& call) { return pointers(call).released(call.whole(0), call.whole(1)) ? 1 : 0; }

// Two quick clicks never count as another button here, which is what the game wants.
Value device_mouse_dbclick_enable(Call&) { return {}; }

// --- Places ----------------------------------------------------------------------------------------------------------

Picture::Place in_room(Call& call) {
    const int pointer = call.whole(0);
    return call.engine().picture.window_to_room(static_cast<double>(pointers(call).x(pointer)), static_cast<double>(pointers(call).y(pointer)));
}
Value device_mouse_x(Call& call) { return in_room(call).x; }
Value device_mouse_y(Call& call) { return in_room(call).y; }

Picture::Place in_gui(Call& call) {
    const int pointer = call.whole(0);
    return call.engine().picture.window_to_gui(static_cast<double>(pointers(call).x(pointer)), static_cast<double>(pointers(call).y(pointer)));
}
Value device_mouse_x_to_gui(Call& call) { return in_gui(call).x; }
Value device_mouse_y_to_gui(Call& call) { return in_gui(call).y; }

// On the display.
Value display_mouse_get_x(Call& call) { return call.engine().window.x() + static_cast<int>(pointers(call).x(0)); }
Value display_mouse_get_y(Call& call) { return call.engine().window.y() + static_cast<int>(pointers(call).y(0)); }

Value window_mouse_set(Call& call) {
    call.engine().window.move_pointer(call.whole(0), call.whole(1));
    return {};
}

// NovaTouch_Place(button), for the game's own scripts: where a button of the touch screen lies in pixels of the game's picture, as an
// array of x, y, width and height. Nothing while they are away. The numbers are those of TouchControls::Control.
Value touch_place(Call& call) {
    const TouchControls& touch = call.engine().input.touch;
    const int button = call.whole(0);
    if (!touch.shown() || button < 0 || button >= TouchControls::kControls) return {};
    const TouchControls::Shape& shape = touch.shape(static_cast<TouchControls::Control>(button));
    const TouchControls::Part game = touch.game();
    const double place[] = {static_cast<double>(shape.x) - game.x, static_cast<double>(shape.y) - game.y, shape.width, shape.height};
    Ref<Array> array = call.memory().make_array();
    array->values.assign(std::begin(place), std::end(place));
    return array;
}

// NovaTouch_SetAside(button): the game has no use for it in this picture, so it fades away and its place is free. It comes back by itself
// when a picture is drawn without that.
Value touch_set_aside(Call& call) {
    const int button = call.whole(0);
    if (button >= 0 && button < TouchControls::kControls) call.engine().input.touch.set_aside(static_cast<TouchControls::Control>(button));
    return {};
}

// NovaTouch_Tapped(): whether a finger has come in this step that lies on no button, or a click, wherever it is on the screen.
Value touch_tapped(Call& call) { return call.engine().input.tapped_beside_buttons(); }

// NovaTap_Take(x, y, width, height), for pages while they are drawn: whether such a finger or a click has come to this part of the game's
// picture since the picture before, in pixels. How far from the left edge it is, 0 to 1, or -1. Only the first one who asks gets it.
Value tap_take(Call& call) {
    return call.engine().input.pointers.take_tap(call.real(0), call.real(1), call.real(2), call.real(3));
}

const Function pointer_functions[] = {
    {"mouse_check_button", 1, 1, mouse_check_button},
    {"mouse_wheel_up", 0, 0, mouse_wheel_up},
    {"mouse_wheel_down", 0, 0, mouse_wheel_down},
    {"device_mouse_check_button", 2, 2, device_mouse_check_button},
    {"device_mouse_check_button_pressed", 2, 2, device_mouse_check_button_pressed},
    {"device_mouse_check_button_released", 2, 2, device_mouse_check_button_released},
    {"device_mouse_dbclick_enable", 1, 1, device_mouse_dbclick_enable},
    {"device_mouse_x", 1, 1, device_mouse_x},
    {"device_mouse_y", 1, 1, device_mouse_y},
    {"device_mouse_x_to_gui", 1, 1, device_mouse_x_to_gui},
    {"device_mouse_y_to_gui", 1, 1, device_mouse_y_to_gui},
    {"display_mouse_get_x", 0, 0, display_mouse_get_x},
    {"display_mouse_get_y", 0, 0, display_mouse_get_y},
    {"window_mouse_set", 2, 2, window_mouse_set},
    {"NovaTouch_Place", 1, 1, touch_place},
    {"NovaTouch_SetAside", 1, 1, touch_set_aside},
    {"NovaTouch_Tapped", 0, 0, touch_tapped},
    {"NovaTap_Take", 4, 4, tap_take},
};

const Variable pointer_variables[] = {{"mouse_button", read_mouse_button, nullptr}};

}  // namespace

void add_pointer_functions(Scripts& scripts) {
    scripts.add(pointer_functions);
    scripts.add(pointer_variables);
}

}  // namespace beyond
