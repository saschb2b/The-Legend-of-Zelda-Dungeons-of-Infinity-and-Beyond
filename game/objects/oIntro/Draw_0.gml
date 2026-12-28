var _DrawLightning = !global.GlobalLighting && oLink.State != LinkState.Dead;

var _Strength = global.NovaFlashes / 10;
var _Cloud = _DrawLightning ? 1 : (alarm[1] < 0 ? 0 : max(0, 1 - alarm[1] / 30));
var _Light = (_DrawLightning ? _Strength : 0) + 0.055 * _Cloud * (1 - _Strength);

if(global.ChallengeOptions[ChallengeOption.Darkness] >= ChallengeOption_Darkness.AllDark && GLighting){

	if(_Light > 0){
		draw_set_color(#FFFFFF);
		draw_set_alpha(0.5 * _Light);
		draw_rectangle(oCamera.X, oCamera.Y, oCamera.X2, oCamera.Y2, false);
		draw_set_alpha(1);
	}
}else{

	draw_set_color(merge_color(#000030, c_white, _Light));
	draw_set_alpha(0.65);
	if(DrawDarkScreen) draw_rectangle(oCamera.X, oCamera.Y, oCamera.X2, oCamera.Y2, false);
	draw_set_alpha(1);

}


draw_set_color(#000000);
draw_set_alpha(DarkScreenAlpha);
if(DrawDarkScreen) draw_rectangle(oCamera.X, oCamera.Y, oCamera.X2, oCamera.Y2, false);
draw_set_alpha(1);
draw_set_color(#FFFFFF);
