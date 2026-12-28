//The HD-2D view makes squares of its own (Staging::vanish)
if(global.MosaicDo && !NovaHD_On()){

	if(!surface_exists(Mosaic_ScreenBuffer)) Mosaic_ScreenBuffer = surface_create(1024, 896);
	NovaHD_Fit(Mosaic_ScreenBuffer);

	surface_set_target(Mosaic_ScreenBuffer);

		draw_clear_alpha(c_black, 0);

		shader_set(shd_mosaic);
			shader_set_uniform_f(uMosaic_Size, Mosaic_Size);
			shader_set_uniform_f(uMosaic_Brightness, Mosaic_Warp ? 1.0 - (Mosaic_SizeIndex / (Mosaic_SizeCount - 1)) : 1.0);

			gpu_set_blendenable(false);
			draw_surface_part(application_surface, 289, 0, 1023, 896, 0, 0);
			gpu_set_blendenable(true);

		shader_reset();

		with(oLink){

			var _x = ((x - oCamera.X) * 4);
			var _y = ((y - oCamera.Y) * 4);

			matrix_set(matrix_world, NovaHD_Follow(x, y));

			draw_sprite_ext(sShadow_Large, 0, _x, _y, 4, 4, 0, c_white, 1);

			if(Cape) break;

			var _image_index = floor(image_index);

			var _TunicIndex = NovaPartyLook_Column();
			if(other.Mosaic_Type == MosaicType.Shock && ShockDrawSword){ //Sword Shock
				var SwordSprite = asset_get_index("sSword" + string(global.Inventory.ItemData[ItemClass.Sword].Index) + "_Shock");
				//sword (draw sword before drawing link only for UP
				if(Facing == UP) draw_sprite_ext(SwordSprite, _image_index, _x, _y - 64, 4, 4, 0, c_white, 1);
				PixelRender(false, false, PaletteSpr != noone, PaletteSpr, _TunicIndex, image_index > 1, KB_In);
			}else if(global.Cursed){
				PixelRender(false, false, PaletteSpr != noone, PaletteSpr,_TunicIndex, true, KB_Gr);
			}else{
				PixelRender(false, false, PaletteSpr != noone, PaletteSpr, _TunicIndex, false, []);

			}

			var _DrawShield = (global.Inventory.ItemData[ItemClass.Shield].Index >= 0 && ItemHolding == noone);

			if(_DrawShield){
				ShieldDir = Facing;
				var _ShieldSpr = ShieldSprite[global.Inventory.ItemData[ItemClass.Shield].Index][ShieldDir];
				var _ShieldX = _x + (ShieldOffsetX[LinkState.Standing][Facing][0] * 4);
				var _ShieldY = _y + (ShieldOffsetY[LinkState.Standing][Facing][0] * 4);

				if(ShieldDir == UP && other.Mosaic_Type == MosaicType.Warp){
					draw_sprite_ext(_ShieldSpr, 0, _ShieldX, _ShieldY, 4, 4, 0, c_white, 1);
				}
			}

			draw_sprite_ext(sprite_index, image_index, _x, _y, 4, 4, 0, c_white, 1);

			if(_DrawShield){
				if(ShieldDir != UP && other.Mosaic_Type == MosaicType.Warp){
					draw_sprite_ext(_ShieldSpr, 0, _ShieldX, _ShieldY, 4, 4, 0, c_white, 1);
				}
			}

			if(ItemHolding != noone && ItemHolding.object_index != oLink){
				var _PosX = ((ItemHolding.x - oCamera.X) * 4);
				var _PosY = ((ItemHolding.y - oCamera.Y) * 4);
				draw_sprite_ext(ItemHolding.sprite_index, ItemHolding.Index, _PosX, _PosY, 4, 4, 0, c_white, 1);
			}

			with(oPoof_NoSound){
				var _PoofX = ((x - oCamera.X) * 4);
				var _PoofY = ((y - oCamera.Y) * 4);
				draw_sprite_ext(sprite_index, image_index, _PoofX, _PoofY, 4, 4, 0, c_white, 1);
			}
			shader_reset();

			if(other.Mosaic_Type == MosaicType.Shock && ShockDrawSword){ //Sword Shock

				switch(Facing){
					case LEFT:
						draw_sprite_ext(SwordSprite, _image_index, _x - 32, _y - 20, 4, 4, 90, c_white, 1);
						break;
					case RIGHT:
						draw_sprite_ext(SwordSprite, _image_index, _x + 32, _y - 20, 4, -4, 90, c_white, 1);
						break;
					case DOWN:
						draw_sprite_ext(SwordSprite, _image_index, _x, _y + 8, 4, -4, 0, c_white, 1);
						break;
				}
			}

		}

		matrix_set(matrix_world, matrix_build_identity());

	surface_reset_target();

	surface_set_target(application_surface);

		gpu_set_blendenable(false);
		draw_surface(Mosaic_ScreenBuffer, 288, 0);
		gpu_set_blendenable(true);

	surface_reset_target();

}


