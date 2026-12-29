// The end of the adventure over the HD-2D picture. The view has left the last light on him and let it go out (view/staging_ending.cpp). Now
// he stands on a hill before the castle and holds up what all of it was for, and behind him the morning comes. oAghanim_End counts the
// steps: from EndGraphics on it shows its picture, lets nobody go on for 1000 of them and then waits for a button.

#macro NovaEnd_Horizon 142

global.NovaEnd = undefined;

// Hearts and counters go when the picture gets dark
function NovaEnd_Comes() { return instance_exists(oAghanim_End) && oAghanim_End.BlackoutFade > 0; }

// Whom the last words thank, in both views
function NovaEnd_Thanks() {
    var heroes = beyond_party_size();
    return heroes > 2 ? Say("play.end.thanks_all") : (heroes > 1 ? Say("play.end.thanks_both") : Say("play.end.thanks"));
}

function NovaEnd_Draw(layout) {
    if (!instance_exists(oAghanim_End) || !oAghanim_End.EndGraphics) return;
    if (global.NovaEnd == undefined) {
        global.NovaEnd = {dawn: shader_get_uniform(shd_NovaDawn, "u_Dawn"), place: shader_get_uniform(shd_NovaDawn, "u_Place"), next: NovaUI_NewMotion()};
    }
    var step = oAghanim_End.alarm[3] < 0 ? 1000 : 1000 - oAghanim_End.alarm[3];
    var dawn = NovaUI_Ease(step / 820);
    var strong = NovaUI_Ease(step / 90) * (1 + 0.05 * sin(current_time / 900));
    var scale = min(layout.stage_height / 240, layout.stage_width / 270);
    var more = (layout.stage_height / scale - 240) / 2; // above and below, where the picture is higher than it is wide
    var width = layout.screen_width / scale;            // the morning goes on beside the game's picture
    var left = -(layout.stage_left + layout.stage_width / 2) / scale;
    var top = -layout.stage_top / scale - more;
    NovaUI_Begin(layout.stage_left + layout.stage_width / 2, layout.stage_top + more * scale, scale);

    var stands = NovaEnd_Horizon + 16; // the origin of his picture, a little over his soles
    var shines = stands - 54;
    shader_set(shd_NovaDawn);
    shader_set_uniform_f(global.NovaEnd.dawn, dawn, strong, (current_time mod 628318) / 10000, global.NovaUI.pixels);
    shader_set_uniform_f(global.NovaEnd.place, 0, shines, NovaEnd_Horizon, width);
    draw_rectangle(left, top, left + width, top + layout.screen_height / scale, false);
    shader_reset();

    NovaEnd_DrawClouds(dawn);
    NovaEnd_DrawBirds(step);
    var colour = merge_color(#7078A8, c_white, clamp(strong, 0, 1));
    var aside = NovaParty_IsOn() ? 17 : 0; // two of them hold it, one at each corner, and the others stand beside these
    var beside = [-1, 1, -2.7, 2.7];
    for (var i = NovaPartyMost - 1; i > 0; i--) if (NovaParty_Has(i)) NovaUI_Sprite(NovaPartyLook_Winner(i), 0, aside * beside[i], stands, 2, 1, colour, 0.3);
    if (!NovaOwn_DrawWinner(-aside, stands, 2, colour, 0.3)) NovaUI_Sprite(global.LinkSpr_HoldingItem2, 0, -aside, stands, 2, 1, colour, 0.3);
    NovaEnd_DrawTriforce(0, stands - 38, 2);
    NovaEnd_DrawMotes(stands + 10, shines, strong);

    NovaEnd_Write(20, string_replace_all(NovaEnd_Thanks(), "\n", " "), step - 50, width - 18);
    NovaEnd_Write(37, string_replace_all(Say("play.end.peace"), "\n", " "), step - 270, width - 18);
    var written = step - 500;
    if (written > 0) {
        var end_width = NovaUI_HeadingWidth(Say("play.end.the_end"), 32);
        global.NovaUI.written = written < 100 ? -end_width / 2 - 20 + (end_width + 80) * written / 90 : NovaWhole;
        NovaUI_Heading(0, 185, Say("play.end.the_end"), 32, 0.5);
        global.NovaUI.written = NovaWhole;
        var line = NovaUI_EaseOut(clamp((written - 80) / 40, 0, 1));
        if (line > 0) NovaUI_Line(-end_width * 0.62 * line, 215, end_width * 1.24 * line);
        NovaUI_Text(0, 221, Say("play.end.time", {time: Time_Str(global.Time_PlayingTotalEnd)}), 0.85, NovaQuiet, 0.5, NovaUI_Ease((written - 130) / 60));
    }
    NovaUI_End();

    var next = NovaUI_Move(global.NovaEnd.next, oAghanim_End.AllowExit && !oAghanim_End.Exiting, 20);
    if (next > 0) NovaPrompt_DrawRow(layout, [{binding: NovaConfirmBinding(), label: Say("play.end.go_on")}], next, false, true);
    if (next > 0) NovaTouch_SetAside(NovaTouch.Pad); // a finger goes on wherever it comes down, also where a thumb steers
    var dark = max(oAghanim_End.EndGraphicsFade, oAghanim_End.ExitFade);
    draw_set_color(c_black);
    draw_set_alpha(NovaUI_Ease(dark));
    draw_rectangle(0, 0, layout.screen_width, layout.screen_height, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

// A line that is written from the left to the right
function NovaEnd_Write(y, words, step, room) {
    if (step <= 0) return;
    var size = NovaUI_Fitting(words, room, 1.15);
    var width = NovaUI_TextWidth(words, size);
    global.NovaUI.written = step < 110 ? -width / 2 + (width + 30) * step / 110 : NovaWhole;
    NovaUI_Text(0, y, words, size, NovaCream, 0.5);
    global.NovaUI.written = NovaWhole;
}

// Its middle is not black here: the light behind it shines through
function NovaEnd_DrawTriforce(x, y, scale) {
    var ui = global.NovaUI;
    var texture = sprite_get_texture(sTriforce, 0);
    var texel_x = texture_get_texel_width(texture);
    var texel_y = texture_get_texel_height(texture);
    x -= 13 * scale;
    y -= 25 * scale;
    shader_set(shd_NovaSprite);
    shader_set_uniform_f(ui.sprite_u.size, 1 / texel_x, 1 / texel_y);
    shader_set_uniform_f(ui.sprite_u.pixel, ui.pixels * scale, texel_x, texel_y);
    shader_set_uniform_f(ui.sprite_u.body, 1);
    draw_sprite_part_ext(sTriforce, 0, 0, 0, 26, 13, x, y, scale, scale, c_white, ui.alpha);
    for (var row = 13; row < 23; row++) {
        var left = 8 + (row - 13) div 2;
        draw_sprite_part_ext(sTriforce, 0, 0, row, left, 1, x, y + row * scale, scale, scale, c_white, ui.alpha);
        draw_sprite_part_ext(sTriforce, 0, 26 - left, row, left, 1, x + (26 - left) * scale, y + row * scale, scale, scale, c_white, ui.alpha);
    }
    draw_sprite_part_ext(sTriforce, 0, 0, 23, 26, 2, x, y + 23 * scale, scale, scale, c_white, ui.alpha);
    shader_reset();
}

// Thin ones that catch the morning from below
function NovaEnd_DrawClouds(dawn) {
    var clouds = [[-118, 88, 104, 6], [-60, 104, 88, 5], [-140, 112, 70, 4], [34, 72, 120, 6], [128, 60, 96, 5], [-20, 58, 80, 4], [140, 100, 66, 4],
        [-212, 92, 92, 5], [216, 82, 104, 5]];
    for (var i = 0; i < array_length(clouds); i++) {
        var cloud = clouds[i];
        var x = cloud[0] + 9 * sin(current_time / 31000 + i * 1.7);
        var colour = merge_color(#1C2448, merge_color(#C77F96, #FFC28C, cloud[1] / 112), dawn);
        NovaSoft_Draw(NovaSoft.Pool, x - cloud[2] / 2, cloud[1], cloud[2], cloud[3], colour, 0.26 + 0.22 * dawn);
        NovaSoft_Draw(NovaSoft.Pool, x - cloud[2] * 0.2, cloud[1] - 3, cloud[2] * 0.7, cloud[3] * 1.2, colour, 0.18 + 0.16 * dawn);
    }
}

// The first birds of the day, far away. They come from behind the castle and are gone when all is written
function NovaEnd_DrawBirds(step) {
    var birds = [[0, 0, 1], [-9, 5, 0.85], [-17, -3, 0.8], [-21, 8, 0.9], [-31, 2, 0.75]];
    var seen = NovaUI_Ease((step - 330) / 60) * (1 - NovaUI_Ease((step - 960) / 40));
    if (seen <= 0) return;
    draw_set_color(#2A1E3C);
    draw_set_alpha(0.75 * seen);
    for (var i = 0; i < array_length(birds); i++) {
        var bird = birds[i];
        var x = 112 - (step - 330) * 0.17 + bird[0] + 2 * sin(step / 70 + i * 1.9);
        var y = 96 - (step - 330) * 0.035 + bird[1] + 1.5 * sin(step / 47 + i * 2.3);
        // They beat their wings a few times and then glide
        var beats = max(0, sin(step / 58 + i * 1.3));
        var lift = 1.1 + 1.5 * beats * sin(step * 0.33 + i);
        var wide = 3.4 * bird[2];
        draw_triangle(x - wide, y - lift, x, y + 0.7, x, y - 0.35, false);
        draw_triangle(x + wide, y - lift, x, y + 0.7, x, y - 0.35, false);
    }
    draw_set_alpha(1);
    draw_set_color(c_white);
}

// Small lights go up from the grass
function NovaEnd_DrawMotes(from, to, strong) {
    for (var i = 0; i < 18; i++) {
        var life = frac(current_time / (7400 + i * 930) + i * 0.381);
        var x = (frac(i * 0.618) - 0.5) * 220 + 6 * sin(current_time / (1700 + i * 190) + i * 2.4);
        var size = 1.6 + 1.8 * frac(i * 0.77);
        NovaSoft_Draw(NovaSoft.Pool, x, lerp(from + 9, to - 30, life), size, size, #FFE7A8, clamp(0.8 * strong, 0, 1) * sin(life * pi));
    }
}
