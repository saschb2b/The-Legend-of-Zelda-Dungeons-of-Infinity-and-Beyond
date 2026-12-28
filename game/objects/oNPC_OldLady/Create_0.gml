enum NPCState_OldLady{
	Sleeping,
	Waking,
	Awake,
	Letter,
	Reward,
	Farewell
}
State = NPCState_OldLady.Sleeping;

Wake_Init = false;
Wake_HeadFrame = 0;
Wake_HeadFrames = [1,0,1,0,1,1,1,2,2];

Dying_Init = false;
Dying_HeadFrame = 0;
Dying_HeadFrames = [1,1,1,0,0];

AniDelay = 16;

DeliveredLetter = false;

TurningGrey = false;
TurningGreyAlpha = 0;

FloorLevel = GetFloorLevelID(x, y);

DB_Init = false;
DB_Started = false;

#region DialogueBox

	Dialogue_Intro = Say("village.old_lady.wakes");
	Dialogue_Letter = Say("village.old_lady.letter");
	Dialogue_NoLetter = Say("village.old_lady.no_letter");

	Dialogue_ReadLetter = Say("village.old_lady.reads")

	Dialogue_ThankYou = Say("village.old_lady.thanks");
	Dialogue_Farewell = Say("village.old_lady.farewell");

	function ScriptFunction_OldLady_Letter(){
		return global.Inventory.ItemData[ItemClass.Letter].Owns[0] || DeliveredLetter;
	}
	function ScriptFunction_OldLady_DialogueAwake(){
		return Say("system.form.then", {first: Dialogue_Intro, second: ScriptFunction_OldLady_Letter() ? Dialogue_Letter : Dialogue_NoLetter});
	}
	function ScriptFunction_OldLady_DialogueFarewell(){
		return ScriptFunction_OldLady_Letter() ? Say("system.form.pages", {first: Dialogue_ThankYou, second: Dialogue_Farewell}) : Dialogue_Farewell;
	}

	DB_Script_Awake = ds_grid_create(5, 4); var i = 0; var Addr=0;

			DB_Script_Awake[# 0, Addr] = DBScriptCode.Dialogue;	DB_Script_Awake[# ++i, Addr] = method(self, ScriptFunction_OldLady_DialogueAwake);	DB_Script_Awake[# ++i, Addr] = 1; i = 0;
	Addr=1;	DB_Script_Awake[# 0, Addr] = DBScriptCode.IfGoto;	DB_Script_Awake[# ++i, Addr] = method(self, ScriptFunction_OldLady_Letter);		DB_Script_Awake[# ++i, Addr] = 3;	DB_Script_Awake[# ++i, Addr] = 2; i = 0;
	Addr=2; DB_Script_Awake[# 0, Addr] = DBScriptCode.End;		DB_Script_Awake[# ++i, Addr] = 0; i = 0;
	Addr=3; DB_Script_Awake[# 0, Addr] = DBScriptCode.End;		DB_Script_Awake[# ++i, Addr] = 1; i = 0;


	DB_Script_Letter = ds_grid_create(5, 2); var i = 0; var Addr=0;

			DB_Script_Letter[# 0, Addr] = DBScriptCode.Dialogue;	DB_Script_Letter[# ++i, Addr] = Dialogue_ReadLetter;	DB_Script_Letter[# ++i, Addr] = 1; i = 0;
	Addr=1; DB_Script_Letter[# 0, Addr] = DBScriptCode.End;			DB_Script_Letter[# ++i, Addr] = 0; i = 0;



	DB_Script_Farewell = ds_grid_create(5, 4); var i = 0; var Addr=0;

			DB_Script_Farewell[# 0, Addr] = DBScriptCode.Dialogue;	DB_Script_Farewell[# ++i, Addr] = method(self, ScriptFunction_OldLady_DialogueFarewell);	DB_Script_Farewell[# ++i, Addr] = 1; i = 0;
	Addr=1;	DB_Script_Farewell[# 0, Addr] = DBScriptCode.IfGoto;	DB_Script_Farewell[# ++i, Addr] = method(self, ScriptFunction_OldLady_Letter);		DB_Script_Farewell[# ++i, Addr] = 3;	DB_Script_Farewell[# ++i, Addr] = 2; i = 0;
	Addr=2; DB_Script_Farewell[# 0, Addr] = DBScriptCode.End;		DB_Script_Farewell[# ++i, Addr] = 0; i = 0;
	Addr=3; DB_Script_Farewell[# 0, Addr] = DBScriptCode.End;		DB_Script_Farewell[# ++i, Addr] = 1; i = 0;


#endregion
