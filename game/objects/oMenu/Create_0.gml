//The main menu. What it shows is in the scripts NovaMainMenu, NovaSetup, NovaPlayers, NovaOptions, NovaUpdates and NovaCredits.

ErrorMsgInst = noone;

NovaStream_Clear();
NovaUsers_FindInterrupted();

var _CreateNewFile = !file_exists(USERSFILE);
if(!_CreateNewFile){

	global.Users = NovaUsers_Read();

	if(!is_array(global.Users)){

		ErrorMsgInst = MsgBox(Say("menus.saves_were_broken"),,,,80);

		//somebody may still save it, and the one of an earlier start too
		var _KeptFile = "Users_Unreadable";
		for(var i = 2; file_exists(_KeptFile); i++) _KeptFile = "Users_Unreadable_" + string(i);
		file_copy(USERSFILE, _KeptFile);

		_CreateNewFile = true;

	}

}

if(_CreateNewFile){

	global.Users = array_create(0);

	repeat(global.MaxUsers){
		array_insert(global.Users, array_length(global.Users), new User_Create());
	}

	NovaArchive_Create(USERSFILE);

	var _Buffer = EncodeDataToBuffer(NovaScores_Fresh());
	NovaArchive_Write(USERSFILE, _Buffer, XZIPFILE_ARCADES);
	buffer_delete(_Buffer);

	User_Save();

}

//In a browser it may be known from the beginning that this visit cannot save (system/files.cpp). Whoever plays hears it once, before an adventure begins
if(!global.NovaMenuWasThere && ErrorMsgInst == noone && NovaSave_Trouble() != ""){
	ErrorMsgInst = MsgBox(Say("menus.saved.unwritten") + " " + Say("menus.saved.lost"),,,,80);
	global.NovaFirst = false;
}
global.NovaMenuWasThere = true;

NovaStairs_Read();

global.LinkCharacterIndex = 0;

NovaChallenges_Apply(NovaChallenges_None());
NovaRandom_Reset();

NovaMenu_Init();

depth = -100;

//The very first adventure begins without a menu
if(Page != "first"){
	MenuMusic = audio_play_sound(Music_Fairy_Main, 1, true);
	audio_sound_gain(MenuMusic, 0, 0);
	audio_sound_gain(MenuMusic, 0.5, 350);
}

instance_create_layer(0, 0, "System", oNovaScreen);
