if(global.LinkDead){ //no lightning while Link dies
	global.GlobalLighting = true;
	alarm[1] = 30;
	exit;
}

global.GlobalLighting = false;
alarm[2] = choose(2, 2, 3);
