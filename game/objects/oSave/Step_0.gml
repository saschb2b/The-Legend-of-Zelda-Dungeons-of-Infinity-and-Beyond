if(Open){
	Alpha += AlphaSpeed;
	if(Alpha >= 1){
		Alpha = 1;
		Open = false;
	}
	exit;
}

if(Close){
	Alpha -= AlphaSpeed;
	if(Alpha <= 0) NovaSaved_GoOn();
	exit;
}

if(QuitTo > 0) exit;

var _Count = array_length(NovaSaved_Answers());
if(SelectorPos >= _Count) SelectorPos = 0; // the friend arrived while Quit was chosen
if(input_check_pressed("up")){
	SelectorPos--;
	if(SelectorPos < 0) SelectorPos = _Count - 1;
	audio_play_sound(Sound_Text, 1, false);
}
if(input_check_pressed("down")){
	SelectorPos++;
	if(SelectorPos >= _Count) SelectorPos = 0;
	audio_play_sound(Sound_Text, 1, false);
}

if(NovaBackPressed()){
	audio_play_sound(Sound_Throw, 1, false);
	NovaSaved_Leave();
	exit;
}

if(NovaConfirmPressed()){

	switch(NovaSaved_OffersAgain() ? SelectorPos - 1 : SelectorPos){

		case -1:
			NovaSaved_TryAgain();
			break;

		case 0:
			audio_play_sound(Sound_TextDone, 1, false);
			NovaSaved_Leave();
			break;

		case 1:
			audio_play_sound(Sound_TextDone, 1, false);
			QuitTo = 1;
			alarm[0] = 15;
			break;

		case 2:
			audio_play_sound(Sound_TextDone, 1, false);
			QuitTo = 2;
			alarm[0] = 15;
			break;

	}
}
