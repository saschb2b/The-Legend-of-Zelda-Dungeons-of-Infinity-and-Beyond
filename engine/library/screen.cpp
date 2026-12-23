// The way from the room to the display: the application surface, the GUI, and the view that is being drawn. world/picture.h
#include "library/draw.h"
#include "library/library.h"

namespace beyond {

namespace {

// --- The application surface -----------------------------------------------------------------------------------------

Value read_application_surface(Call& call) { return call.engine().picture.application_surface(); }

Value application_surface_draw_enable(Call& call) {
    call.engine().picture.shows_application_surface = call.yes(0);
    return {};
}

Value application_get_position(Call& call) {
    const Rectangle place = call.engine().picture.application_position();
    const Ref<Array> array = call.memory().make_array();
    array->values.assign({place.left, place.top, place.right, place.bottom});
    return array;
}

// --- The GUI ---------------------------------------------------------------------------------------------------------

Value display_set_gui_maximise(Call& call) {
    call.engine().picture.maximise_gui(call.real(0, 1.0), call.real(1, 1.0), call.real(2, 0.0), call.real(3, 0.0));
    return {};
}
Value display_get_gui_width(Call& call) { return call.engine().picture.gui_width(); }
Value display_get_gui_height(Call& call) { return call.engine().picture.gui_height(); }

// --- Views -----------------------------------------------------------------------------------------------------------

Value read_view_current(Call& call) { return call.engine().world.room.current_view; }

const Function screen_functions[] = {
    {"application_surface_draw_enable", 1, 1, application_surface_draw_enable},
    {"application_get_position", 0, 0, application_get_position},
    {"display_set_gui_maximise", 0, 4, display_set_gui_maximise},
    {"display_get_gui_width", 0, 0, display_get_gui_width},
    {"display_get_gui_height", 0, 0, display_get_gui_height},
};

const Variable screen_variables[] = {
    {"application_surface", read_application_surface, nullptr},
    {"view_current", read_view_current, nullptr},
};

}  // namespace

void add_screen_functions(Scripts& scripts) {
    scripts.add(screen_functions);
    scripts.add(screen_variables);
}

}  // namespace beyond
