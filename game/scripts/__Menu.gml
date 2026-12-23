global.MenuFont = font_add_sprite(sFont_Green, ord(" "), true, 0);
global.MenuFont_Innactive = font_add_sprite(sFont_Grey, ord(" "), true, 0);
global.MenuFont_Innactive2 = font_add_sprite(sFont_Black, ord(" "), true, 0);

function Menu_StartGame(){
	audio_stop_all();
	audio_play_sound(Sound_TextDone, 1, false);
	room_goto(Room_Dungeon);

}

function Menu_ContinueGame(){
	audio_stop_all();
	audio_play_sound(Sound_TextDone, 1, false);
	global.SaveLevel = true;
	global.Continue = true;
	room_goto(Room_Dungeon);

}
