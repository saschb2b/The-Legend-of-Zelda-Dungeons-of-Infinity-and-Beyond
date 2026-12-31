if(NovaMessage_Shows()) exit; //the HD-2D picture has its own, see NovaMessage.gml

//Of two who play apart, only the device of whoever sees the box draws it. So this leaves x and y alone, which have to be the same on both
var _BoxX, _BoxY;
if(CameraExists){
	if(oCamera.RoomTransition != NONE || oLink.State == LinkState.AutoMove) exit;

	_BoxX = oCamera.X + ((CAM_W - DialogueBoxW) / 2);
	_BoxY = oCamera.Y + Y;

}else{

	_BoxX = camera_get_view_x(view_camera[0]) + ((camera_get_view_width(view_camera[0]) - DialogueBoxW) / 2);
	_BoxY = camera_get_view_y(view_camera[0]) + Y;
}


TextX = _BoxX + 7;
TextY = _BoxY + 7;

if(ShowBox) draw_sprite_stretched(sprite_index, image_index, _BoxX, _BoxY, DialogueBoxW, DialogueBoxH);

if(SurfaceH > 0){

	if(!surface_exists(Surface)) Surface = surface_create(SurfaceW, floor(SurfaceH));

	surface_set_target(Surface);
	draw_clear_alpha(c_black, 0.0);
	draw_set_color(TextColor);
	draw_set_font(global.Font_Blue);
	var DialogueLen = array_length(DialogueArray);

	var _X = 0;
	if(CenterText){
		draw_set_halign(fa_center);
		_X = BoxCenter - 2;
	}else{
		draw_set_halign(fa_left);
	}

	for(var i = 0; i < DialogueLen; i++){
		var _Y = SurfaceY + (i * 16);
		var _Right = !CenterText && beyond_right_to_left(DialogueArray[i]);
		draw_text(_Right ? max(0, SurfaceW - string_width(DialogueArray[i])) : _X, _Y, DialogueArray[i]);
	}

	//The answers in a row, an arrow before the one that is chosen (NovaAnswer.gml)
	var _Words = NovaAnswer_Words(ScriptCode), _Asks = array_length(_Words) > 0;
	if(_Asks){
		var _AnswersY = _Y + (DialogueLen mod 3 == 2 ? 16 : 24);
		var _Row = NovaAnswer_FlatRow(_Words, ScriptCode == DBScriptCode.Dialogue_ChessEnd ? 4 : 3);
		draw_set_halign(fa_center);
		beyond_draw_letters(BoxCenter, _AnswersY, _Row.text, 1);
		draw_text(BoxCenter + _Row.arrows[InputChoice], _AnswersY, chr(136));
	}

	surface_reset_target();

	//A finger on an answer, or on the text, which goes on (NovaTap.gml)
	if(_Asks) NovaTap_FlatReplies(_Row.edges, TextX + BoxCenter, TextY + _AnswersY);

	draw_surface(Surface, TextX, TextY);

	NovaTap_GoOn(NovaTap_RoomPlace(_BoxX, _BoxY, DialogueBoxW, DialogueBoxH));

}
