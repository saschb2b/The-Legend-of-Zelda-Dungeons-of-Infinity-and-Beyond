// The same places as the solid table. Three pixels of the large sheet for one on the ice.
function NovaIce_DrawLarge() {
    draw_sprite(sNovaIce_Large, 0, 128, 112);
    NovaIce_DrawPlay(128, 112, 3);
}

function NovaIce_DrawPlay(cx, cy, scale) {
    var aim_x = Watch == 0 ? DiscX - 0.7 : Watch * 50, aim_y = Watch == 0 ? DiscY - 4.7 : 0;
    var far = max(1, sqrt(aim_x * aim_x + aim_y * aim_y));
    draw_set_color(#20152C);
    draw_circle(cx + (0.7 + 0.6 * aim_x / far) * scale, cy + (4.7 + 0.6 * aim_y / far) * scale, scale * 0.8, false);
    var count = array_length(Track);
    draw_set_color(c_white);
    for (var i = 1; i < count; i++) {
        draw_set_alpha(0.7 * i / 30);
        draw_line(cx + scale * Track[i - 1][0], cy + scale * Track[i - 1][1], cx + scale * Track[i][0], cy + scale * Track[i][1]);
    }
    draw_set_alpha(1);
    for (var side = -1; side <= 1; side += 2) {
        for (var i = 0; i < 5; i++) {
            var on = i < (side < 0 ? West : East);
            if (Winner == side && Cheers < 60 && global.NovaFlashes >= 5) on = i == Cheers div 12;
            draw_set_color(on ? (side < 0 ? NovaPartyGreen : NovaPartyRed) : #30243C);
            draw_circle(cx + side * (26 - i * 3.6) * scale, cy - 18 * scale, scale, false);
        }
    }
    for (var i = 0; i < array_length(Blocks); i++) {
        var b = Blocks[i];
        if (!b.Ready) continue;
        var px = cx + b.X * scale, py = cy + b.Y * scale;
        draw_set_color(NovaPartyLook_Colour(b.Colour));
        draw_circle(px, py, 3 * scale, false);
        draw_set_color(#CA895D);
        draw_circle(px, py, 1.8 * scale, false);
        for (var k = 0; k < scale; k++) draw_line(px, py + k, cx + b.Side * (scale == 1 ? 44 : 41) * scale, cy + b.Hand * scale + k);
    }
    var lifted = Winner != 0 && Cheers >= 26 && scale > 1;
    var dx = cx + (lifted ? Winner * 34 : DiscX) * scale, dy = cy + (lifted ? -6 : DiscY - Lift) * scale;
    draw_set_color(#251D35);
    draw_circle(dx, dy, 2.7 * scale, false);
    draw_set_color(#FAD476);
    draw_circle(dx, dy, 1.5 * scale, true);
    draw_circle(dx, dy, 0.55 * scale, false);
    draw_set_color(c_white);
}

function NovaIce_AddPrompts(prompts) {
    if (!NovaPlay_Plays(oNovaIce)) return;
    var pointer = NovaPlay_FingerState().pointer;
    if (pointer >= 0 && device_mouse_check_button(pointer, mb_left)) {
        draw_set_alpha(0.35);
        draw_set_color(c_white);
        draw_circle(device_mouse_x_to_gui(pointer), device_mouse_y_to_gui(pointer), display_get_gui_height() * 0.035, true);
        draw_set_alpha(1);
    }
    if (NovaHD_On()) NovaTouch_Need([NovaVerb_Confirm, NovaVerb_Back]);
    if (oNovaIce.Cheers > 95) NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, Say("arcade.do.again"));
    NovaArcade_AddPrompt(prompts, NovaVerb_Back, Say("arcade.do.leave"));
}
