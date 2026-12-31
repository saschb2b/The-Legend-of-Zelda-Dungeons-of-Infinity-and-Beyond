// The list of all functions that scripts can call.
#include "library/library.h"

namespace beyond {

void add_library(Scripts& scripts) {
    add_language_functions(scripts);
    add_number_functions(scripts);
    add_random_functions(scripts);
    add_point_functions(scripts);
    add_colour_functions(scripts);
    add_text_functions(scripts);
    add_said_functions(scripts);
    add_list_functions(scripts);
    add_grid_functions(scripts);
    add_map_functions(scripts);
    add_buffer_functions(scripts);
    add_file_functions(scripts);
    add_quiet_file_functions(scripts);
    add_bookmark_functions(scripts);
    add_ini_functions(scripts);
    add_date_functions(scripts);
    add_instance_functions(scripts);
    add_collision_functions(scripts);
    add_motion_functions(scripts);
    add_object_functions(scripts);
    add_layer_functions(scripts);
    add_path_functions(scripts);
    add_sound_functions(scripts);
    add_controller_functions(scripts);
    add_keyboard_functions(scripts);
    add_pointer_functions(scripts);
    add_touch_layout_functions(scripts);
    add_window_functions(scripts);
    add_system_functions(scripts);
    add_program_functions(scripts);
    add_json_file_functions(scripts);
    add_elsewhere_functions(scripts);
    add_sprite_functions(scripts);
    add_draw_sprite_functions(scripts);
    add_draw_shape_functions(scripts);
    add_draw_text_functions(scripts);
    add_surface_functions(scripts);
    add_graphics_functions(scripts);
    add_layer_effect_functions(scripts);
    add_screen_functions(scripts);
    add_view_functions(scripts);
    add_vista_functions(scripts);
    add_passage_functions(scripts);
    add_overlay_functions(scripts);
    add_journey_functions(scripts);
    add_net_functions(scripts);
    add_open_functions(scripts);
    add_party_functions(scripts);
}

}  // namespace beyond
