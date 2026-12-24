//The main menu. What it shows is in the scripts NovaMainMenu, NovaSetup, NovaPlayers, NovaOptions, NovaUpdates and NovaCredits.

ErrorMsgInst = noone;

var _CreateNewFile = false;
if(file_exists(USERSFILE)){

	var Buffer = xzip_read(USERSFILE, XZIPFILE_USERS);
	if(Buffer == -1){

		ErrorMsgInst = MsgBox("The file with your players could not be read. A new one was made.",,,,80);

		_CreateNewFile = true;

	}else{
		var JSONStr = buffer_read(Buffer, buffer_string);
		buffer_delete(Buffer);

		global.Users = json_parse(JSONStr);

		for(var i = 0; i < array_length(global.Users); i++) User_AddMissing(global.Users[i]);

		NovaConvert_Users();
	}

}else{

	_CreateNewFile = true;

}

if(_CreateNewFile){

	global.Users = array_create(0);

	repeat(global.MaxUsers){
		array_insert(global.Users, array_length(global.Users), new User_Create());
	}

	xzip_create(USERSFILE, XZIPFILE_USERS);

	HighScores = array_create(8);
	HighScores[ArcadeGame.Pitfall] = 5000;
	HighScores[ArcadeGame.Zerberk] = 3000;
	HighScores[ArcadeGame.SporkInvaders] = 100;
	var _Buffer = EncodeDataToBuffer(HighScores);
	xzip_write(USERSFILE, _Buffer, XZIPFILE_ARCADES);
	buffer_delete(_Buffer);

	User_Save();

}

global.LinkCharacterIndex = 0;

NovaChallenges_Apply(NovaChallenges_None());

NovaMenu_Init();

depth = -100;

var MenuMusic = audio_play_sound(Music_Fairy_Main, 1, true);
audio_sound_gain(MenuMusic, 0, 0);
audio_sound_gain(MenuMusic, 0.5, 350);

instance_create_layer(0, 0, "System", oNovaScreen);
