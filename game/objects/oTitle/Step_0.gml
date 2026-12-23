AltTabCheck();

if(AllowStart || DEBUG || global.CanSkipTitle){
	if(NovaConfirmPressed()){
		NovaTitle_Keep();
		if(audio_is_playing(Music)) audio_sound_gain(Music, 0, 350);
		input_clear_momentary(true);
		room_goto_next();
		exit;
	}
}

if(DEBUG){
	if(keyboard_check_pressed(vk_escape)) game_end();
}

if(ShowBG){
	_Contrast -= 0.03;
	if(_Contrast <= 1) _Contrast = 1;
	_Brightness += 0.03;
	if(_Brightness >= 1) _Brightness = 1;

	fx_set_parameter(FX_Contrast, "g_ContrastIntensity", _Contrast);
	fx_set_parameter(FX_Contrast, "g_ContrastBrightness", _Brightness);

	if(_Contrast == 1 && _Brightness == 1){
		ShowBG = false;
		AllowStart = true;
	}
}
