var _Pos = NovaHD_Beside(oLink.x + 3, PendantAni_Y - 7);
var _Explosion = instance_create_depth(_Pos[0], _Pos[1], depth - 20, oPotExplosion);
_Explosion.PaletteIndex = 0;
audio_play_sound(Sound_PotShatter, 1, false);
PendantAni = false;
Inventory_DeleteItemIndex(ItemClass.Pendant, Pendant.Revival);
alarm[9] = 80;
