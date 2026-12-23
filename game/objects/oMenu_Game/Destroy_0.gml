global.MenuInst = noone;
NovaUI_FreeBackdrop();
NovaMenu_FreeLast();
NovaModel_Free();
global.Paused = false;
if(!global.LinkDead){
	with(oLink) UpdateState(LinkState.Standing);
}

if(audio_is_playing(oLink.LowHealthSound)) audio_resume_sound(oLink.LowHealthSound);

Time_PauseEnd();

input_clear_momentary(true); //the press that closed it must not do something in the game as well
