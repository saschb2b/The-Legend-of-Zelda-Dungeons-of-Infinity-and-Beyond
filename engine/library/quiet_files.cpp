// What the game writes while a floor is made (system/quiet_files.h), and without what nobody can make that floor again: the place of its dice, and the
// order in which things are found (world/bodies.h).
#include <string>

#include "library/engine.h"
#include "library/library.h"
#include "library/world.h"
#include "script/array.h"
#include "script/convert.h"

namespace beyond {

namespace {

// NovaQuiet_Write(name, text)
Value write(Call& call) {
    call.engine().quiet_files.write(call.text(0), std::string(call.text(1)));
    return {};
}
// NovaQuiet_Remove(name, [after_players]): with that only when the disk has the players as they were written last
Value remove(Call& call) {
    QuietFiles& files = call.engine().quiet_files;
    if (call.yes(1, false)) files.remove_after_players(call.text(0));
    else files.remove(call.text(0));
    return {};
}
// "" if there is none, or none that is whole
Value read(Call& call) { return call.engine().quiet_files.read(call.text(0)); }
Value wait(Call& call) {
    call.engine().quiet_files.wait();
    return {};
}

Value dice_state(Call& call) {
    Ref<Array> state = call.memory().make_array();
    for (const uint32_t word : call.engine().random.state()) state->values.push_back(static_cast<double>(word));
    return state;
}
// Whether these were all numbers of such a state. Otherwise the dice stay as they are.
Value dice_put_back(Call& call) {
    const Array* const array = call.array(0);
    Random::State state;
    if (!array || array->values.size() != state.size()) return false;
    for (size_t i = 0; i < state.size(); i++) {
        double number = 0;
        if (!to_real(array->values[i], number) || !(number >= 0 && number <= UINT32_MAX)) return false;
        state[i] = static_cast<uint32_t>(number);
    }
    call.engine().random.put_back(state);
    return true;
}

Value bodies_state(Call& call) {
    Ref<Array> state = call.memory().make_array();
    for (const int32_t number : world(call).bodies.told()) state->values.push_back(number);
    return state;
}
// Whether these were all numbers of such a state. Otherwise they are found in the order of a new room.
Value bodies_put_back(Call& call) {
    const Array* const array = call.array(0);
    std::vector<int32_t> state;
    for (size_t i = 0; array && i < array->values.size(); i++) {
        double number = 0;
        if (!to_real(array->values[i], number) || !(number >= INT32_MIN && number <= INT32_MAX)) return false;
        state.push_back(static_cast<int32_t>(number));
    }
    return array && world(call).bodies.put_back(state);
}

const Function quiet_file_functions[] = {
    {"NovaQuiet_Write", 2, 2, write},
    {"NovaQuiet_Remove", 1, 2, remove},
    {"NovaQuiet_Read", 1, 1, read},
    {"NovaQuiet_Wait", 0, 0, wait},
    {"NovaDice_State", 0, 0, dice_state},
    {"NovaDice_PutBack", 1, 1, dice_put_back},
    {"NovaBodies_State", 0, 0, bodies_state},
    {"NovaBodies_PutBack", 1, 1, bodies_put_back},
};

}  // namespace

void add_quiet_file_functions(Scripts& scripts) { scripts.add(quiet_file_functions); }

}  // namespace beyond
