// Controllers: GameMaker's gamepad_*, and what a page is asked to do by them. The numbers of slots, buttons and axes are in system/controllers.h.
#include <algorithm>

#include "library/engine.h"
#include "library/library.h"
#include "system/steam_library.h"

namespace beyond {

namespace {

Controllers& controllers(Call& call) { return call.engine().input.controllers; }
// Several people may play (system/seats.h). Every script feels only what the one whose moment it is presses. The game's input library lets go of a
// controller that is not connected any more, so all of them are there for everybody.
int player(Call& call) { return call.engine().world.party.now(); }
bool feels(Call& call) { return call.engine().input.feels(player(call), call.whole(0)); }
int in_hand(Call& call) { return call.engine().input.controller_in_hand(player(call)); }

Value gamepad_get_device_count(Call&) { return Controllers::kSlots; }
Value gamepad_is_connected(Call& call) { return controllers(call).connected(call.whole(0)) ? 1 : 0; }
Value gamepad_get_description(Call& call) { return controllers(call).name(call.whole(0)); }
// The game's input library knows some controllers by their ids and would read their buttons by the numbers they have in GameMaker's program for
// Windows, or not at all. SDL has put them in order already, so a script does not learn the ids.
Value gamepad_get_guid(Call&) { return "none"; }
Value gamepad_get_mapping(Call& call) { return controllers(call).mapping(call.whole(0)); }
Value gamepad_button_count(Call& call) { return controllers(call).button_count(call.whole(0)); }
Value gamepad_axis_count(Call& call) { return controllers(call).axis_count(call.whole(0)); }
Value gamepad_hat_count(Call& call) { return controllers(call).hat_count(call.whole(0)); }

Value gamepad_button_check(Call& call) { return feels(call) && controllers(call).down(call.whole(0), call.whole(1)) ? 1 : 0; }
Value gamepad_button_check_pressed(Call& call) { return feels(call) && controllers(call).pressed(call.whole(0), call.whole(1)) ? 1 : 0; }
Value gamepad_button_check_released(Call& call) { return feels(call) && controllers(call).released(call.whole(0), call.whole(1)) ? 1 : 0; }
Value gamepad_axis_value(Call& call) { return feels(call) ? controllers(call).axis(call.whole(0), call.whole(1)) : 0; }
Value gamepad_hat_value(Call& call) { return feels(call) ? controllers(call).hat(call.whole(0), call.whole(1)) : 0; }

Value gamepad_get_axis_deadzone(Call& call) { return controllers(call).dead_zone(call.whole(0)); }
Value gamepad_set_axis_deadzone(Call& call) {
    controllers(call).set_dead_zone(call.whole(0), call.real(1));
    return {};
}

Value gamepad_set_vibration(Call& call) {
    controllers(call).rumble(call.whole(0), call.real(1), call.real(2));
    return {};
}

// Of a PlayStation's controller. All others have none
Value gamepad_set_color(Call& call) {
    const int colour = call.whole(1);
    controllers(call).shine(call.whole(0), colour & 255, (colour >> 8) & 255, (colour >> 16) & 255);
    return {};
}

// SDL says by itself when a controller comes and which button is which.
Value do_nothing(Call&) { return {}; }

// NovaPad_Expected(), for the game's own scripts: whether prompts show a controller's buttons. The game's input library begins with the keyboard and
// may still believe in it.
Value pad_expected(Call& call) { return call.engine().input.shows_controller(player(call)); }

// For the prompts and the picture of the controller in the player's hands. NovaPad_Kind() is its ControllerKind (system/controller_kinds.h), and
// NovaPad_Place(BUTTON) says for gp_face1 to gp_face4 where that button lies: 0 below, 1 right, 2 left, 3 above.
Value pad_kind(Call& call) { return static_cast<int>(controllers(call).kind(call.count() ? call.whole(0) : in_hand(call))); }
Value pad_place(Call& call) { return controllers(call).place(in_hand(call), call.whole(0)); }

// NovaPad_Has(BUTTON): whether there is such a button on it at all.
Value pad_has(Call& call) { return controllers(call).has(in_hand(call), call.whole(0)); }

// NovaPad_Lost(): the number of the loss if the controller in the player's hands has gone and they have used nothing else since, or 0. The other
// functions still answer for that one. Nobody waits for the controller of somebody else (NovaPartyPads.gml).
Value pad_lost(Call& call) { return player(call) > 0 || call.engine().input.plays_apart() ? 0 : call.engine().input.lost_controller(); }

// NovaAnything_Pressed(): whether the player has pressed anything at all in this step, on whatever device, or put a finger somewhere. The keys and
// buttons of the system do not count, nor does a stick (Input::anything_pressed).
Value anything_pressed(Call& call) { return call.engine().input.anything_pressed(player(call)); }

// NovaPad_Locked(): 1 if there is a Steam Controller here that this program may not read, 2 if the system has made a gamepad of it that sleeps, else 0.
// All of its buttons always get to a game that Steam has started: NovaSteam_There() says whether there is a Steam, and NovaSteam_Add() asks it to take
// this program into its list.
Value pad_locked(Call& call) { return static_cast<int>(controllers(call).locked()); }
Value steam_there(Call&) { return has_steam(); }
Value steam_add(Call&) { return add_to_steam(); }

// NovaPad_Choose(FAMILY, BY_PLACE): what the player says in the options, a ControllerFamily, and whether the buttons go by their places.
Value pad_choose(Call& call) {
    const int family = std::clamp(call.whole(0), 0, static_cast<int>(ControllerFamily::kSteam));
    controllers(call).choose(static_cast<ControllerFamily>(family), call.yes(1));
    return {};
}

// NovaPad_Former(): a Controllers::Former, for what a player has changed before the buttons went by their letters.
Value pad_former(Call& call) { return static_cast<int>(controllers(call).former()); }

// NovaWay_To(X, Y, NEW_X, NEW_Y, BUTTON, GRID): a PageWay::Thumb of this step, and the answer is a PageWay::To. The pages call NovaWay() in NovaWay.gml.
// Two who play together may have a page open each, and every page listens to the thumb of its own. The game may stand still below a question, so those steps
// count as well.
Value way_to(Call& call) {
    Engine& engine = call.engine();
    const PageWay::Thumb thumb{call.real(0), call.real(1), call.yes(2), call.yes(3), call.yes(4)};
    PageWay& way = engine.ways[static_cast<size_t>(player(call))];
    return static_cast<int>(way.ask(engine.world.steps_taken + engine.passage.stood(), thumb, call.yes(5)));
}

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
    {"gamepad_set_color", 2, 2, gamepad_set_color},
    {"gamepad_enumerate", 0, 0, do_nothing},
    {"gamepad_remove_mapping", 1, 1, do_nothing},
    {"NovaPad_Expected", 0, 0, pad_expected},
    {"NovaPad_Kind", 0, 1, pad_kind},
    {"NovaPad_Place", 1, 1, pad_place},
    {"NovaPad_Has", 1, 1, pad_has},
    {"NovaPad_Lost", 0, 0, pad_lost},
    {"NovaAnything_Pressed", 0, 0, anything_pressed},
    {"NovaPad_Locked", 0, 0, pad_locked},
    {"NovaSteam_There", 0, 0, steam_there},
    {"NovaSteam_Add", 0, 0, steam_add},
    {"NovaPad_Choose", 2, 2, pad_choose},
    {"NovaPad_Former", 0, 0, pad_former},
    {"NovaWay_To", 6, 6, way_to},
};

}  // namespace

void add_controller_functions(Scripts& scripts) { scripts.add(controller_functions); }

}  // namespace beyond
