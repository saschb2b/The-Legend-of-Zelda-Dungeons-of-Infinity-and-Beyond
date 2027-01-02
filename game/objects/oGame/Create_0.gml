NovaTrail_Begin();
global.Paused = false;

global.MenuInst = noone;

global.DisableMenus = false;

global.LinkDead = false;

global.FinalBoss = false;

global.GameBeaten = false;

global.Swordless = false;

global.ShopkeeperJustin = false;

if(DEBUG){

	global.TestGame = false;

	global.Swordless = false;

	Restart = false;
	global.Clip = false;
	global.ShowUsedSpaces = false;
	global.ShowLinkMask = false;
	global.DeactivateObjs = true;

	//if(!instance_exists(oProbStats)) instance_create_layer(0, 0, "System", oProbStats);
	//if(!instance_exists(oNonDuplicatableList)) instance_create_layer(0, 0, "System", oNonDuplicatableList);
	//if(!instance_exists(oTreasureLimiter)) instance_create_layer(0, 0, "System", oTreasureLimiter);
	//alarm[0] = 60;
}

User_UpdateMusicSFX();

Time_PlayingStart();
NovaHours_Begin(undefined); //one that goes on brings its own weather (User_LoadGame)

Time_PauseStart();

var _Continues = global.Continue; //Link takes it back as soon as he is there
NovaStream_Start(!_Continues);

if(NovaStairs_Goes()){
	NovaStairs_GoOn(); //to the beginning of the floor on which the program ended
}else if(global.Continue){
	global.SaveLevel = true;
	User_LoadGame();
	Dungeon_InitSaveLevel(global.ContinueLevel);
	oRender.FadeIn();
}else{
	NovaRandom_StartRun();
	if(DEBUG){
		Dungeon_InitLevel(DungeonLevel.Aghanim2);
	}else{
		Dungeon_InitLevel(DungeonLevel.Start);
	}
}

if(!DEBUG && !_Continues) User_DelSaveData(); //a new run takes the place of the saved one, which stays otherwise until the next Save Tent or its end



Time_PauseEnd();

//The side panels start open where they fit beside the picture or below it. The first picture knows (NovaSides_Follow)
oRender.Sides.form = undefined;
