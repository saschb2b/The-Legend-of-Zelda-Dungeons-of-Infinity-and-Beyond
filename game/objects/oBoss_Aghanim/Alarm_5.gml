if(!NovaPartyScene_IsEverybodyHere()){
	alarm[5] = 10;
	exit;
}
Music_Play(SongIndex.Boss_Final);
MsgBox(IntroMsg1Str);
NovaMessage_Speaks(id);
IntroMsg1 = true;
