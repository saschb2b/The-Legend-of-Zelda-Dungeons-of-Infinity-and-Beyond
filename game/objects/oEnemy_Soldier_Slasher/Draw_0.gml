var NovaSeen = NovaThird_SoldierSide();
Enemy_PixelRender(true, sEnemy_Soldier_Palette, ColorIndex);

draw_sprite(sShadow_Large, 0, x, y);

draw_self();

if(NovaSeen == UP){
	NovaThird_SoldierWeapon(NovaSeen);
}

draw_sprite(HeadSpr, HeadIndex, x, y - 8);

if(NovaSeen == LEFT)	draw_sprite(sSoldierArm, 0, x, y - 6);
if(NovaSeen == RIGHT) draw_sprite(sSoldierArm_Mirrored, 0, x, y - 6);

if(NovaSeen != UP){
	NovaThird_SoldierWeapon(NovaSeen);
}

shader_reset();
