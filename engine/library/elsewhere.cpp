// Functions that only make sense on other systems or while a game is being made in GameMaker. They do nothing and answer 0.
#include "library/library.h"
#include "script/function.h"
#include "script/scripts.h"

namespace beyond {

namespace {

Value nothing(Call&) { return 0; }

const Function elsewhere_functions[] = {
    // GameMaker's windows for finding errors in a game.
    {"dbg_button", 2, 2, nothing},
    {"dbg_checkbox", 2, 2, nothing},
    {"dbg_same_line", 0, 0, nothing},
    {"dbg_section", 1, 1, nothing},
    {"dbg_text", 1, 1, nothing},
    {"dbg_text_input", 2, 2, nothing},
    {"dbg_view", 6, 6, nothing},
    {"dbg_view_delete", 1, 1, nothing},
    {"is_debug_overlay_open", 0, 0, nothing},
    {"ref_create", 2, 2, nothing},  // names a variable for them

    // PlayStation 5 and Nintendo Switch.
    {"ps5_gamepad_set_trigger_effect_feedback", 4, 4, nothing},
    {"ps5_gamepad_set_trigger_effect_off", 2, 2, nothing},
    {"ps5_gamepad_set_trigger_effect_vibration", 5, 5, nothing},
    {"ps5_gamepad_set_trigger_effect_weapon", 5, 5, nothing},
    {"switch_controller_acceleration", 3, 3, nothing},
    {"switch_controller_angular_velocity", 3, 3, nothing},
};

const Variable elsewhere_variables[] = {
    {"debug_mode", nothing, nullptr},  // whether GameMaker watches the game
};

}  // namespace

void add_elsewhere_functions(Scripts& scripts) {
    scripts.add(elsewhere_functions);
    scripts.add(elsewhere_variables);
}

}  // namespace beyond
