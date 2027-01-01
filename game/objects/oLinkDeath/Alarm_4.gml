if(global.NovaOpenGame != undefined && Selector_Index == 0){
    global.NovaOpenReturn = "open-ask";
    instance_create_layer(0,0,"System", oQuit, {QuitTo: 1});
}else if(global.NovaExplorer && Selector_Index == 0){
	if(!NovaTrail_Continue(true)) NovaTrail_Failed();
}else{
	instance_create_layer(0,0,"System", oQuit, {QuitTo : Selector_Index});
}
