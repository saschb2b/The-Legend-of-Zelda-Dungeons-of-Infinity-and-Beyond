//The HD-2D view belongs to the engine, which puts functions of its own in the place of these when the view is on.
//The ones here describe the flat picture.

function NovaHD_Native(){ return false; }
function NovaHD_On(){ return false; }

//How the view goes through doors indoors. Both players use this choice, also when the picture splits.
function NovaHD_Between(way) { global.NovaRoomMotion = way; } // 0 slide, 1 fade, 2 fly

//Whether the view gives threads in a carpet light of their own
function NovaHD_Shines(){ return false; }

//Whether the view can also be seen from behind Link on this device
function NovaHD_Follows(){ return false; }

//Whether that would be less than 60 pictures a second in the second lowest quality, as far as this device has been measured
function NovaHD_Strains(){ return 0; }

//Where the picture shows a point of the room, in pixels of the game, and how large something is there
function NovaHD_Point(X, Y){ return [X - oCamera.X, Y - oCamera.Y, 1]; }

//Moves Link in a screen effect to where the view shows him
function NovaHD_Follow(X, Y){ return matrix_build_identity(); }

//Around something that is drawn over the finished picture beside a point of the room
function NovaHD_Shift(X, Y){}
function NovaHD_Unshift(){}

//Around what is written over the finished picture beside something in the room. On a display that is faster than the game it goes with that in the pictures
//between two steps. `Whose` and `Which` tell it from the others, the rest is its box in pixels of the window
function NovaHD_Tie(Whose, Which, X, Y, Width, Height){}
function NovaHD_Untie(){}

//Where such a picture beside Link shows a point
function NovaHD_Beside(X, Y){ return [X, Y]; }

//What has come over the forest since the last step of the fireworks at New Year: the number of a sound, how loud and how high it is, or undefined. `Time` is
//the clock of the title's place, undefined in the game
function NovaHD_Heard(Time){ return undefined; }

//Whether a piece of something broken has met the floor in this step: the number of a sound, how loud and how high it is, or undefined
function NovaHD_Lands(){ return undefined; }

//From which side the eye sees somebody at a place of the room who calls this: 0 from the south, as the game draws everybody, 1 from the west, 2 from the
//north, 3 from the east
function NovaHD_Quarter(X, Y){ return 0; }

//How far the eye behind Link should turn to the right to see him better, or to the left below 0, in degrees: something hides him from there, or will soon do so
function NovaHD_Dodge(){ return 0; }

//Whether a wall of the room or a house stands between the eye behind Link and what is at a place. The game's own eye looks over all of them
function NovaHD_Hides(X, Y){ return false; }

//How much one sees of a place on the floor, from 0 to 1: in a dark room only what a light reaches
function NovaHD_Shown(X, Y){ return 1; }

//Something comes at Link from there, and is so near by now, from 0 to 1. If the eye behind him does not see it, its shadow falls into the picture on that side, or
//its light if it burns
function NovaHD_Strikes(Whose, X, Y, Near, Burns){}

//How hard one hears it rain where Link is, from 0 to 1. The first night has rain of its own, and this is that of the village (NovaShower.gml)
function NovaHD_Rain(){ return 0; }

//How much one hears of the distant trees, nearby leaves, grass and ground, in that order.
function NovaHD_RainMix(Time){ return [1, 1, 1, 1]; }

//Whether the water of the storm begins to come down into the sewers just now, or undefined where nobody hears it: on every other floor, and beside a boss
function NovaHD_Roars(){ return undefined; }

//How far Link has walked on the stair between two floors, which only the view shows. Below 0 if it leads down to the left, 0 if he is not there
function NovaHD_Stair(){ return 0; }

//How large the flame is in the lantern at Link's belt, from 0 to 1. Where his lamp gives no light it is turned down to 0
function NovaHD_Lantern(){ return 0; }

//Whether the game stands still after this picture. In two moments the view wants to be seen for longer than the game has time for: on that stair, and
//in the night in the tent. Nothing may cover it there
function NovaHD_Lingers(){ return false; }

