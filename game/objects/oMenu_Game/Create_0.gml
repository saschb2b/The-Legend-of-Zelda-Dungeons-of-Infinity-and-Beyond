if(!NovaParty_PlaysOn()) Time_PauseStart();

NovaPause_Init();

QuitTo = 0;
Quitting = false;
QuitDelay = 30;


depth = -1000;

Alpha = 0;
AlphaSpeed = 0.18;

Open = true;
Close = false;

global.Paused = true;

if(audio_is_playing(oLink.LowHealthSound)) audio_pause_sound(oLink.LowHealthSound);

audio_play_sound(Sound_Pickup, 1, false);

if(!NovaParty_PlaysOn()) Music_Fade(0.25, 6);
