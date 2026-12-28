// Where the player wants the buttons of a touch screen, and the editor for that, for the page Options > Controls > Layout (NovaTouchPage.gml).
#include <algorithm>
#include <iterator>

#include "library/engine.h"
#include "library/library.h"
#include "script/array.h"
#include "script/struct.h"

namespace beyond {

namespace {

TouchControls& touch(Call& call) { return call.engine().input.touch; }
TouchEditor& editor(Call& call) { return call.engine().input.editor; }

// Four numbers of a script, in pixels of the game's picture, and as such an array.
TouchControls::Shape read_place(Call& call, int first = 0) {
    const TouchControls::Part game = touch(call).game();
    const auto number = [&](int place) { return static_cast<float>(call.real(first + place)); };
    return {number(0) + static_cast<float>(game.x), number(1) + static_cast<float>(game.y), number(2), number(3), false};
}
Value give_place(Call& call, const TouchControls::Shape& shape) {
    const TouchControls::Part game = touch(call).game();
    const double place[] = {static_cast<double>(shape.x) - game.x, static_cast<double>(shape.y) - game.y, shape.width, shape.height};
    Ref<Array> array = call.memory().make_array();
    array->values.assign(std::begin(place), std::end(place));
    return array;
}

// NovaTouch_SetLayout(upright, text) and NovaTouch_Layout(upright): how they lie in the game in a window that is higher than wide, or in the other one, as options.ini
// has it (system/touch_layout.h). Nothing stands for the usual places.
Value set_layout(Call& call) {
    touch(call).put(call.yes(0), TouchLayout::read(call.text(1).view()));
    return {};
}
Value give_layout(Call& call) { return touch(call).layout(call.yes(0)).text(); }

// NovaTouch_IsMoved([button]): whether some of them lie somewhere else than always in the window as it is now, or whether this one has been put there by itself.
Value is_moved(Call& call) {
    const TouchControls& now = touch(call);
    if (call.count() == 0) return now.is_own() || now.is_swapped();
    const int button = call.whole(0);
    return now.is_own() && button >= 0 && button < TouchControls::kControls && now.layout(now.upright()).places[button].is_own;
}

// --- The editor ------------------------------------------------------------------------------------------------------

// NovaTouchEdit_Start(), NovaTouchEdit_Try() and NovaTouchEdit_Stop(): from then on fingers move the buttons and press none of them, or press them as in the game, or
// everything is as always.
Value edit_start(Call& call) {
    editor(call).start();
    return {};
}
Value edit_try(Call& call) {
    editor(call).try_out();
    return {};
}
Value edit_stop(Call& call) {
    editor(call).stop();
    return {};
}

// NovaTouchEdit_FindRoom(x, y, width, height, apart, [x, y, width, height]): the nearest place to that one in the game's picture where a panel lies on no button, nor on
// the handle, nor on what the last four are about, nor comes nearer than `apart`. Nothing if there is none.
Value edit_find_room(Call& call) {
    TouchControls::Shape place = read_place(call);
    const TouchControls::Shape other = call.count() >= 9 ? read_place(call, 5) : TouchControls::Shape{};
    if (!touch(call).shown() || !editor(call).find_room(place, touch(call).game(), static_cast<float>(call.real(4)), other)) return {};
    return give_place(call, place);
}

// NovaTouchEdit_KeepClear(x, y, width, height), in each picture: something for fingers lies there.
Value edit_keep_clear(Call& call) {
    editor(call).keep_clear(read_place(call));
    return {};
}

Value edit_undo(Call& call) {
    editor(call).undo();
    return {};
}
Value edit_swap(Call& call) {
    editor(call).swap_sides();
    return {};
}
Value edit_reset(Call& call) {
    editor(call).reset();
    return {};
}

// NovaTouchEdit_State(): what is picked, as an array of NovaTouch, how large that is in percent, whether a finger is about to change it, and whether there is something to
// take back.
Value edit_state(Call& call) {
    const TouchEditor& edit = editor(call);
    Ref<Array> picked = call.memory().make_array();
    for (int i = 0; i < TouchControls::kControls; i++) {
        if (edit.picked() >> i & 1) picked->values.emplace_back(i);
    }
    const Ref<Struct> state = call.memory().make_struct();
    state->set("picked", picked);
    state->set("size", edit.size());
    state->set("busy", edit.is_busy());
    state->set("carried", edit.is_carried());
    state->set("can_undo", edit.can_undo());
    return state;
}

const Function touch_layout_functions[] = {
    {"NovaTouch_SetLayout", 2, 2, set_layout},
    {"NovaTouch_Layout", 1, 1, give_layout},
    {"NovaTouch_IsMoved", 0, 1, is_moved},
    {"NovaTouchEdit_Start", 0, 0, edit_start},
    {"NovaTouchEdit_Try", 0, 0, edit_try},
    {"NovaTouchEdit_Stop", 0, 0, edit_stop},
    {"NovaTouchEdit_FindRoom", 5, 9, edit_find_room},
    {"NovaTouchEdit_KeepClear", 4, 4, edit_keep_clear},
    {"NovaTouchEdit_Undo", 0, 0, edit_undo},
    {"NovaTouchEdit_SwapSides", 0, 0, edit_swap},
    {"NovaTouchEdit_Reset", 0, 0, edit_reset},
    {"NovaTouchEdit_State", 0, 0, edit_state},
};

}  // namespace

void add_touch_layout_functions(Scripts& scripts) { scripts.add(touch_layout_functions); }

}  // namespace beyond
