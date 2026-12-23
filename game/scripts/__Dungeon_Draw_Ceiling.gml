function Dungeon_Draw_Ceiling(TileID, StartTileX, StartTileY, MinTileX, MinTileY, MaxTileX, MaxTileY){

	//Fills in the ceiling around a room. The last 4 arguments are boundaries where filling stops.
	//The tiles that are still to do wait in an array, so the size of a room doesn't matter.

	var _Steps = [[1, 0], [-1, 0], [0, 1], [0, -1]];
	var _Pending = [[StartTileX, StartTileY]];

	while(array_length(_Pending) > 0){

		var _Tile = array_pop(_Pending);
		var _X = _Tile[0] * 8;
		var _Y = _Tile[1] * 8;

		tilemap_set_at_pixel(global.TMID_Tiles_Ceiling, TileID, _X, _Y);

		tilemap_set_at_pixel(global.TMID_Walls_Lower, 0, _X, _Y);
		tilemap_set_at_pixel(global.TMID_Walls_Upper, 0, _X, _Y);

		for(var i = 0; i < 4; i++){

			var _DirX = _Steps[i][0];
			var _DirY = _Steps[i][1];
			var _TileX = _Tile[0] + _DirX;
			var _TileY = _Tile[1] + _DirY;

			//only steps to the left and up stop at the lower boundaries
			if(_TileX >= MaxTileX || _TileY >= MaxTileY || (_DirX < 0 && _TileX <= MinTileX) || (_DirY < 0 && _TileY <= MinTileY)) continue;

			if(tilemap_get_at_pixel(global.TMID_Walls_Upper, _TileX * 8, _TileY * 8) != 0) continue;
			if(tilemap_get_at_pixel(global.TMID_Tiles_Ceiling, _TileX * 8, _TileY * 8) != 0) continue;

			array_push(_Pending, [_TileX, _TileY]);
		}
	}

}
