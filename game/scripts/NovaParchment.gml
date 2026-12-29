// The one parchment of the game, for all that is written or drawn on something: the map, a letter, a book, a notice. Worn, folded, lit by the
// place where one holds it, and each sheet is another one.
//
//   NovaParchment_Draw(x, y, width, height, sheet, look)   a sheet and its shade, in units of NovaUI.gml. `sheet` is a number: it has its
//                                                          own edge, stains and tears. `look` says what is different from
//                                                          NovaParchment_Look, {folds_x: 2} for example
//   NovaParchment_DrawKept(x, y, width, height, …)         the same for what is drawn in every picture, one sheet at a time. `light` may be
//                                                          a surface of one pixel, by which it is multiplied instead of the light of the
//                                                          area: 1.4 is white. It is looked at once, so what is new gets a new number
//   NovaParchment_BeginInk(), NovaParchment_EndInk()       NovaUI_Text and NovaUI_Heading between them write with ink, without a shade:
//                                                          NovaSepia, NovaSepiaRed for a heading, NovaSepiaPale for what is less important.
//                                                          Buttons are dark discs then
//
// A sheet is computed for every pixel, which is too much for every picture. So either all that lies on it is drawn with it into a surface
// (NovaUI_BeginSurface, _DrawSurface) and again only when something changes, or the sheet alone is kept. Paper does not grow: a kept one
// gets the size that it has in the end from its first picture on. Its edge is worn off up to 5 units deep, so writing begins 8 units inside.

#macro NovaSepia #2B190E
#macro NovaSepiaRed #7A2206
#macro NovaSepiaPale #4C3423

// What the light of each area does to a sheet that somebody holds in it. The hues are those of `key` in engine/view/mood.cpp, and little of
// them, so that ink is read as easily everywhere
global.NovaParchmentLights = [#FFF9E8, #F6F8FF, #F3F4FC, #F7F9FF, #FFF3EA, #F6FBF2, #FFEBC6, #FFF0D0, #FFF3D6, #F0F6FC, #FFDFC4, #F5F7FF, #F6EEFF, #FAEFFC];

global.NovaParchment = undefined;

function NovaParchment_Init() {
    if (global.NovaParchment != undefined) return;
    global.NovaParchment = {place: shader_get_uniform(shd_NovaParchment, "u_Place"), sheet: shader_get_uniform(shd_NovaParchment, "u_Sheet"),
        look: shader_get_uniform(shd_NovaParchment, "u_Look"), light: shader_get_uniform(shd_NovaParchment, "u_Light"),
        paint: shader_get_uniform(shd_NovaParchment, "u_Paint"), kept: -1, seen: ""};
}

function NovaParchment_Light() {
    var area = variable_global_exists("Level") ? global.Level[$ "Index"] : undefined; // before the first adventure there is none
    if (area == undefined) return c_white;
    return global.NovaParchmentLights[clamp(area, 0, array_length(global.NovaParchmentLights) - 1)];
}

// How worn its edge is and how far it is brown from there, how many folds it has beside and below each other, how far its shade reaches,
// the light that falls on it from the upper left, and what it is painted with
function NovaParchment_Look() { return {worn: 1, folds_x: 0, folds_y: 0, shade: 6, light: NovaParchment_Light(), paint: c_white, painted: 0}; }

function NovaParchment_Draw(x, y, width, height, sheet = 1, look = {}, alpha = 1) {
    NovaParchment_Init();
    var ui = global.NovaUI;
    var u = global.NovaParchment;
    var usual = NovaParchment_Look();
    var light = look[$ "light"] ?? usual.light;
    var paint = look[$ "paint"] ?? usual.paint;
    var reach = look[$ "shade"] ?? usual.shade;
    x = NovaUI_SnapX(x);
    y = NovaUI_SnapY(y);
    shader_set(shd_NovaParchment);
    shader_set_uniform_f(u.place, x, y);
    shader_set_uniform_f(u.sheet, width, height, ui.pixels, sheet);
    shader_set_uniform_f(u.look, look[$ "worn"] ?? usual.worn, look[$ "folds_x"] ?? usual.folds_x, look[$ "folds_y"] ?? usual.folds_y, reach);
    shader_set_uniform_f(u.light, color_get_red(light) / 255, color_get_green(light) / 255, color_get_blue(light) / 255, alpha * ui.alpha);
    shader_set_uniform_f(u.paint, color_get_red(paint) / 255, color_get_green(paint) / 255, color_get_blue(paint) / 255, look[$ "painted"] ?? usual.painted);
    draw_rectangle(x - reach, y - reach, x + width + reach * 1.3, y + height + reach * 1.5, false);
    shader_reset();
}

function NovaParchment_DrawKept(x, y, width, height, sheet = 1, look = {}, alpha = 1, light = -1) {
    NovaParchment_Init();
    var its = global.NovaParchment;
    var pixels = global.NovaUI.pixels;
    var margin = 12;
    var seen = string(round(width * pixels)) + "x" + string(round(height * pixels)) + "," + string(sheet) + "," + string(NovaParchment_Light());
    if (!surface_exists(its.kept) || its.seen != seen) {
        its.seen = seen;
        its.kept = NovaUI_BeginSurface(its.kept, ceil((width + 2 * margin) * pixels), ceil((height + 2 * margin) * pixels), margin * pixels, margin * pixels, pixels);
        if (surface_exists(light)) look.light = c_white;
        NovaParchment_Draw(0, 0, width, height, sheet, look);
        if (surface_exists(light)) {
            // These two together are twice the light, so 0.7 of it are the 1.4
            gpu_set_blendmode_ext_sepalpha(bm_dest_color, bm_src_color, bm_zero, bm_one);
            draw_surface_stretched_ext(light, -margin, -margin, width + 2 * margin, height + 2 * margin, make_color_rgb(178, 178, 178), 1);
        }
        NovaUI_EndSurface();
    }
    NovaUI_DrawSurface(its.kept, x - margin, y - margin, alpha * global.NovaUI.alpha);
}

function NovaParchment_Ink() { return {colour: NovaSepia, title: NovaSepiaRed, key: #7E2406, edge: 0}; }
function NovaParchment_BeginInk() { global.NovaUI.ink = NovaParchment_Ink(); }
function NovaParchment_EndInk() { global.NovaUI.ink = undefined; }
