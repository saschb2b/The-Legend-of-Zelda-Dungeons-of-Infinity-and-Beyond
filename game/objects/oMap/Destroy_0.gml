sprite_delete(MapSprite);
sprite_delete(LinkSprite);
NovaMap_FreeSheet();
NovaUI_FreeBackdrop();
global.MapInst = noone;
global.Paused = false;
with(oLink) UpdateState(LinkState.Standing);

input_clear_momentary(true); //the press that closed it must not do something in the game as well
