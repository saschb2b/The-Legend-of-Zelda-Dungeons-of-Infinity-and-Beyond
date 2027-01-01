if(HD) exit; //the page lies over the finished picture, see NovaMap_DrawOver

draw_set_alpha(Alpha / 2.2);
draw_set_color(c_black)
draw_rectangle(oCamera.X, oCamera.Y, oCamera.X + CAM_W - 1, oCamera.Y + CAM_H - 1, false);

draw_set_alpha(Alpha);
draw_set_color(c_white);

var _Lift = NovaCompanion_Rise() ? (1 - NovaCompanion_Lift()) * CAM_H : 0;
draw_sprite_stretched(sprite_index, 0, FrameX, FrameY + _Lift, FrameSize, FrameSize);


if(global.MapHidden){
	draw_set_alpha(1);
	exit;
}

draw_sprite_ext(MapSprite, 0, MapX, MapY + _Lift, MapScale, MapScale, 0, c_white, Alpha);
if(NovaParty_IsOn()) NovaMap_DrawFriends(_Lift);

if(NovaOutfit_Wearing()){
	var _HereX = (oLink.House_Inside ? oLink.House_OldX : oLink.x) / 8;
	var _HereY = (oLink.House_Inside ? oLink.House_OldY : oLink.y) / 8 + 12;
	draw_sprite_ext(NovaPartyLook_Head(beyond_party_now()), 0, MapX + _HereX * MapScale, MapY + _Lift + _HereY * MapScale, MapScale, MapScale, 0, c_white, abs(dsin(LinkAlpha)) * Alpha);
}else draw_sprite_ext(LinkSprite, 0, MapX, MapY + _Lift, MapScale, MapScale, 0, c_white, abs(dsin(LinkAlpha)) * Alpha);

draw_set_alpha(1);