//How much of the light at the edges of the picture goes on beside it, or above and below it, from 0 to 1. Only the view takes any of it away
function NovaHD_LightBeside(IsBeside){ return 1; }

//Draws what the window shows around the picture of the game, over the whole window. False if there is nothing of it
function NovaHD_DrawAround(X, Y, Width, Height){ return false; }

//Whether the window shows more of the world around the picture of the game. Not where the device has no time for that, and not at 4:3, where
//there is no room for it. Before the game begins: whether a window with room for it would
function NovaHD_GoesOn(){ return false; }

//From now on what is drawn goes on behind the buttons of a touch screen, or no longer. Every place keeps its coordinates. Answers how many pixels
//of the window lie above and below the part that scripts have
function NovaHD_GoBeyond(On){ return [0, 0]; }

//In every picture in which a page covers the rooms. There nobody feels it if one comes a little late, so the program gets more of them ready.
//Still more if nobody sees anything of it at all
function NovaHD_Rest(IsDark = false){}

//Gives a surface for the finished picture as many pixels as that has in the window. It is empty then if their number was another one
function NovaHD_Fit(Surface){}

//Link on that stair, instead of what he does in his room
function NovaHD_DrawOnStair(){
	var Walked = NovaHD_Stair();
	if(Walked == 0) return false;
	var Picture = floor(abs(Walked) / 3.6) + 3 * beyond_party_now(); //two of them don't walk in step
	Link_PixelRender();
	draw_sprite(Walked > 0 ? global.LinkSpr_Walk_Right : global.LinkSpr_Walk_Left, Picture, x, y);
	shader_reset();
	NovaLantern_Draw(false, LinkState.Walking, Walked > 0 ? RIGHT : LEFT, Picture);
	return true;
}

//In a warp or under a shock the picture falls into large squares, and Link is drawn over them. In this view the lens does that, and he stays in his room
function NovaHD_DrawInMosaic(){
	if(!global.MosaicDo || !NovaHD_On()) return false;
	draw_sprite(sShadow_Large, 0, x, y);
	if(Cape) return true;

	var IsShock = oRender.Mosaic_Type == MosaicType.Shock;
	var Image = floor(image_index);
	var ShieldIndex = global.Inventory.ItemData[ItemClass.Shield].Index;
	var HasShield = !IsShock && ShieldIndex >= 0 && ItemHolding == noone;
	var HasSword = IsShock && ShockDrawSword;
	if(HasShield){
		ShieldDir = Facing;
		var ShieldX = x + ShieldOffsetX[LinkState.Standing][Facing][0];
		var ShieldY = y + ShieldOffsetY[LinkState.Standing][Facing][0];
	}
	if(HasSword) var Sword = asset_get_index("sSword" + string(global.Inventory.ItemData[ItemClass.Sword].Index) + "_Shock");

	NovaLantern_Draw(true);
	if(HasSword && Facing == UP) draw_sprite(Sword, Image, x, y - 16);
	if(HasShield && Facing == UP) draw_sprite(ShieldSprite[ShieldIndex][UP], 0, ShieldX, ShieldY);
	if(IsShock){
		var _Palette = NovaOutfit_Palette(PaletteSpr);
		PixelRender(Lighting, Lighting, _Palette != noone, _Palette, NovaPartyLook_Column(), image_index > 1, KB_In);
	}else Link_PixelRender();
	draw_sprite(sprite_index, image_index, x, y);
	shader_reset();
	NovaLantern_Draw(false);
	if(HasShield && Facing != UP) draw_sprite(ShieldSprite[ShieldIndex][Facing], 0, ShieldX, ShieldY);
	if(HasSword){
		switch(Facing){
			case LEFT: draw_sprite_ext(Sword, Image, x - 8, y - 5, 1, 1, 90, c_white, 1); break;
			case RIGHT: draw_sprite_ext(Sword, Image, x + 8, y - 5, 1, -1, 90, c_white, 1); break;
			case DOWN: draw_sprite_ext(Sword, Image, x, y + 2, 1, -1, 0, c_white, 1); break;
		}
	}
	return true;
}

//Around something that covers the whole picture
function NovaHD_Cover(){}
function NovaHD_Uncover(){}
