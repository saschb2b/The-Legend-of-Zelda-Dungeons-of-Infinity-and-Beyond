Enemy_DrawShadow();

Enemy_PixelRender();

draw_self();

draw_sprite(HeadSpr, 6, x, y - 7);

shader_reset();

Obj_DrawInWater();
