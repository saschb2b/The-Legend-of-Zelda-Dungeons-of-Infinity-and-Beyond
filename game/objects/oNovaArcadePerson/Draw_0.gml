if (x < Floor.NearLeft - 16 || x > Floor.NearRight + 16 || y < Floor.NearTop || y > Floor.NearEnd + 32) exit;
var is_villager = Dress < NovaArcadeVillagers;
PixelRender(true, true, Dress != NovaDress.None, is_villager ? sNovaArcade_Dress : sNovaArcade_Dress_Players, (is_villager ? Dress : Dress - NovaArcadeVillagers) + 1, false, []);
if (Lift == 0) draw_sprite(sShadow_Large, 0, round(x), y - 1);
if (Looks > 0) NovaFair_DrawLooking(round(x) - sprite_xoffset, y - sprite_yoffset - round(Hop));
else draw_sprite(sprite_index, image_index, round(x), y - Lift - round(Hop));
if (Claps >= 0) draw_sprite(sNovaFair_Hands, Claps, round(x), y - 8 - round(Hop)); // with the skin of whoever claps
shader_reset();
if (Dress == NovaDress.Cook && sprite_index != Poses[0]) {
    PixelRender(true, true, false, noone, 0, false, []);
    draw_sprite(sNovaArcade_Pizza, 0, round(x) + (sprite_index == Poses[2] ? -7 : sprite_index == Poses[3] ? 7 : 0), y - 9);
    shader_reset();
}
