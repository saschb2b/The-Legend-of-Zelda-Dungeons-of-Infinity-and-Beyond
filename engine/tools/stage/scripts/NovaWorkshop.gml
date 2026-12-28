// The same sixteen-by-twenty-four figure as on the title screen, one
// game pixel per model unit. Draw it clear of the rotating model.
function NovaWorkshop_Labels() {
    var w = global.NovaWorkshopWidth, h = global.NovaWorkshopHeight;
    var zoom = global.NovaWorkshopScale;
    var left = floor(.90*w - 8*zoom), top = floor(global.NovaWorkshopFloor - 23*zoom);
    var sheet = global.LinkCharacterSpr[0];
    draw_sprite_part_ext(sheet, 0, 16, 32, 16, 16, left, top + 8*zoom, zoom, zoom, c_white, 1);
    draw_sprite_part_ext(sheet, 0, 32, 0, 16, 16, left, top, zoom, zoom, c_white, 1);
    var scale = min(w / 420, h / 220);
    NovaUI_Begin(0, 0, scale);
    var wide = w / scale, high = h / scale;
    NovaUI_Panel(3, high - 24, wide - 6, 21);
    var words = global.NovaWorkshopLine;
    var ink = global.NovaWorkshopWarning ? make_color_rgb(255,168,75) : make_color_rgb(145,233,165);
    NovaUI_Text(10, high - 19, words, NovaUI_Fitting(words, wide*.53, .85), ink);
    var keys = "Arrows turn   F6 view   F7 detail   F8 hour";
    NovaUI_Text(wide - 10, high - 18, keys, NovaUI_Fitting(keys, wide*.41, .72), NovaCream, 1);
    NovaUI_Text(wide*.5 + 10, 10, "Model workshop", 1);
    NovaUI_End();
}
