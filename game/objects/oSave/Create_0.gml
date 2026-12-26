depth = -1000;

Alpha = 0;
AlphaSpeed = 0.18;

Open = true;
Close = false;

audio_play_sound(Sound_Antidote, 1, false);

SelectorPos = 0;

QuitTo = 0;

User_SaveGame();
Time_PauseStart();
NovaPostcard_Keep();
NovaStatus_Keep();
NovaSaved_Init();

with(oLink){
	UpdateState(LinkState.Dialogue);
}
global.Paused = true;
