DefeatMusic = noone;

Blackout = false;
BlackoutFade = 0;

EndGraphics = false;
EndGraphicsFade = 1;

AllowExit = false;

Exiting = false;
ExitFade = 0;

MusicID = noone;

alarm[0] = 30;
alarm[1] = 350;

NovaTell_Victory();
User_DelSaveData(); //the run is won, nobody goes on with it
User_SaveStats();
