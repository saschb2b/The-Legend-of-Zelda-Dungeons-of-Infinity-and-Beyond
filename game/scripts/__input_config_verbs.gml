// Feather disable all

//The verbs and their first buttons and keys, for the library "Input", which asks for them when the game starts.
//Saved profiles hold these names, and the library refuses a profile that lacks one, see NovaProfile_Update.

function __input_config_verbs()
{
    return {

	    //first the one for two hands (NovaKeys.gml), then the one of the original
	    keyboard:
	    {
	        up:    [NovaKey_At("W"), input_binding_key(vk_up)],
	        down:  [NovaKey_At("S"), input_binding_key(vk_down)],
	        left:  [NovaKey_At("A"), input_binding_key(vk_left)],
	        right: [NovaKey_At("D"), input_binding_key(vk_right)],

	        sword:  [NovaKey_At("J"), input_binding_key(vk_control)],
	        action:  [NovaKey_At("K"), input_binding_key(vk_alt)],
	        item:  [NovaKey_At("L"), NovaKey_Letter("Z")],
			map:     NovaKey_Letter("M"),

			strafe:  input_binding_key(vk_shift),

			inventory: [input_binding_key(vk_enter), NovaKey_Letter("I")],

			menu_access: input_binding_key(vk_escape),

			menu_input: [input_binding_key(vk_enter), input_binding_key(vk_control)],

			hud: beyond_letter_keys() ? [NovaKey_Letter("H"), input_binding_key(vk_tab)] : [input_binding_key(vk_tab), input_binding_key(vk_f1)], //a phone with letters on its keys has neither TAB nor F1

			nova_bag_previous: [NovaKey_At("Q"), input_binding_key(vk_pageup)],
			nova_bag_next: [NovaKey_At("E"), input_binding_key(vk_pagedown)],
			nova_confirm: [NovaKey_At("K"), input_binding_key(vk_control)],
			nova_back: [NovaKey_At("J"), input_binding_key(vk_alt)],
	    },

	     gamepad:
	    {

	        up:    [input_binding_gamepad_axis(gp_axislv, true),  input_binding_gamepad_button(gp_padu)],
	        down:  [input_binding_gamepad_axis(gp_axislv, false), input_binding_gamepad_button(gp_padd)],
	        left:  [input_binding_gamepad_axis(gp_axislh, true),  input_binding_gamepad_button(gp_padl)],
	        right: [input_binding_gamepad_axis(gp_axislh, false), input_binding_gamepad_button(gp_padr)],

	        sword:  input_binding_gamepad_button(gp_face1),
	        action:  input_binding_gamepad_button(gp_face2),
	        item:  input_binding_gamepad_button(gp_face3),
			map:     input_binding_gamepad_button(gp_face4),

			strafe:  input_binding_gamepad_button(gp_shoulderrb),

			inventory: input_binding_gamepad_button(gp_start),

			menu_access: input_binding_gamepad_button(gp_select),

			menu_input: [input_binding_gamepad_button(gp_start), input_binding_gamepad_button(gp_face2)],

			hud: input_binding_gamepad_button(gp_stickr),

			nova_bag_previous: input_binding_gamepad_button(gp_shoulderl),
			nova_bag_next: input_binding_gamepad_button(gp_shoulderr),
			nova_confirm: input_binding_gamepad_button(gp_face2),
			nova_back: input_binding_gamepad_button(gp_face1),
	    }

    };
}
