if(HD) exit; //the page lies over the finished picture, see NovaMap_DrawOver

draw_set_alpha(Alpha / 2.2);
draw_set_color(c_black)
draw_rectangle(oCamera.X, oCamera.Y, oCamera.X + CAM_W - 1, oCamera.Y + CAM_H - 1, false);

draw_set_alpha(Alpha);
draw_set_color(c_white);

draw_sprite_stretched(sprite_index, 0, FrameX, FrameY, FrameSize, FrameSize);


if(global.MapHidden){
	draw_set_alpha(1);
	exit;
}

draw_sprite_ext(MapSprite, 0, MapX, MapY, MapScale, MapScale, 0, c_white, Alpha);
if(NovaParty_IsOn()) NovaMap_DrawFriends();

if(NovaOutfit_Wearing()){
	var _HereX = (oLink.House_Inside ? oLink.House_OldX : oLink.x) / 8;
	var _HereY = (oLink.House_Inside ? oLink.House_OldY : oLink.y) / 8 + 12;
	draw_sprite_ext(NovaPartyLook_Head(beyond_party_now()), 0, MapX + _HereX * MapScale, MapY + _HereY * MapScale, MapScale, MapScale, 0, c_white, abs(dsin(LinkAlpha)) * Alpha);
}else draw_sprite_ext(LinkSprite, 0, MapX, MapY, MapScale, MapScale, 0, c_white, abs(dsin(LinkAlpha)) * Alpha);

draw_set_alpha(1);
