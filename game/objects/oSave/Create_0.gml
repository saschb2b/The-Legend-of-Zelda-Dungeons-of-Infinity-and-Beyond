depth = -1000;

Alpha = 0;
AlphaSpeed = 0.18;

Open = true;
Close = false;

audio_play_sound(Sound_Antidote, 1, false);

var i = 0;
MenuText[i++] = "Keep playing"
MenuText[i++] = "Quit to Title"
MenuText[i++] = "Quit to Desktop"

MenuItems = array_length(MenuText);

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
