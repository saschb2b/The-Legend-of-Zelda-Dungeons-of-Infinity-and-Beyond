global.CatacombGraveHeadings =	[	Say("dungeon.grave.1"),
									Say("dungeon.grave.2"),
									Say("dungeon.grave.3"),
									Say("dungeon.grave.4"),
									Say("dungeon.grave.5"),
									Say("dungeon.grave.6"),
									Say("dungeon.grave.7"),
									Say("dungeon.grave.8")
									//dont' add any more until you can test if adding more dialogue won't upset the save file
									//"^Stinks down here.",
									//"^I've got a bone to pick with you!",
									//"^It's dark down here.",
									//"^Expired meat"
								]


function SignCreate(_x, _y, _Text, _Hidden = false){

	var _SignInst = instance_create_layer(_x, _y, "Objs_" + GetFloorLevelString(_x, _y), oSign);
	_SignInst.Dialogue = _Text;
	_SignInst.DB_Script[# 1, 0] = _SignInst.Dialogue;
	_SignInst.Hidden = _Hidden;
	if(_Hidden){
		instance_destroy(_SignInst.WallObj);
		_SignInst.WallObj = noone;
	}
}
