// The flat picture has the puck and the bell in that of the tower
if (Floor.IsFlat && sprite_index != sNovaFair_Wing) exit;
if (x + 24 < Floor.NearLeft || x - 24 > Floor.NearRight || y < Floor.NearTop || y - 94 > Floor.NearEnd) exit;
NovaArcade_DrawLit(sprite_index, image_index, x, y);
// Lamps have their own light, whatever the hall has there. (With a colour the view does not take these paints for a drawing whose lines have to go away)
if (sprite_index == sNovaFair_Bell) draw_sprite_part_ext(sprite_index, image_index, 12, 0, 4, 2, x - sprite_xoffset + 12, y - sprite_yoffset, 1, 1, #FFFFFE, 1);
