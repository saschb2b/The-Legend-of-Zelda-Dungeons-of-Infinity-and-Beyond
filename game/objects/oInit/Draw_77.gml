if(Init){
	Init = false;
	NovaLoading_Draw(); //The room ends here, so this last picture has no Draw GUI.
	INIT();
	NovaFullScreen_Start();
	instance_destroy(id);
	room_goto_next();
}
