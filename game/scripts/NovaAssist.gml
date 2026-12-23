//Help from the "Assist" page of the options. Every player has their own under [Assist] in nova-menu.ini.
//The file is read once for each player, because HealthAdd and the HUD ask all the time.

enum NovaAssist{
	Hearts, //Link doesn't lose hearts
	Rupees  //the wallet is always full
}

global.NovaAssists = [false, false];
global.NovaAssistPlayer = -1; //whose assists are in global.NovaAssists

function NovaAssist_Key(Assist, Player){
	return "Player" + string(Player) + (Assist == NovaAssist.Hearts ? "Hearts" : "Rupees");
}

function NovaAssist_On(Assist){

	if(global.NovaAssistPlayer != global.UserIndex){
		ini_open("nova-menu.ini");
		for(var i = 0; i < 2; i++) global.NovaAssists[i] = (ini_read_real("Assist", NovaAssist_Key(i, global.UserIndex), 0) == 1);
		ini_close();
		global.NovaAssistPlayer = global.UserIndex;
	}

	return global.NovaAssists[Assist];

}

function NovaAssist_Set(Assist, On){

	NovaAssist_On(Assist); //makes sure that the other one is read
	global.NovaAssists[Assist] = On;

	ini_open("nova-menu.ini");
	ini_write_real("Assist", NovaAssist_Key(Assist, global.UserIndex), On ? 1 : 0);
	ini_close();

}

//When a player is deleted
function NovaAssist_Forget(Player){

	ini_open("nova-menu.ini");
	ini_key_delete("Assist", NovaAssist_Key(NovaAssist.Hearts, Player));
	ini_key_delete("Assist", NovaAssist_Key(NovaAssist.Rupees, Player));
	ini_close();
	global.NovaAssistPlayer = -1;

}

//What a full wallet holds: the four digits of the HUD or what the challenge allows
function NovaRupeeMax(){
	return ChallengeMax_Rupees == -1 ? 9999 : ChallengeMax_Rupees;
}
