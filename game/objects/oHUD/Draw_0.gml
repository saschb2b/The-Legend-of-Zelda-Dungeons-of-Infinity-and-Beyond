if(global.Level.Index == DungeonLevel.Start && instance_exists(oIntro)){
	MainAlpha = NovaHD_On() ? NovaHUD_Opens() : 1 - oIntro.DarkScreenAlpha;
}


draw_set_color(c_white);
draw_set_alpha(MainAlpha);

if(ShowLevelName && !NovaHD_On()){ //NovaPlace.gml has it for the HD-2D picture
	draw_set_halign(fa_center);
	draw_set_font(global.Font_Blue);
	draw_set_alpha(ShowLevelName_Alpha);
	draw_text(oCamera.X + 128, oCamera.Y + 100, global.DungeonNames[global.Level.Index]);
	draw_set_alpha(1);
}


draw_set_halign(fa_left);
draw_set_font(global.FontNumbers);


if(!NovaSides_AreOpen()) exit;


//Hearts, magic, the item in hand and the counters are in the strip over the picture, see NovaHUD_Draw

//Attack / Defense
draw_sprite(sHUD_Icon_Attack, 0, MainSide + 7, 80);
draw_sprite(sHUD_Icon_Defense, 0, MainSide + 38, 80);
draw_set_color(AttackColor);
draw_text(MainSide + 20, 82, string(oLink.AttackPoints));
draw_set_color(DefenseColor);
draw_text(MainSide + 51, 82, string(oLink.DefensePoints));
draw_set_color(c_white);

draw_sprite(sHUD_Side1, 0, MainSide + 3, 92);
draw_sprite(sHUD_Side2, 0, MapSide + 2, 2);


//1st row

//Sword
draw_sprite(sHUD_Sword, global.Inventory.ItemData[ItemClass.Sword].Index + 1, SwordX, SwordY);

//Tunic
draw_sprite(sHUD_Tunic, max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0), TunicX, TunicY);

//Shield
draw_sprite(sHUD_Shield, global.Inventory.ItemData[ItemClass.Shield].Index + 1, ShieldX, ShieldY);

//2nd row


//Map
draw_sprite(sHUD_Map, DrawMap ? 1 : 0, MapItemX, MapItemY);

//Compass
draw_sprite(sHUD_Compass, DrawCompass ? 1 : 0, CompassX, CompassY);

//Gloves
draw_sprite(sHUD_Gloves, global.Inventory.ItemData[ItemClass.Gloves].Index + 1, GlovesX, GlovesY);

//3rd row

//Moon Pearl
draw_sprite(sHUD_MoonPearl, global.Inventory.ItemData[ItemClass.MoonPearl].Owns[0] ? (global.Level.SwitchBlock_ActiveColor + 1) : 0, MoonPearlX, MoonPearlY);

//Master Key
draw_sprite(sHUD_MasterKey, global.Inventory.ItemData[ItemClass.MasterKey].Owns[0] ? 1 : 0, MasterKeyX, MasterKeyY);

//Lamp
draw_sprite(sHUD_Lamp, global.Inventory.ItemData[ItemClass.Lamp].Index + 1, LampX, LampY);


//Pendents
for(var i = 0; i < PendantCount; i++)
	draw_sprite((global.Inventory.ItemData[ItemClass.Pendant].Owns[i] ? sHUD_Pendents : sHUD_Pendents_Grey), i, oHUD.PendantsX[i], oHUD.PendantsY[i]);


//Crystals
for(var i = 0; i < 3; i++){
	draw_sprite(sHUD_Crystal, ShowCrystals && i <= oHUD.BossesDefeated - 1 ? 1 : 0, CrystalsX[i], CrystalsY);
}

//Dungeon Icons

for(var i = oHUD.BossesDefeated; i < 3; i++){
	draw_sprite(sHUD_DungeonIcons, 0, oHUD.DungeonIconsX, oHUD.DungeonIconsY[i]);
}

draw_sprite(sHUD_DungeonIcons, 1, oHUD.DungeonIconsX, oHUD.DungeonIconsY[3]); //Village
draw_sprite(sHUD_DungeonIcons, 2, oHUD.DungeonIconsX, oHUD.DungeonIconsY[4]); //Mines
//Saves
for(var i = 5; i <= 9; i++){
	draw_sprite(sHUD_DungeonIcons, 3, oHUD.DungeonIconsX_Save, oHUD.DungeonIconsY[i]);
}

//Dungeon Link
draw_sprite(NovaOutfit_Pose(beyond_party_now(), global.LinkSpr_DungeonIcon), 0, DungeonLinkX, DungeonLinkY);

//small map
if(!global.MapHidden){

	if(DrawMap) draw_sprite_ext(global.Level.Map_Sprite_All, 0, SmallMapX, SmallMapY, 0.25, 0.25, 0, c_white, MainAlpha);

	draw_sprite_ext(global.Level.Map_Sprite_Explored, 0, SmallMapX, SmallMapY, 0.25, 0.25, 0, c_white, MainAlpha);

	if(DrawCompass){
		draw_sprite_ext(global.Level.Map_Sprite_Doors_Explored, 0, SmallMapX, SmallMapY, 0.25, 0.25, 0, c_white, MainAlpha);
		if(DrawMap) draw_sprite_ext(global.Level.Map_Sprite_Doors_All, 0, SmallMapX, SmallMapY, 0.25, 0.25, 0, c_white, MainAlpha);
	}

	//Small map Link
	draw_sprite(sLinkMap, 0, SmallMapX + Map_GetCoordinate_Small(oLink.House_Inside ? oLink.House_OldX : oLink.x) - 0.5, SmallMapY + Map_GetCoordinate_Small(oLink.House_Inside ? oLink.House_OldY :oLink.y) - 0.5);

}

draw_set_alpha(1);

with(oAghanim_End){

	if(Exiting){
		draw_set_alpha(ExitFade);
		draw_set_color(0);
		draw_rectangle(oHUD.HUD_Left, 0, 0, CAM_H, false);
	}

	draw_set_alpha(1);
	draw_set_color(#FFFFFF);
}
