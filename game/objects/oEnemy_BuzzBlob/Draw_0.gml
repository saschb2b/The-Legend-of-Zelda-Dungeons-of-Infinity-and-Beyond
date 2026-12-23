Enemy_DrawShadow();

Enemy_PixelRender(State == EnemyState.Shock, sEnemy_BuzzBlob_Palette, ShockPal);

draw_self();

shader_reset();

Obj_DrawInWater();
