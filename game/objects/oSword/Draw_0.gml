if(NovaOwn_IsFlat()) exit;
PixelRender(oLink.Lighting, oLink.Lighting, false, noone, 0, false, 0);
if(!NovaThird_DrawSword()) draw_self();
shader_reset();

//draw_circle(oLink.x, oLink.y - 6, 24, true);
