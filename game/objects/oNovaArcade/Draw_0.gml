if (x + sprite_width / 2 < Floor.NearLeft || x - sprite_width / 2 > Floor.NearRight || y < Floor.NearTop || y - sprite_height > Floor.NearEnd) exit;
NovaArcade_DrawLit(sprite_index, image_index, x, y);
if (Kind.shine != -1) draw_sprite_ext(Kind.shine, Look * Kind.steps + Step, x, y, 1, 1, 0, c_white, Flickers ? NovaArcade_Flicker(Timer) : 1);
if (Floor.IsFlat && Kind.body == sNovaArcade_Stage) NovaArcade_DrawDancer();