if(HeatDo){

	if(!surface_exists(Mosaic_ScreenBuffer)) Mosaic_ScreenBuffer = surface_create(1024, 896);
	NovaHD_Fit(Mosaic_ScreenBuffer);

	surface_set_target(Mosaic_ScreenBuffer);

	draw_clear_alpha(c_black, 0);

	//The game loses its first column and leaves the last one black. The HD-2D view shows all of them, and only the first one stands still:
	//the shimmer takes every place from a little further left
	var _whole = NovaHD_On();
	gpu_set_blendenable(false);
	shader_set(shd_mosaic);
		shader_set_uniform_f(uMosaic_Size, HeatIndex);
		draw_surface_part(application_surface, 289, 0, 1023, 896, _whole ? 1 : 0, 0);
	shader_reset();
	if(_whole) draw_surface_part(application_surface, 288, 0, 1, 896, 0, 0);
	gpu_set_blendenable(true);


	surface_reset_target();

	surface_set_target(application_surface);

		gpu_set_blendenable(false);
		draw_surface(Mosaic_ScreenBuffer, 288, 0);
		gpu_set_blendenable(true);

	surface_reset_target();

}

//The HD-2D view lets its light close around him instead
if((global.RoomFadeBlackOut || global.FadeIn || global.FadeOut) && !NovaHD_On()){

	if(!surface_exists(global.RoomFadeSurface)) global.RoomFadeSurface = surface_create(256, 224);

	draw_set_color(c_black);

	surface_set_target(global.RoomFadeSurface);

		draw_rectangle(0, 0, 256, 224, false);

		if(!global.RoomFadeBlackOut){
			gpu_set_blendmode(bm_subtract);

			if(global.FadeRadius > 0){
				var _Centre = NovaHD_Point(oLink.x, oLink.y);
				var CentreX = _Centre[0] - 1;
				var CentreY = _Centre[1] - 8;
				draw_ellipse(CentreX - global.FadeRadius, CentreY - (global.FadeRadius * 0.5), CentreX + global.FadeRadius, CentreY + (global.FadeRadius * 0.5), false);
			}

			gpu_set_blendmode(bm_normal);
		}

	surface_reset_target();

	surface_set_target(application_surface);
		draw_surface_ext(global.RoomFadeSurface, 288, 0, 4, 4, 0, c_white, 1);
	surface_reset_target();

}

//The HD-2D view shakes with the camera and leaves no gap at its edges, so there this would only be a black frame
if(oCamera.ShakeAmount != 0 && !NovaHD_On()){
	//hide the 1 pixel border showing from the other rooms surrounding while the camera is shaking
	surface_set_target(application_surface);
		draw_set_color(#000000);
		var _x1 = 288;
		var _y1 = 0;
		var _w = 1024;
		var _h = 896;
		var _x2 = _x1 + _w - 1;
		var _y2 = _y1 + _h - 1;
		draw_rectangle(_x1, _y1, _x2, _y2, true);
		draw_rectangle(_x1 + 1, _y1 + 1, _x2 - 1, _y2 - 1, true);
		draw_rectangle(_x1 + 2, _y1 + 2, _x2 - 2, _y2 - 2, true);
		draw_rectangle(_x1 + 3, _y1 + 3, _x2 - 3, _y2 - 3, true);
		draw_set_color(#FFFFFF);
	surface_reset_target();
}

NovaPicture_Draw();
