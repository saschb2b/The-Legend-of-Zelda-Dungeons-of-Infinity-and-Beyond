/// @description Star stop
StopStar();

with(oLink) UpdateState(LinkState.Standing);

if(UncurseAfterStar){
	UncurseAfterStar = false;
	MsgBox(Say("play.curse.done"),,, Curse_Done);
}
