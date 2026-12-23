event_inherited();

if(DB_Init_GrandChild){

	DB_Init_GrandChild = false;

	DB_Started_GrandChild = true;

	exit;

}


if(DB_Started_GrandChild){

	if(!instance_exists(global.DB_Inst)){

		DB_Started_GrandChild = false;

		ResponseIndex = 0;

	}


}
