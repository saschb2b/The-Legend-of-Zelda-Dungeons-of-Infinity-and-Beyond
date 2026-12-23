//The version and what to press stand in the lower corners, both on one line
var _Left = camera_get_view_x(view_camera[0]) + 21;
var _Right = _Left + camera_get_view_width(view_camera[0]) - 42;

NovaVersion_Draw(_Left, 210, _Brightness, #B8BCD0);

if(AllowStart){
	draw_set_font(global.MenuFont_Innactive);
	var _Binding = NovaConfirmBinding();
	NovaPromptDraw(_Binding, "Begin", _Right - NovaPromptWidth(_Binding, "Begin", 0.75, 12), 210, 0.75, 0.75, 12);
}
