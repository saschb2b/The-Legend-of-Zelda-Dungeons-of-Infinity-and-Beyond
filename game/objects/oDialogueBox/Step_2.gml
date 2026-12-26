if(IsMenu && NovaAnswer_Declines()){
	global.DB_ExitCode = 0;
	ScriptNext = false;
	Status = DialogueBoxStatus.Close;
	input_clear_momentary(true);
}

if(CameraExists){

	if(oCamera.RoomTransition != NONE || oLink.State == LinkState.AutoMove) exit;

	if(oLink.State != LinkState.Dialogue || !global.Paused){
		with(oLink) UpdateState(LinkState.Dialogue);
		global.Paused = true;
	}

}

if(ScriptNext){

	ScriptNext = false;

	do{

		GotoFlag = false;

		ScriptCode = Script[# 0, ScriptPos];

		switch(ScriptCode){

			case DBScriptCode.Dialogue_YesNo:
			case DBScriptCode.Dialogue_Buy:
			case DBScriptCode.Dialogue_ChessEnd:
			case DBScriptCode.Dialogue_NoSound:
			case DBScriptCode.Dialogue:

				var DialogueStr = is_method(Script[# 1, ScriptPos]) ? Script[# 1, ScriptPos]() : Script[# 1, ScriptPos];

				//if dialogue string has "\\" in it, then use SplitStrToArray which splits the lines at every \\.
				//Otherwise use SplitSentenceToArray which splits it automatically based on the width of the container
				//^ splits only the first line, then the rest gets split using SplitSentenceToArray.

				if(string_count("\\", DialogueStr) > 0){
					DialogueArray = SplitStrToArray(DialogueStr, "\\");
				}else if(string_count("^", DialogueStr) > 0){
					Title = SplitStrToArray(DialogueStr, "^");
					DialogueArray = NovaMessage_BreakLines(Title[1], global.Font_Blue, SurfaceW, 2);
					array_insert(DialogueArray, 0, Title[0]);
				}else DialogueArray = NovaMessage_BreakLines(DialogueStr, global.Font_Blue, SurfaceW);

				NovaTitle = string_count("\\", DialogueStr) == 0 && string_count("^", DialogueStr) > 0;
				var _Asks = ScriptCode != DBScriptCode.Dialogue && ScriptCode != DBScriptCode.Dialogue_NoSound;
				NovaMessage_KeepTogether(DialogueArray, _Asks);
				LinesLeft = array_length(DialogueArray);
				SurfaceH = 0;
				SurfaceY = 0;
				SurfaceShiftDelay = 4;
				if(_Asks) InputChoice = NovaMessage_FirstAnswer(id);
				if(ScriptCode == DBScriptCode.Dialogue_Buy) NovaOffers = true;
				Status = DialogueBoxStatus.InitFirstLines;
				break;

			case DBScriptCode.IfGoto:
				var Condition = Script[# 1, ScriptPos]();
				ScriptPos =  Condition ? Script[# 2, ScriptPos] : Script[# 3, ScriptPos];
				GotoFlag = true;
				break;

			case DBScriptCode.Error:
				audio_play_sound_stopall(Sound_Error);
				ScriptPos =  Script[# 1, ScriptPos]
				GotoFlag = true;
				break;

			case DBScriptCode.End:
				global.DB_ExitCode = Script[# 1, ScriptPos];
				Status = DialogueBoxStatus.Close;
				break;

		}

	}until !GotoFlag



}

switch(Status){

	case DialogueBoxStatus.InitFirstLines:

		if(SurfaceH < SurfaceMaxH){
			SurfaceH += 16;
			if(ScriptCode != DBScriptCode.Dialogue_NoSound){
				audio_play_sound(Sound_Text, 1, false);
			}

			if(SurfaceH >= SurfaceMaxH){
				SurfaceH = SurfaceMaxH;
				Status = DialogueBoxStatus.NextLineWait;
				if(ScriptCode != DBScriptCode.Dialogue_NoSound){
					audio_play_sound(Sound_TextDone, 1, false);
				}

			}else{
				SurfaceShiftDelay = 4;
				Status = DialogueBoxStatus.ShiftDelay;
				SurfaceShiftDelayLastState = DialogueBoxStatus.InitFirstLines;
			}
			if(!surface_exists(Surface)){
				Surface = surface_create(SurfaceW, floor(SurfaceH));
			}else surface_resize(Surface, SurfaceW, floor(SurfaceH));
		}
		break;

	case DialogueBoxStatus.NextLineWait:

			var Key = NovaAnswer_GoesOn();

			if(LinesLeft <= 3){
				switch(ScriptCode){
					case DBScriptCode.Dialogue:
					case DBScriptCode.Dialogue_NoSound:
						if(Key){
							ScriptPos = Script[# 2, ScriptPos];
							ScriptNext = true;
							exit;
						}
						break;

					case DBScriptCode.Dialogue_YesNo:
						Status = DialogueBoxStatus.Input;
						InputChoices = 2;

						break;
					case DBScriptCode.Dialogue_Buy:
						Status = DialogueBoxStatus.Input;
						InputChoices = NovaAnswer_HasInfo() ? 3 : 2;
						break;
					case DBScriptCode.Dialogue_ChessEnd:
						Status = DialogueBoxStatus.Input;
						InputChoices = 3;
						break;
				}
				if(Status == DialogueBoxStatus.Input) NovaAnswer_Begin();

			}else{
				if(Key) Status = DialogueBoxStatus.ShiftLine;
			}
		break;

	case DialogueBoxStatus.ShiftLine:
		SurfaceY-=8;
		if(ScriptCode != DBScriptCode.Dialogue_NoSound){
			audio_play_sound(Sound_Text, 1, false);
		}
		if(SurfaceY mod (clamp(LinesLeft,1,3) * 16) == 0){
			LinesLeft -= 3;
			if(LinesLeft < 0) LinesLeft = 0;
			Status = DialogueBoxStatus.NextLineWait;
			if(ScriptCode != DBScriptCode.Dialogue_NoSound){
				audio_play_sound(Sound_TextDone, 1, false);
			}
		}else{
			SurfaceShiftDelay = 4;
			Status = DialogueBoxStatus.ShiftDelay;
			SurfaceShiftDelayLastState = DialogueBoxStatus.ShiftLine;
		}
		break;

	case DialogueBoxStatus.ShiftDelay:
		SurfaceShiftDelay--;
		if(SurfaceShiftDelay == 0)
			Status = SurfaceShiftDelayLastState;
		break;

	case DialogueBoxStatus.Input:
		InputChoice = (InputChoice + NovaWay().x + InputChoices) mod InputChoices;

		if(InputDelay > 0){
			InputDelay--;
			break;
		}

		//B and Escape are "No" and "Cancel", and the button that has opened the question takes the chosen answer (NovaAnswer.gml)
		var _Back = !IsMenu && NovaAnswer_Declines();
		if(_Back) InputChoice = (ScriptCode == DBScriptCode.Dialogue_ChessEnd ? 0 : 1);

		if(_Back || NovaAnswer_Takes()){
			ScriptPos = Script[# 2 + InputChoice, ScriptPos];
			ScriptNext = true;
			exit;
		}
		break;

	case DialogueBoxStatus.Close:

		if(!instance_exists(oInventory)){
			global.Paused = false;
			with(oLink) UpdateState(LinkState.Standing);
		}else{
			with(oLink) UpdateState(LinkState.Inventory);
		}

		instance_destroy(id);
		exit;
		break;

}
