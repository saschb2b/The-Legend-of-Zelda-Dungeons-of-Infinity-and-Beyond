// The keyboard: GameMaker's keyboard_*. The numbers of the keys are in system/keyboard.h.
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

Keyboard& keyboard(Call& call) { return call.engine().input.keyboard; }

Value keyboard_check(Call& call) { return keyboard(call).down(call.whole(0)) ? 1 : 0; }
Value keyboard_check_pressed(Call& call) { return keyboard(call).pressed(call.whole(0)) ? 1 : 0; }
Value keyboard_check_released(Call& call) { return keyboard(call).released(call.whole(0)) ? 1 : 0; }

Value keyboard_key_release(Call& call) {
    keyboard(call).release(call.whole(0));
    return {};
}

// The keyboard on the screen of a phone. The game never reads typed text, but its input library asks for one whenever the
// window loses the focus, as if somebody could type then. GameMaker for Windows has none, and so there is none here.
Value keyboard_virtual_show(Call&) { return {}; }
Value keyboard_virtual_status(Call&) { return 0; }

Value read_key(Call& call) { return keyboard(call).key(); }
Value read_last_character(Call& call) { return keyboard(call).last_character(); }

const Function keyboard_functions[] = {
    {"keyboard_check", 1, 1, keyboard_check},
    {"keyboard_check_pressed", 1, 1, keyboard_check_pressed},
    {"keyboard_check_released", 1, 1, keyboard_check_released},
    {"keyboard_key_release", 1, 1, keyboard_key_release},
    {"keyboard_virtual_show", 4, 4, keyboard_virtual_show},
    {"keyboard_virtual_hide", 0, 0, keyboard_virtual_show},
    {"keyboard_virtual_status", 0, 0, keyboard_virtual_status},
};

const Variable keyboard_variables[] = {
    {"keyboard_key", read_key, nullptr},
    {"keyboard_lastchar", read_last_character, nullptr},
};

}  // namespace

void add_keyboard_functions(Scripts& scripts) {
    scripts.add(keyboard_functions);
    scripts.add(keyboard_variables);
}

}  // namespace beyond
