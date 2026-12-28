enum Prisoner {
	Letter,
	Justin,
	Witch,
	Games,
	Lawyer,
	Hungry,
	Warranty,
	Thief,
	Woman,
	FortuneTeller,
	Asleep,
	WetBandits,
	Dead1,
	Dead2,
	Dead3
}
#macro PrisonerIDs 15

enum PrisonerState {
	Sitting,
	Walking,
	Talking
}


global.Dialogue_Prisoner[Prisoner.Dead1][0] = Say("dungeon.prisoner.dead.she");
global.Dialogue_Prisoner[Prisoner.Dead2][0] = Say("dungeon.prisoner.dead.she");
global.Dialogue_Prisoner[Prisoner.Dead3][0] = Say("dungeon.prisoner.dead.he");

global.Dialogue_Prisoner[Prisoner.Woman][0] = Say("dungeon.prisoner.mother.1")
global.Dialogue_Prisoner[Prisoner.Woman][1] = Say("dungeon.prisoner.mother.2");

var i = 0
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.1");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.2");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.3");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.4");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.5");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.6");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.7");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.8");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.9");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.10");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.11");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.12");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.13");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.14");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.15");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.16");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.17");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.18");
global.Dialogue_Prisoner[Prisoner.FortuneTeller][i++] = Say("dungeon.fortune.says.19");

global.Dialogue_Prisoner[Prisoner.Asleep][0] = Say("dungeon.prisoner.bottle.1");
global.Dialogue_Prisoner[Prisoner.Asleep][1] = Say("dungeon.prisoner.bottle.2");
global.Dialogue_Prisoner[Prisoner.Asleep][2] = Say("dungeon.prisoner.bottle.3");

global.Dialogue_Prisoner[Prisoner.Lawyer][0] = Say("dungeon.prisoner.lawyer.1")
global.Dialogue_Prisoner[Prisoner.Lawyer][1] = Say("dungeon.prisoner.lawyer.2")

global.Dialogue_Prisoner[Prisoner.Hungry][0] = Say("dungeon.prisoner.hungry.1")
global.Dialogue_Prisoner[Prisoner.Hungry][1] = Say("dungeon.prisoner.hungry.2")
global.Dialogue_Prisoner[Prisoner.Hungry][2] = Say("dungeon.prisoner.hungry.3")

global.Dialogue_Prisoner[Prisoner.Witch][0] = Say("dungeon.prisoner.witch.1")
global.Dialogue_Prisoner[Prisoner.Witch][1] = Say("dungeon.prisoner.witch.2")
global.Dialogue_Prisoner[Prisoner.Witch][2] = Say("dungeon.prisoner.witch.3")
global.Dialogue_Prisoner[Prisoner.Witch][3] = Say("dungeon.prisoner.witch.4")

global.Dialogue_Prisoner[Prisoner.Warranty][0] = Say("dungeon.prisoner.warranty")

global.Dialogue_Prisoner[Prisoner.Thief][0] = Say("dungeon.prisoner.thief.1")
global.Dialogue_Prisoner[Prisoner.Thief][1] = Say("dungeon.prisoner.thief.2")
global.Dialogue_Prisoner[Prisoner.Thief][2] = Say("dungeon.prisoner.thief.3")

i = 0;
global.Dialogue_Prisoner[Prisoner.Games][i++] = Say("dungeon.games.1")
global.Dialogue_Prisoner[Prisoner.Games][i++] = Say("dungeon.games.2")
global.Dialogue_Prisoner[Prisoner.Games][i++] = Say("dungeon.games.3")
global.Dialogue_Prisoner[Prisoner.Games][i++] = Say("dungeon.games.4")
global.Dialogue_Prisoner[Prisoner.Games][i++] = Say("dungeon.games.5")
global.Dialogue_Prisoner[Prisoner.Games][i++] = Say("dungeon.games.6")


global.Dialogue_Prisoner[Prisoner.Justin][0] = Say("dungeon.prisoner.justin.1")
global.Dialogue_Prisoner[Prisoner.Justin][1] = Say("dungeon.prisoner.justin.2")
global.Dialogue_Prisoner[Prisoner.Justin][2] = Say("dungeon.prisoner.justin.3")

global.Dialogue_Prisoner[Prisoner.WetBandits][0] = Say("dungeon.bandits.1")
global.Dialogue_Prisoner[Prisoner.WetBandits][1] = Say("dungeon.bandits.2")
global.Dialogue_Prisoner[Prisoner.WetBandits][2] = Say("dungeon.bandits.3")

global.Dialogue_Prisoner_LetterIntro = Say("dungeon.pezo.asks")
global.Dialogue_Prisoner_LetterNo = Say("dungeon.pezo.refused")
global.Dialogue_Prisoner_LetterYes1 = Say("dungeon.pezo.tells")
global.Dialogue_Prisoner_LetterYes2 = Say("dungeon.pezo.gives")
global.Dialogue_Prisoner_GaveLetter = Say("dungeon.pezo.waits")
global.Dialogue_Prisoner_GotFortune = Say("dungeon.fortune.one")

function ResetUnusedPrisonerList(){

	//add 0 to PrisonerIDs - 1, then shuffle. When picking a prisoner, use the first index from this list then delete it so it doesn't get used twice.
	//Add the letter prisoner in slot 0 only after the rest have been added and shuffled. This way, the letter prisoner should always appear
	ds_list_clear(global.UnusedPrisoners);
	for(var i = 1; i < PrisonerIDs; i++){
		ds_list_add(global.UnusedPrisoners, i);
	}
	ds_list_shuffle(global.UnusedPrisoners);
	ds_list_insert(global.UnusedPrisoners, 0, Prisoner.Letter);

}

function Prisoner_GetMainStateForIndex(){
	return (Index > 2 ? PrisonerState.Sitting : PrisonerState.Walking)	;
}
