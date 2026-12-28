// Mouse and fingers: GameMaker's mouse_*, device_mouse_* and the like. The numbers of pointers and buttons are in
// system/pointers.h. The input counts in pixels of the window, scripts also ask for the place in the room or in the GUI.
#include <algorithm>

#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

// Mouse and fingers are the first player's (Input::points). In the moments of anybody else nobody touches them.
bool is_first(Call& call) { return call.engine().input.points(call.engine().world.party.now()); }
const Pointers& pointers(Call& call) {
    static const Pointers untouched;
    return is_first(call) ? call.engine().input.pointers : untouched;
}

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

// NovaTouch_Place(button, [use]), for the game's own scripts: where a button of the touch screen lies in pixels of the game's picture, as an array of x, y,
// width and height. Nothing while they are away, and for L and R where they have no use. The numbers are those of TouchControls::Control. With a use
// (TouchControls::Use) it is the place in such a picture, whatever is open now. NovaTouch_Seen(button, [use]) is where the last picture had it: the stick is wherever the thumb is.
// With a use it is what one sees of it in such a picture while no finger is on it. The ring of the stick is smaller than its place.
bool is_button(Call& call) {
    const int button = call.whole(0);
    return call.engine().input.touch.shown() && button >= 0 && button < TouchControls::kControls;
}
Value give_place(Call& call, const TouchControls::Shape& shape) {
    const TouchControls::Part game = call.engine().input.touch.game();
    const double place[] = {static_cast<double>(shape.x) - game.x, static_cast<double>(shape.y) - game.y, shape.width, shape.height};
    Ref<Array> array = call.memory().make_array();
    array->values.assign(std::begin(place), std::end(place));
    return array;
}
Value touch_place(Call& call) {
    if (!is_button(call)) return {};
    const TouchControls& touch = call.engine().input.touch;
    const TouchControls::Control button = static_cast<TouchControls::Control>(call.whole(0));
    if (call.count() == 1 || call[1].is_undefined()) return touch.has(button) ? give_place(call, touch.shape(button)) : Value();
    const TouchControls::Use use = static_cast<TouchControls::Use>(std::clamp<int>(call.whole(1), TouchControls::kPage, TouchControls::kShow));
    return touch.has(button, use) ? give_place(call, touch.shape(button, use)) : Value();
}
Value touch_seen(Call& call) {
    if (!is_button(call)) return {};
    const TouchControls& touch = call.engine().input.touch;
    const TouchControls::Control button = static_cast<TouchControls::Control>(call.whole(0));
    if (call.count() == 1 || call[1].is_undefined()) return give_place(call, touch.seen(button));
    const TouchControls::Use use = static_cast<TouchControls::Use>(std::clamp<int>(call.whole(1), TouchControls::kPage, TouchControls::kShow));
    return touch.has(button, use) ? give_place(call, touch.at_rest(button, use)) : Value();
}

// NovaTouch_SetUse(use): whether this picture is a page, 0, shows a message, 1, the game is played, 2, or a page shows how that looks, 3 (TouchControls::Use).
// It is asked for again in each picture, and who says nothing has a page. NovaTouch_Place answers for that from then on.
Value touch_set_use(Call& call) {
    const int use = call.whole(0);
    if (use >= TouchControls::kPage && use <= TouchControls::kShow) call.engine().input.touch.set_use(static_cast<TouchControls::Use>(use));
    return {};
}

// NovaTouch_Choose(stick, size, clear): how the player wants them, see TouchControls::Choice. NovaTouch_Size(): how large that is, also while nobody has chosen it.
Value touch_choose(Call& call) {
    const float size = static_cast<float>(call.real(1));
    call.engine().input.touch.choose({call.yes(0), size > 0 ? std::clamp(size, 0.5f, 2.0f) : 0, std::clamp(static_cast<float>(call.real(2)), 0.0f, 1.0f)});
    return {};
}
Value touch_size(Call& call) { return static_cast<double>(call.engine().input.touch.size()); }

