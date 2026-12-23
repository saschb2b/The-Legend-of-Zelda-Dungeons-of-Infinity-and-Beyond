/// @description Wake 2 sprite
Started = true;
alarm[1] = 60;
oCamera.ShakeAmount = 0.5;
oCamera.alarm[0] = 500;
audio_play_sound(Sound_Quake, 1, true);
