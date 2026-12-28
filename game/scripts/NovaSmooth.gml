// Displays that are faster than the game: one row in Options > Display. The game has 60 steps a second whatever the display does. Between two of them such a
// display can show more pictures, in which everything that moves has got a part of its way (engine/view/between.h). They need more power, so Automatic
// saves that of a battery.
//
// There is no such picture of the flat view, so there the row has nothing to say.

global.NovaSmooth = {wish: 0, there: 0};  // wish: 0 automatic, 1 on, 2 off. there: what NovaWindow_Smooth said last

function NovaSmooth_Load() {
    global.NovaSmooth.wish = clamp(round(ini_read_real("Display", "SmoothMotion", 0)), 0, 2);
    NovaWindow_SetSmooth(global.NovaSmooth.wish);
}

function NovaSmooth_Choose(wish) {
    global.NovaSmooth.wish = wish;
    NovaWindow_SetSmooth(wish);
    NovaOption_Write("Display", "SmoothMotion", wish);
}

// 1: the display could show more pictures, 2: it does. Like the rows for HDR (NovaHDR_Look) this one only comes and goes between two steps
function NovaSmooth_Look() { global.NovaSmooth.there = NovaWindow_Smooth(); }
function NovaSmooth_Rows(complete) { return complete || (global.NovaHDView && global.NovaSmooth.there > 0) ? ["smooth_motion"] : []; }

// A rupee that swings to and fro in slow motion, with the pictures of it that came before: twice as many on the same way while there are more. `pictures`: so
// many for a step
function NovaSmooth_DrawSample(x, y, width, height, pictures = global.NovaSmooth.there == 2 ? 2 : 1) {
    var stage = NovaOptions_DrawStage(x, y, width, height);
    var time = floor(current_time / 220 * pictures) / pictures;
    var scale = 1.5, before = round(3 * pictures);
    var left = sprite_get_xoffset(sItem_Rupee) - sprite_get_width(sItem_Rupee) / 2, top = sprite_get_yoffset(sItem_Rupee) - sprite_get_height(sItem_Rupee);
    for (var i = before; i >= 0; i--) {
        var way = sin((time - i / pictures) * 0.42);
        var px = stage.x + 44 * way, py = stage.y - 8 - 20 * way * way;
        if (i == 0) NovaStage_Shade(px, stage.y, 20, 0.6);
        NovaUI_Sprite(sItem_Rupee, 0, px + left * scale, py + top * scale, scale, i == 0 ? 1 : 0.5 * (1 - i / (before + 1)), c_white, i == 0 ? 0.3 : 0);
    }
}
