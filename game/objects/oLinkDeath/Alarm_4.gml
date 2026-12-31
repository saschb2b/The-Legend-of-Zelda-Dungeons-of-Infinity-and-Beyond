if(global.NovaExplorer && Selector_Index == 0){
	if(!NovaTrail_Continue(true)) NovaTrail_Failed();
}else{
	instance_create_layer(0,0,"System", oQuit, {QuitTo : Selector_Index});
}
