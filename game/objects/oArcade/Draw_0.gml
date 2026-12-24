if(!NovaArcade_LightMachine()) exit;

draw_self();

draw_sprite(MiniScreen_Sprite, MiniScreen_SpriteIndex, MiniScreenX, MiniScreenY);

NovaArcade_LightScreen(-1);

shader_reset();
