depth = -1000;

Alpha = 0;
AlphaSpeed = 0.18;
NovaOpened = current_time;

Open = true;
Close = false;

FrameSize = 188;
MapScale = (FrameSize - 12) / 256;
FrameX = oCamera.X + (CAM_W - FrameSize) / 2;
FrameY = oCamera.Y + 6;
MapX = FrameX + 6;
MapY = FrameY + 6;

LinkAlpha = 0;

global.Paused = true;

audio_play_sound(Sound_Map, 1, false);

if(!surface_exists(global.MapSurface)) global.MapSurface = surface_create(256, 256);

surface_set_target(global.MapSurface);
draw_clear_alpha(c_black, 0.0);

var _DirectionPendant = Pendant_Check(Pendant.Direction);
var _MapOwned = global.Inventory.ItemData[ItemClass.Map].Owns[0] || _DirectionPendant || oLink.StandingOnMap;
var _CompassOwned = global.Inventory.ItemData[ItemClass.Compass].Owns[0] || _DirectionPendant || oLink.StandingOnCompass;

if(_MapOwned) draw_sprite(global.Level.Map_Sprite_All, 0, 0, 0);
draw_sprite(global.Level.Map_Sprite_Explored, 0, 0, 0);

if(_CompassOwned){
	draw_sprite(global.Level.Map_Sprite_Doors_Explored, 0, 0, 0);

	if(_MapOwned) draw_sprite(global.Level.Map_Sprite_Doors_All, 0, 0, 0);
}


//icons
NovaMap_Init(_MapOwned, _CompassOwned);
for(var i = 0; i < array_length(Symbols); i++) draw_sprite(Symbols[i].sprite, Symbols[i].frame, Symbols[i].x, Symbols[i].y);

MapSprite = sprite_create_from_surface(global.MapSurface, 0, 0, 256, 256, false, false, 0, 0);

draw_clear_alpha(c_black, 0.0);
// The map sprite can go into a copy of the game. Keep this marker ordinary and draw the visitor's choice on top at draw time.
draw_sprite(NovaPartyLook_Painted("head", global.LinkSpr_MapIcon, beyond_party_now()), 0, (oLink.House_Inside ? oLink.House_OldX : oLink.x) / 8, ((oLink.House_Inside ? oLink.House_OldY : oLink.y) / 8) + 12);
LinkSprite = sprite_create_from_surface(global.MapSurface, 0, 0, 256, 256, false, false, 0, 0);

surface_reset_target();
