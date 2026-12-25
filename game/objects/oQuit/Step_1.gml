audio_stop_all();
NovaTell_Quit(QuitTo);

if(QuitTo == 0) User_DelSaveData(); //another run begins
User_SaveStats();

Inventory_ClearAll();

Dungeon_Clear();

Dungeon_DestroyLevel();

TreasureLimiter_Reset();

instance_destroy(self);

gc_collect();

global.SaveLevel = false;

switch(QuitTo){
	case 0:
		room_goto(Room_Dungeon);
		break;
	case 1:
		room_goto(Room_Title);
		break;
	case 2:
		game_end();
		break;

}
