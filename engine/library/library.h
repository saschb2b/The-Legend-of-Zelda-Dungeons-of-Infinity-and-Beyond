// The functions that scripts call. Every file of this folder adds its own to the scripts, before Scripts::load.
//
// script/function.h says how to write one, script/scripts.h how the scripts find them, library/engine.h what they can use.
#pragma once

namespace beyond {

class Scripts;

// Adds everything below. To be called once, before Scripts::load.
void add_library(Scripts& scripts);

// One line for each file, here and in library.cpp.
void add_language_functions(Scripts& scripts);    // kinds of values, arrays, structs, methods, variables by their name
void add_number_functions(Scripts& scripts);      // abs, floor, sin, min, clamp and the like
void add_random_functions(Scripts& scripts);      // random, choose, shuffling
void add_point_functions(Scripts& scripts);       // point_*, lengthdir_*, rectangle_in_*
void add_colour_functions(Scripts& scripts);      // make_color_*, color_get_*
void add_text_functions(Scripts& scripts);        // string_*, md5_*, show_debug_message
void add_said_functions(Scripts& scripts);        // Say and SayAll, the words of the game, and beyond_language, which chooses theirs
void add_list_functions(Scripts& scripts);        // ds_list_*
void add_grid_functions(Scripts& scripts);        // ds_grid_*
void add_map_functions(Scripts& scripts);         // ds_map_*, ds_queue_*, ds_priority_*
void add_buffer_functions(Scripts& scripts);      // buffer_*
void add_file_functions(Scripts& scripts);        // file_*, filename_*, directory_exists
void add_quiet_file_functions(Scripts& scripts);  // NovaQuiet_*, NovaDice_*, for the beginning of a floor
void add_bookmark_functions(Scripts& scripts);   // Suspend, save and retry
void add_ini_functions(Scripts& scripts);         // ini_*
void add_date_functions(Scripts& scripts);        // date_*
void add_instance_functions(Scripts& scripts);    // instance_*
void add_collision_functions(Scripts& scripts);   // place_*, position_*, collision_*, distance_to_*
void add_motion_functions(Scripts& scripts);      // motion_*, move_*, variables like sprite_index and bbox_left
void add_object_functions(Scripts& scripts);      // object_*, room_*, event_*, game_*, time_source_*
void add_layer_functions(Scripts& scripts);       // layer_*, tilemap_*, tile_*, camera_*, view_*
void add_path_functions(Scripts& scripts);        // path_*, animcurve_*
void add_sound_functions(Scripts& scripts);       // audio_*
void add_controller_functions(Scripts& scripts);  // gamepad_*
void add_keyboard_functions(Scripts& scripts);    // keyboard_*
void add_pointer_functions(Scripts& scripts);     // mouse_*, device_mouse_*
void add_touch_layout_functions(Scripts& scripts);  // NovaTouch_Layout, NovaTouchEdit_*
void add_window_functions(Scripts& scripts);      // window_*, display_*
void add_system_functions(Scripts& scripts);      // time, language, messages, asset_get_index
void add_program_functions(Scripts& scripts);     // beyond_*, for updates and what the device says
void add_json_file_functions(Scripts& scripts);   // beyond_expect_json, beyond_read_json
void add_elsewhere_functions(Scripts& scripts);   // what only other systems have
void add_sprite_functions(Scripts& scripts);        // sprite_*
void add_draw_sprite_functions(Scripts& scripts);   // draw_sprite*, draw_self
void add_draw_shape_functions(Scripts& scripts);    // draw_rectangle and the like, colour, alpha, clearing
void add_draw_text_functions(Scripts& scripts);     // draw_text*, string_width and the like, font_*
void add_surface_functions(Scripts& scripts);       // surface_*, draw_surface*
void add_graphics_functions(Scripts& scripts);      // gpu_*, shader_*, texture_*, matrix_*
void add_layer_effect_functions(Scripts& scripts);  // fx_*, layer_set_fx, layer_script_*
void add_screen_functions(Scripts& scripts);        // application_*, display_*_gui*, view_current
void add_view_functions(Scripts& scripts);          // the game's own NovaHD_*, for the HD-2D view
void add_vista_functions(Scripts& scripts);         // NovaVista_*, for the title
void add_passage_functions(Scripts& scripts);       // NovaPassage_*, for the way from there into the game
void add_overlay_functions(Scripts& scripts);       // beyond_*, for what lies over every picture, and the frame rate
void add_journey_functions(Scripts& scripts);       // beyond_bench_*, for the benchmark
void add_open_functions(Scripts& scripts);          // beyond_open_*: the public dungeon
void add_net_functions(Scripts& scripts);           // beyond_net_*: invitations
void add_party_functions(Scripts& scripts);         // beyond_party_*: several heroes

}  // namespace beyond
