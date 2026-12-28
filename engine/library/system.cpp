// The program and the system around it: time, language, messages to the player, assets by their name.
#include <string>

#include "library/engine.h"
#include "library/library.h"
#include "system/platform.h"

namespace beyond {

namespace {

// --- Time ------------------------------------------------------------------------------------------------------------

int64_t elapsed(Engine& engine) { return engine.shared_time.on() ? engine.shared_time.elapsed() : engine.clock.microseconds(); }
Value get_timer(Call& call) { return elapsed(call.engine()); }
Value read_current_time(Call& call) { return elapsed(call.engine()) / 1000; }
Value read_delta_time(Call& call) { return call.engine().shared_time.on() ? int64_t{16667} : call.engine().clock.step_microseconds(); }

// --- The system ------------------------------------------------------------------------------------------------------

Value os_get_language(Call&) { return system_language(); }
Value os_get_region(Call&) { return system_region(); }
Value environment_get_variable(Call& call) { return environment(std::string(call.text(0))); }

// GameMaker fills this map with facts about Windows and the graphics card. There is nothing to tell here, but the scripts expect a
// map and destroy it.
Value os_get_info(Call& call) { return call.engine().data.maps.add(); }

// The options of the command line are for the program and not for the game.
Value parameter_string(Call&) { return ""; }

// Extensions are parts of a game that only run on one system. This one does without.
Value extension_exists(Call&) { return 0; }

Value clipboard_set_text(Call& call) {
    if (!call.engine().files.guest()) set_clipboard(std::string(call.text(0)));
    return {};
}

// Whether the program was in the background since the step before.
Value os_is_paused(Call& call) { return !call.engine().shared_time.on() && call.engine().input.paused() ? 1 : 0; }

// Everything that is held down now does not count until it is pressed again.
Value io_clear(Call& call) {
    call.engine().input.clear(call.engine().world.party.now());
    return {};
}

// --- Messages --------------------------------------------------------------------------------------------------------

Value show_message(Call& call) {
    call.engine().window.show_message(std::string(call.text(0)));
    return {};
}

Value show_question(Call& call) { return call.engine().window.ask(std::string(call.text(0))) ? 1 : 0; }

// With `true` as second argument the game cannot go on after this error.
Value show_error(Call& call) {
    Engine& engine = call.engine();
    engine.window.show_message(std::string(call.text(0)));
    if (call.yes(1)) engine.world.end();
    return {};
}

// --- Assets ----------------------------------------------------------------------------------------------------------

Value asset_get_index(Call& call) {
    const Text& name = call.text(0);
    if (const Reference* asset = call.engine().assets.find(name)) return Value::reference(asset->thing, asset->number);
    const int function = call.scripts().find_function(name);
    return function >= kFirstScript ? Value::reference(Thing::kScript, function) : Value(-1);
}

Value asset_get_type(Call& call) {
    const Text& name = call.text(0);
    if (const Reference* asset = call.engine().assets.find(name)) return static_cast<int>(asset->thing);
    return call.scripts().find_function(name) >= kFirstScript ? static_cast<int>(Thing::kScript) : -1;
}

const Function system_functions[] = {
    {"get_timer", 0, 0, get_timer},
    {"os_get_language", 0, 0, os_get_language},
    {"os_get_region", 0, 0, os_get_region},
    {"os_get_info", 0, 0, os_get_info},
    {"os_is_paused", 0, 0, os_is_paused},
    {"environment_get_variable", 1, 1, environment_get_variable},
    {"parameter_string", 1, 1, parameter_string},
    {"extension_exists", 1, 1, extension_exists},
    {"clipboard_set_text", 1, 1, clipboard_set_text},
    {"io_clear", 0, 0, io_clear},
    {"show_message", 1, 1, show_message},
    {"show_question", 1, 1, show_question},
    {"show_error", 2, 2, show_error},
    {"asset_get_index", 1, 1, asset_get_index},
    {"asset_get_type", 1, 1, asset_get_type},
};

const Variable system_variables[] = {
    {"current_time", read_current_time, nullptr},
    {"delta_time", read_delta_time, nullptr},
};

}  // namespace

void add_system_functions(Scripts& scripts) {
    scripts.add(system_functions);
    scripts.add(system_variables);
}

}  // namespace beyond
