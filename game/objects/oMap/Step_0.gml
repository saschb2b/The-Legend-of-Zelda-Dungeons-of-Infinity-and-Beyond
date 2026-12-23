Link_PauseHitFlashingTimer();

if(Open){
	Alpha += AlphaSpeed;
	if(Alpha >= 1){
		Alpha = 1;
		Open = false;
	}
	exit;
}

LinkAlpha = (LinkAlpha + 3) mod 360;

if(!Open && !Close && (input_check_pressed(NovaVerb_Back) || input_check_pressed("menu_access") || keyboard_check_pressed(vk_escape))){
	Close = true;
	input_clear_momentary(true);
}
