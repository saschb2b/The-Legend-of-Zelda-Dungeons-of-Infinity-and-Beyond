// The version of the program, and bringing it up to date.
#include "library/program.h"

#include "library/engine.h"
#include "library/library.h"
#include "script/struct.h"

namespace beyond {

namespace {

Value beyond_version(Call& call) { return call.engine().about.version; }

Value beyond_update(Call& call) {
    const std::string action(call.text(0));
    if (action != "check" && action != "install" && action != "restart" && action != "cancel") return call.fail("there is no \"%s\"", action.c_str());
    call.engine().about.asked.push_back(action);
    return {};
}

Value beyond_update_state(Call& call) {
    const AboutProgram& about = call.engine().about;
    const Ref<Struct> state = call.memory().make_struct();
    state->set("state", about.update.state);
    state->set("message", about.update.message);
    state->set("percent", about.update.percent);
    state->set("installed", about.version);
    state->set("available", about.update.available);
    state->set("notes", about.update.notes);
    return state;
}

const Function program_functions[] = {
    {"beyond_version", 0, 0, beyond_version},
    {"beyond_update", 1, 1, beyond_update},
    {"beyond_update_state", 0, 0, beyond_update_state},
};

}  // namespace

void add_program_functions(Scripts& scripts) { scripts.add(program_functions); }

}  // namespace beyond
