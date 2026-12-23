// Controllers: GameMaker's gamepad_*. The numbers of slots, buttons and axes are in system/controllers.h.
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

Controllers& controllers(Call& call) { return call.engine().input.controllers; }

Value gamepad_get_device_count(Call&) { return Controllers::kSlots; }
Value gamepad_is_connected(Call& call) { return controllers(call).connected(call.whole(0)) ? 1 : 0; }
Value gamepad_get_description(Call& call) { return controllers(call).name(call.whole(0)); }
Value gamepad_get_guid(Call& call) { return controllers(call).guid(call.whole(0)); }
Value gamepad_get_mapping(Call& call) { return controllers(call).mapping(call.whole(0)); }
Value gamepad_button_count(Call& call) { return controllers(call).button_count(call.whole(0)); }
Value gamepad_axis_count(Call& call) { return controllers(call).axis_count(call.whole(0)); }
Value gamepad_hat_count(Call& call) { return controllers(call).hat_count(call.whole(0)); }

Value gamepad_button_check(Call& call) { return controllers(call).down(call.whole(0), call.whole(1)) ? 1 : 0; }
Value gamepad_button_check_pressed(Call& call) { return controllers(call).pressed(call.whole(0), call.whole(1)) ? 1 : 0; }
Value gamepad_button_check_released(Call& call) { return controllers(call).released(call.whole(0), call.whole(1)) ? 1 : 0; }
Value gamepad_axis_value(Call& call) { return controllers(call).axis(call.whole(0), call.whole(1)); }
Value gamepad_hat_value(Call& call) { return controllers(call).hat(call.whole(0), call.whole(1)); }

Value gamepad_get_axis_deadzone(Call& call) { return controllers(call).dead_zone(call.whole(0)); }
Value gamepad_set_axis_deadzone(Call& call) {
    controllers(call).set_dead_zone(call.whole(0), call.real(1));
    return {};
}

Value gamepad_set_vibration(Call& call) {
    controllers(call).rumble(call.whole(0), call.real(1), call.real(2));
    return {};
}

// SDL says by itself when a controller comes and which button is which.
Value do_nothing(Call&) { return {}; }

const Function controller_functions[] = {
    {"gamepad_get_device_count", 0, 0, gamepad_get_device_count},
    {"gamepad_is_connected", 1, 1, gamepad_is_connected},
    {"gamepad_get_description", 1, 1, gamepad_get_description},
    {"gamepad_get_guid", 1, 1, gamepad_get_guid},
    {"gamepad_get_mapping", 1, 1, gamepad_get_mapping},
    {"gamepad_button_count", 1, 1, gamepad_button_count},
    {"gamepad_axis_count", 1, 1, gamepad_axis_count},
    {"gamepad_hat_count", 1, 1, gamepad_hat_count},
    {"gamepad_button_check", 2, 2, gamepad_button_check},
    {"gamepad_button_check_pressed", 2, 2, gamepad_button_check_pressed},
    {"gamepad_button_check_released", 2, 2, gamepad_button_check_released},
    {"gamepad_axis_value", 2, 2, gamepad_axis_value},
    {"gamepad_hat_value", 2, 2, gamepad_hat_value},
    {"gamepad_get_axis_deadzone", 1, 1, gamepad_get_axis_deadzone},
    {"gamepad_set_axis_deadzone", 2, 2, gamepad_set_axis_deadzone},
    {"gamepad_set_vibration", 3, 3, gamepad_set_vibration},
    {"gamepad_enumerate", 0, 0, do_nothing},
    {"gamepad_remove_mapping", 1, 1, do_nothing},
};

}  // namespace

void add_controller_functions(Scripts& scripts) { scripts.add(controller_functions); }

}  // namespace beyond
