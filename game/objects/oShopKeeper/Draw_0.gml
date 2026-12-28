PixelRender_Dim(true, true, false, noone, 0, false, []);

draw_self();

if(ShopType == ShopTypes.Various && SoldOut){
	draw_sprite_ext(sShadow_Sign, 0, x, SignY, sprite_get_width(Sign) / sprite_get_width(sSoldOut), 1, 0, c_white, 1);
	draw_sprite(Sign, 0, x, SignY);
}

shader_reset();
