//The HD-2D view keeps the room, takes its light away and stages all of this in it
var _HD = NovaHD_On();

if(ShowRed && !_HD){
	draw_set_color(merge_color(#200F19, #C60000, global.NovaFlashes / 10));
	draw_rectangle(oCamera.X, oCamera.Y, oCamera.X2, oCamera.Y2, false);
}

if(!FadeToGame && !_HD){
	draw_set_color(c_black);
	draw_set_alpha(FadeToBlack_Alpha);
	draw_rectangle(oCamera.X, oCamera.Y, oCamera.X2, oCamera.Y2, false);
	draw_set_alpha(1);
}


if(ShowMenu && !_HD){

	draw_set_font(global.Font_Blue);
	draw_set_color(c_white);
	if(global.NovaExplorer){
		draw_set_halign(fa_center);
		draw_text(oCamera.X + CAM_W / 2, oCamera.Y + 86, Say("menus.explorer.fallen"));
	}
	draw_set_halign(fa_left);

	var MenuX = oCamera.X + 92;
	var MenuY = oCamera.Y + 128;
	var Selector_X = MenuX - 20;
	var _Step = max(16, ceil(NovaTap_RoomFinger()[1])); //as high as a finger on the glass of a phone
	NovaTouch_Need(NovaMenu_Verbs());
	for(var i = 0; i < array_length(MenuText); i++){
		Selector_Y[i] = MenuY + (i * _Step);
		if(NovaTap_Fate(i, NovaTap_RoomPlace(oCamera.X + 60, Selector_Y[i] + 8 - (_Step / 2), 136, _Step)) == NovaPress.Down) NovaTap_DrawPress(MenuX - 4, Selector_Y[i], string_width(MenuText[i]) + 8, 16);
		draw_text(MenuX, Selector_Y[i], MenuText[i]);
	}

	draw_sprite(sMenu_Selector_Active, Selector_Frame, Selector_X, Selector_Y[Selector_Index]);

}

if(!ShowMenu || _HD){
	var _TunicIndex = max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0);
	var _Palette = NovaOutfit_Palette(oLink.PaletteSpr);

	if(ReviveLink){
		PixelRender(false, false, _Palette != noone, _Palette, _TunicIndex, true, oLink.StarColors[oLink.StarColorIndex]);
		draw_sprite(oLink.sprite_index, oLink.image_index, oLink.x, oLink.y);
		shader_reset();
	}else{
		if(!FadeToGame){
			PixelRender(false, false, _Palette != noone, _Palette, _TunicIndex, false, 0);
			draw_sprite(oLink.sprite_index, oLink.image_index, oLink.x, oLink.y);
			shader_reset();
		}
	}

}

if(PendantAni) draw_sprite(sItem_Pendant, Pendant.Revival, oLink.x + 4, PendantAni_Y);

if((FadeToWhite || FadeToGame) && !_HD){
	draw_set_color(merge_color(c_black, c_white, global.NovaFlashes / 10));
	draw_set_alpha(FadeToWhite_Alpha);
	draw_rectangle(oCamera.X, oCamera.Y, oCamera.X + CAM_W, oCamera.Y + CAM_H, false);
	draw_set_alpha(1);
}