// NovaTouch_SetAside(button): the game has no use for it in this picture, so it fades away and its place is free. It comes back by itself
// when a picture is drawn without that.
Value touch_set_aside(Call& call) {
    const int button = call.whole(0);
    if (button >= 0 && button < TouchControls::kControls) call.engine().input.touch.set_aside(static_cast<TouchControls::Control>(button));
    return {};
}

// NovaTouch_IsAway(button): whether somebody has said that in this picture, so that something else may lie there.
Value touch_is_away(Call& call) {
    const int button = call.whole(0);
    return button >= 0 && button < TouchControls::kControls && call.engine().input.touch.is_away(static_cast<TouchControls::Control>(button));
}

// NovaTouch_SetFaint(button): somebody who has to be seen is behind it in this picture, so one sees through it. It works as always.
Value touch_set_faint(Call& call) {
    const int button = call.whole(0);
    if (button >= 0 && button < TouchControls::kControls) call.engine().input.touch.set_faint(static_cast<TouchControls::Control>(button));
    return {};
}

// NovaTouch_UseShoulders(on): whether the game itself has a use for L and R, until this is said again. Without one they are only there on pages, and PAUSE and BAG lie in
// their corners.
Value touch_use_shoulders(Call& call) {
    call.engine().input.touch.use_shoulders(call.yes(0));
    return {};
}

// NovaTouch_SetThing(button, surface): in this picture all of the surface lies on that one of the round buttons, instead of its letter. NovaTouch_LightUp(button) says that
// something new is there, with a light around it.
Value touch_set_thing(Call& call) {
    const int button = call.whole(0), surface = call.whole(1);
    if (button >= 0 && button <= TouchControls::kY && call.engine().drawing.graphics.is_surface(surface)) {
        call.engine().input.touch.set_thing(static_cast<TouchControls::Control>(button), surface);
    }
    return {};
}
Value touch_light_up(Call& call) {
    const int button = call.whole(0);
    if (button >= 0 && button <= TouchControls::kY) call.engine().input.touch.light_up(static_cast<TouchControls::Control>(button));
    return {};
}

// NovaTouch_SetSign(button, x, y, width, height): in this picture something there says what that button does at the moment, in pixels of the game's picture. A
// finger that comes down on it holds the button until it leaves. NovaTouch_IsOnSign() says whether there is such a finger.
Value touch_set_sign(Call& call) {
    TouchControls& touch = call.engine().input.touch;
    const int button = call.whole(0);
    if (button < 0 || button >= TouchControls::kPad) return {};
    const TouchControls::Part game = touch.game();
    const auto length = [&](int number) { return static_cast<float>(call.real(number)); };
    touch.set_sign(static_cast<TouchControls::Control>(button), {length(1) + static_cast<float>(game.x), length(2) + static_cast<float>(game.y), length(3), length(4)});
    return {};
}
Value touch_is_on_sign(Call& call) { return call.engine().input.touch.is_on_sign(); }

// NovaTouch_Part(): the part of the window that belongs to the game's own picture, as such an array. It is smaller than what scripts draw on now while the
// place of the title goes on behind the buttons. NovaTouch_Fill(on) says in a step whether that is so. NovaVista_Close ends it, too.
Value touch_part(Call& call) {
    const TouchControls& touch = call.engine().input.touch;
    const Window& window = call.engine().window;
    const TouchControls::Part now = touch.game(), part = touch.shown() ? touch.part() : TouchControls::Part{now.x, now.y, window.width(), window.height()};
    Ref<Array> array = call.memory().make_array();
    for (const int number : {part.x - now.x, part.y - now.y, part.width, part.height}) array->values.emplace_back(number);
    return array;
}
Value touch_fill(Call& call) {
    call.engine().input.fill(call.yes(0), call.engine().window);
    return {};
}

// NovaMouse_Clicks(): whether the last thing that somebody has pressed was a button of the mouse.
Value mouse_clicks(Call& call) { return call.engine().input.clicks(); }

