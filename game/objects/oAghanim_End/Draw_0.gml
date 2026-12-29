if(NovaHD_On()) exit; //the light goes out in its own way there, and NovaEnd.gml draws the end

draw_set_alpha(BlackoutFade);
draw_set_color(0);
draw_rectangle(oCamera.X, oCamera.Y, oCamera.X2, oCamera.Y2, false);

draw_set_alpha(1);
draw_set_color(#FFFFFF);

if(EndGraphics){

	var _LinkX = oCamera.X + oCamera.W_2 - 1;
	var _LinkY = oCamera.Y + oCamera.H_2 - 1;
	var _Aside = NovaParty_IsOn() ? 9 : 0;
	var _Beside = [-1, 1, -2.7, 2.7];
	for(var i = NovaPartyMost - 1; i > 0; i--) if(NovaParty_Has(i)) draw_sprite(NovaPartyLook_Winner(i), 0, _LinkX + _Aside * _Beside[i], _LinkY);
	if(!NovaOwn_DrawFlat(_LinkX - _Aside, _LinkY, true, global.LinkSpr_HoldingItem2, 0)) draw_sprite(global.LinkSpr_HoldingItem2, 0, _LinkX - _Aside, _LinkY);
	draw_sprite(sTriforce, 0, _LinkX, _LinkY - 19);

	draw_set_font(global.MenuFont);
	draw_set_halign(fa_center);
	var _x = oCamera.X + 128;
	var _y = oCamera.Y + 24;
	var _Thanks = string_split(_Aside > 0 ? Say("play.end.thanks_both") : Say("play.end.thanks"), "\n"), _Peace = string_split(Say("play.end.peace"), "\n");
	for(var i = 0; i < array_length(_Thanks); i++) draw_text(_x, _y + i * 16, _Thanks[i]);
	_y += 96;
	for(var i = 0; i < array_length(_Peace); i++) draw_text(_x, _y + i * 16, _Peace[i]);
	_y += 32;
	draw_text(_x, _y, Say("play.end.the_end_flat")); _y+=32;

	draw_text(_x, _y, Say("play.end.time", {time: Time_Str(global.Time_PlayingTotalEnd)}));

	draw_set_alpha(EndGraphicsFade);
	draw_set_color(0);
	draw_rectangle(oCamera.X, oCamera.Y, oCamera.X2, oCamera.Y2, false);

}

if(Exiting){
	draw_set_alpha(ExitFade);
	draw_set_color(0);
	draw_rectangle(oCamera.X, oCamera.Y, oCamera.X2, oCamera.Y2, false);
}

draw_set_alpha(1);
draw_set_color(#FFFFFF);
