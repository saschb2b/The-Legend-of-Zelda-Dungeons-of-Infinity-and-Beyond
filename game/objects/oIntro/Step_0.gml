switch(State){

	case IntroState.Intro:

		if(DialogueActive){
			if(!instance_exists(global.DB_Inst)){
				if(DialogueIndex < array_length(Dialogue)){
					alarm[4] = 45;
				}else{
					Intro_ShowLink();
				}
			}
		}
		break;

	case IntroState.Fade:
		DarkScreenAlpha -= 0.075;
		if(DarkScreenAlpha <= 0){
			DarkScreenAlpha = 0;
			oHUD.ShowLevelName = true;
			State = IntroState.Start;
			//global.Intro = false;
		}
		break;

	case IntroState.Start:

		if(!CreatedWall && oLink.State != LinkState.AutoMove){
			oLink.Castle_EntranceWallInst = WallObj_Create("Objs_Upper", oCamera.X, oCamera.Y + 212, 32, 4);
			CreatedWall = true;
		}

		//check to see if you ran out of bombs
		//the forest has two rooms, and with two heroes one of them may still be in the first, where the wall and its door are asleep
		if(instance_exists(oCastleWallDoor) && !oCastleWallDoor.Opened){
			if(!NoMoreBombs && instance_number(oBush) == 0 && instance_number(oBush_Destroy) == 0 && instance_number(oItem_Bombs) == 0 && instance_number(oBomb) == 0 && instance_number(oBombExplosion) == 0 && NovaPartyBags_CountBombs() == 0){
				MsgBox(NoMoreBombsText);
				NoMoreBombs = true;
			}

		}

		break;

}
