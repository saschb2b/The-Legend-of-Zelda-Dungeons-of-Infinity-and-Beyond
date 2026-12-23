//Over the HD-2D picture he dozes in the rain, looks at whoever comes near, and moves his mouth when he speaks (NovaFrog.gml)
if(!NovaHD_On()){
	event_inherited();
	exit;
}

PixelRender(true, true, false, noone, 0, false, []);
draw_sprite(sShadow_Large, 0, x, y - 1);
NovaFrog_Draw();
shader_reset();