// NovaTouch_Tapped(): whether a finger has come in this step that lies on no button, or a click, wherever it is on the screen.
Value touch_tapped(Call& call) { return is_first(call) && call.engine().input.tapped_beside_buttons(); }

// NovaTouch_Finger(): how high something has to be for a finger, in pixels of the game's picture (TouchControls::finger). 0 while the buttons are away,
// because then nobody plays with fingers.
Value touch_finger(Call& call) {
    const TouchControls& touch = call.engine().input.touch;
    return touch.shown() ? static_cast<double>(touch.finger()) : 0;
}

// NovaTap_Take(x, y, width, height), for pages while they are drawn: whether such a finger or a click has come to this part of the game's
// picture since the picture before, in pixels. How far from the left edge it is, 0 to 1, or -1. Only the first one who asks gets it.
Value tap_take(Call& call) {
    if (!is_first(call)) return -1;
    return call.engine().input.pointers.take_tap(call.real(0), call.real(1), call.real(2), call.real(3));
}

// NovaTap_Catch(x, y, width, height), for something there that a finger can also pull: which pointer it is that has come, or -1. device_mouse_y_to_gui()
// says where that goes. If it stays where it came down, NovaTap_Give(x, y) lets others take the tap in this picture after all.
Value tap_catch(Call& call) {
    if (!is_first(call)) return -1;
    return call.engine().input.pointers.catch_tap(call.real(0), call.real(1), call.real(2), call.real(3));
}
Value tap_give(Call& call) {
    if (is_first(call)) call.engine().input.pointers.give_tap(call.real(0), call.real(1));
    return {};
}

// NovaTap_Picture(): the number of the picture that is drawn now, or comes next. A page that was in the one before is still there, however late this one comes.
Value tap_picture(Call& call) { return static_cast<double>(call.engine().input.pointers.picture()); }

// NovaLook_Take(): how far the mouse has gone since the step before, to the right and down. For as long as somebody asks in every step it is caught in
// the window (MouseLook).
Value look_take(Call& call) {
    const MouseLook::Way way = call.engine().input.look.take();
    Ref<Array> array = call.memory().make_array();
    array->values = {way.x, way.y};
    return array;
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
    {"NovaTouch_Place", 1, 2, touch_place},
    {"NovaTouch_Seen", 1, 2, touch_seen},
    {"NovaTouch_SetUse", 1, 1, touch_set_use},
    {"NovaTouch_Choose", 3, 3, touch_choose},
    {"NovaTouch_Size", 0, 0, touch_size},
    {"NovaTouch_SetAside", 1, 1, touch_set_aside},
    {"NovaTouch_IsAway", 1, 1, touch_is_away},
    {"NovaTouch_SetFaint", 1, 1, touch_set_faint},
    {"NovaTouch_UseShoulders", 1, 1, touch_use_shoulders},
    {"NovaTouch_SetThing", 2, 2, touch_set_thing},
    {"NovaTouch_LightUp", 1, 1, touch_light_up},
    {"NovaTouch_SetSign", 5, 5, touch_set_sign},
    {"NovaTouch_IsOnSign", 0, 0, touch_is_on_sign},
    {"NovaTouch_Part", 0, 0, touch_part},
    {"NovaTouch_Fill", 1, 1, touch_fill},
    {"NovaMouse_Clicks", 0, 0, mouse_clicks},
    {"NovaTouch_Tapped", 0, 0, touch_tapped},
    {"NovaTouch_Finger", 0, 0, touch_finger},
    {"NovaLook_Take", 0, 0, look_take},
    {"NovaTap_Take", 4, 4, tap_take},
    {"NovaTap_Catch", 4, 4, tap_catch},
    {"NovaTap_Give", 2, 2, tap_give},
    {"NovaTap_Picture", 0, 0, tap_picture},
};

const Variable pointer_variables[] = {{"mouse_button", read_mouse_button, nullptr}};

}  // namespace

void add_pointer_functions(Scripts& scripts) {
    scripts.add(pointer_functions);
    scripts.add(pointer_variables);
}

}  // namespace beyond
