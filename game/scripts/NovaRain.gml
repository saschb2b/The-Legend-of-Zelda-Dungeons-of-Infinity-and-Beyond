//Draws all drops or all splashes at once. Every one of them on its own would set the shader and all lights again.
//Called by each instance, the first one does the work. All of a kind are on the same layer, so only the floor makes a difference.
function NovaRain_Draw(){

	var _Kind = object_index;
	if(id != instance_find(_Kind, 0)) exit;

	var _Camera = view_camera[view_current];
	var _Left = camera_get_view_x(_Camera) - sprite_width;
	var _Top = camera_get_view_y(_Camera) - sprite_height;
	var _Right = _Left + camera_get_view_width(_Camera) + 2 * sprite_width;
	var _Bottom = _Top + camera_get_view_height(_Camera) + 2 * sprite_height;

	for(var _Upper = 0; _Upper < 2; _Upper++){

		var _Started = false;

		with(_Kind){
			if(!visible || (FloorLevel == UPPER) != _Upper) continue;
			if(x < _Left || x > _Right || y < _Top || y > _Bottom) continue;
			if(!_Started){
				PixelRender_Dim(true, true, false, noone, 0, false, []);
				_Started = true;
			}
			draw_self();
		}

		if(_Started) shader_reset();
	}

}
