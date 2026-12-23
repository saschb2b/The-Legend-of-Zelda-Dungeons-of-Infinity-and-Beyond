NovaHD_Shift(oLink.x, oLink.y);

for(var i = 0; i < 4; i++){
	draw_sprite(BeamSprite, i, BeamPosX[i], BeamPosY[i]);
}

NovaHD_Unshift();
