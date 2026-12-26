if(Closed){

	if(Opened){
		image_index = 1;
		audio_play_sound_stopall(Sound_Secret);
		var WallInst = instance_position(x, y, oWall);
		WallObj_Cutout_H(WallInst, x + 8, x + 23);
		//only in front of the hole. Before the stone beside it Link would not be led to the middle, because CheckMoveAssist asks one wall at each place
		var _WallInst = WallObj_Create("Objs_Upper", x + 8, y, 2, 3);
		_WallInst.BlockLink = false;
		_WallInst.BlockLinkCarry = true;
		Closed = false;
	}
}
