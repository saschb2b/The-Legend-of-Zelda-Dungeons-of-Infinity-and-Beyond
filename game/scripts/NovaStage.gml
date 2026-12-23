// Soft light and shade, and the round stage of polished stone on which the menus show heroes and things.

enum NovaSoft {
    Ramp,  // from the left edge to nothing at the right one
    Pool,  // round, on the ground
    Cone   // falls from the middle of the upper edge
}

global.NovaStage = undefined;

function NovaStage_Init() {
    if (global.NovaStage != undefined) return;
    global.NovaStage = {area: shader_get_uniform(shd_NovaSoft, "u_Area"), tone: shader_get_uniform(shd_NovaSoft, "u_Tone"),
        kind: shader_get_uniform(shd_NovaSoft, "u_Kind"), middle: shader_get_uniform(shd_NovaStage, "u_Middle"),
        size: shader_get_uniform(shd_NovaStage, "u_Size"), light: shader_get_uniform(shd_NovaStage, "u_Light")};
}

function NovaSoft_Draw(kind, x, y, width, height, colour, alpha) {
    NovaStage_Init();
    var u = global.NovaStage;
    shader_set(shd_NovaSoft);
    shader_set_uniform_f(u.area, x, y, width, height);
    shader_set_uniform_f(u.tone, color_get_red(colour) / 255, color_get_green(colour) / 255, color_get_blue(colour) / 255, alpha * global.NovaUI.alpha);
    shader_set_uniform_f(u.kind, kind);
    draw_rectangle(x, y, x + width, y + height, false);
    shader_reset();
}

// Where something stands. (px, py) is the middle of the shade
function NovaStage_Shade(px, py, width, alpha = 0.6, flat = 0.36) {
    NovaSoft_Draw(NovaSoft.Pool, px - width / 2, py - width * flat / 2, width, width * flat, #050208, alpha);
}

// (px, py) is the middle of the upper side, `wide` and `deep` its whole size. The light falls (light_x, light_y) from there
function NovaStage_Draw(px, py, wide, deep, side, light_x, light_y, reach, light = 1) {
    NovaStage_Init();
    var u = global.NovaStage;
    shader_set(shd_NovaStage);
    shader_set_uniform_f(u.middle, px, py);
    shader_set_uniform_f(u.size, wide / 2, deep / 2, side, global.NovaUI.pixels);
    shader_set_uniform_f(u.light, light_x, light_y, reach, light);
    draw_set_alpha(global.NovaUI.alpha);
    draw_rectangle(px - wide / 2 - 11, py - deep / 2 - 11, px + wide / 2 + 11, py + deep / 2 + side + 12, false);
    draw_set_alpha(1);
    shader_reset();
}

// A faint cone from above with a few motes that sink through it
function NovaStage_Beam(px, top, ground, wide, alpha = 1, motes = 9) {
    NovaSoft_Draw(NovaSoft.Cone, px - wide / 2, top, wide, ground - top, #FFD898, 0.17 * alpha);
    for (var i = 0; i < motes; i++) {
        var fall = frac(current_time / (9000 + i * 1310) + i * 0.381);
        var swing = sin(current_time / (1500 + i * 170) + i * 2.4);
        var reach = wide * (0.10 + 0.30 * fall);
        var mote_x = px + (frac(i * 0.618) * 2 - 1) * reach + swing * 3;
        var mote_y = lerp(top + 6, ground - 2, fall);
        var size = 1.8 + 1.2 * frac(i * 0.77);
        NovaSoft_Draw(NovaSoft.Pool, mote_x, mote_y, size, size, #FFF0C8, alpha * 0.8 * sin(fall * pi));
    }
}
