if(DB_Init){

	global.DB_Inst = instance_create_layer(0,0, "System", oDialogueBox);

	global.DB_Inst.Script = DB_Script;
	global.DB_Inst.IsMenu = true;
	global.DB_ExitCode = 0;
	input_clear_momentary(true); //the press that opened it must not choose something as well
	DB_Init = false;
	DB_Started = true;

}

if(DB_Started){
	if(!instance_exists(global.DB_Inst)){
		switch(global.DB_ExitCode){

			case 1:

				if(global.NovaOpenGame != undefined) NovaOpen_Buy(oLink.ShopItemLook);
				else NovaShop_HandOver(oLink.ShopItemLook);

				break;

		}

		DB_Started = false;
	}
}
