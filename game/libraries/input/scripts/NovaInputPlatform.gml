// The same desktop controls on all our systems. SDL and the engine look after the
// physical device, the browser, the on-screen buttons and the other players.
#macro os_type os_windows
#macro os_windows 0
#macro os_macosx 1
#macro os_ios 3
#macro os_android 4
#macro os_linux 6
#macro os_ps3 9
#macro os_ps4 11
#macro os_xboxone 12
#macro os_tvos 20
#macro os_switch 21
#macro os_ps5 22
#macro os_xboxseriesxs 23
#macro os_operagx 24
#macro os_browser browser_not_a_browser
#macro browser_not_a_browser -1
#macro browser_firefox 1
#macro GM_build_type "package"

// The native desktop path cannot reach the optional extensions. Stop if that ever changes.
function NovaInput_NoExtension() {
    show_error("Input asked for a platform extension with " + string(argument_count) + " arguments", true);
    return {};
}

#macro kbv_type_default 0
#macro kbv_type_numbers 1
#macro kbv_type_email 2
#macro kbv_returnkey_default 0
#macro kbv_autocapitalize_none 0
#macro kbv_autocapitalize_words 1
#macro kbv_autocapitalize_sentences 2
#macro kbv_autocapitalize_characters 3
#macro switch_controller_axis_x 0
#macro switch_controller_axis_y 1
#macro switch_controller_axis_z 2
#macro switch_controller_motor_single 0
#macro switch_controller_motor_left 1
#macro switch_controller_motor_right 2
#macro ps5_gamepad_vibration_mode_compatible 0
#macro ps5_gamepad_trigger_effect_state_off 0
#macro ps5_gamepad_trigger_effect_state_feedback_standby 1
#macro ps5_gamepad_trigger_effect_state_feedback_active 2
#macro ps5_gamepad_trigger_effect_state_weapon_standby 3
#macro ps5_gamepad_trigger_effect_state_weapon_pulling 4
#macro ps5_gamepad_trigger_effect_state_weapon_fired 5
#macro ps5_gamepad_trigger_effect_state_vibration_standby 6
#macro ps5_gamepad_trigger_effect_state_vibration_active 7
#macro ps5_gamepad_trigger_effect_state_intercepted 8

// No Steamworks extension is loaded.
#macro steam_floating_gamepad_text_input_mode_email 0
#macro steam_floating_gamepad_text_input_mode_numeric 0
#macro steam_floating_gamepad_text_input_mode_single_line 0
#macro steam_input_led_flag_restore_user_default 0
#macro steam_input_led_flag_set_color 0
#macro steam_input_sce_pad_trigger_effect_mode_feedback 0
#macro steam_input_sce_pad_trigger_effect_mode_off 0
#macro steam_input_sce_pad_trigger_effect_mode_vibration 0
#macro steam_input_sce_pad_trigger_effect_mode_weapon 0
#macro steam_input_sce_pad_trigger_effect_trigger_mask_l2 0
#macro steam_input_sce_pad_trigger_effect_trigger_mask_r2 0
#macro steam_input_type_mobile_touch 0
#macro steam_input_type_ps3_controller 0
#macro steam_input_type_ps4_controller 0
#macro steam_input_type_ps5_controller 0
#macro steam_input_type_steam_controller 0
#macro steam_input_type_steam_deck_controller 0
#macro steam_input_type_switch_joycon_pair 0
#macro steam_input_type_switch_joycon_single 0
#macro steam_input_type_switch_pro_controller 0
#macro steam_input_type_xbox_360_controller 0
#macro steam_input_type_xbox_one_controller 0

#macro debug_get_callstack NovaInput_NoExtension
#macro device_mouse_raw_x NovaInput_NoExtension
#macro device_mouse_raw_y NovaInput_NoExtension
#macro exception_unhandled_handler NovaInput_NoExtension
#macro gamepad_test_mapping NovaInput_NoExtension
#macro ps4_gamepad_reset_color NovaInput_NoExtension
#macro ps5_gamepad_get_trigger_effect_state NovaInput_NoExtension
#macro ps5_gamepad_reset_color NovaInput_NoExtension
#macro ps5_gamepad_set_vibration_mode NovaInput_NoExtension
#macro steam_dismiss_floating_gamepad_text_input NovaInput_NoExtension
#macro steam_get_app_id NovaInput_NoExtension
#macro steam_input_get_connected_controllers NovaInput_NoExtension
#macro steam_input_get_controller_for_gamepad_index NovaInput_NoExtension
#macro steam_input_get_gamepad_index_for_controller NovaInput_NoExtension
#macro steam_input_get_input_type_for_handle NovaInput_NoExtension
#macro steam_input_get_motion_data NovaInput_NoExtension
#macro steam_input_init NovaInput_NoExtension
#macro steam_input_run_frame NovaInput_NoExtension
#macro steam_input_set_dualsense_trigger_effect NovaInput_NoExtension
#macro steam_input_set_led_color NovaInput_NoExtension
#macro steam_is_overlay_activated NovaInput_NoExtension
#macro steam_show_floating_gamepad_text_input NovaInput_NoExtension
#macro steam_utils_is_steam_running_on_steam_deck NovaInput_NoExtension
#macro switch_controller_vibrate_hd NovaInput_NoExtension
