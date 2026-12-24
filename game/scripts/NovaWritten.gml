// What somebody has written is read from what it is written on: a sign from wood, a gravestone from stone, a book or a letter from
// parchment. Glass is for what is said. All of them have the place, the size and the rhythm of a message (NovaMessage.gml).
// engine/tools/written_pictures.py paints wood and stone, shd_NovaWritten lays them into a box of any height with the corners of the glass.
// The parchment and its ink are those of the whole game (NovaParchment.gml).
// They lie in the light of the place: in dark rooms they are less bright, and stone has the tone of the stone that is read. When a message
// opens, shd_NovaWrittenLight works that out from the picture behind it, as the only pixel of a surface.

enum NovaWritten { Not, Wood, Stone, Paper }

#macro NovaWrittenHeight 66 // of a picture in units

// What a page of a message stands on
function NovaWritten_On(message, name) {
    if (name == "Pezo's letter") return NovaWritten.Paper;
    var speaker = message.speaker;
    // The game sets signs and notices in the middle, and the first words of the story. "Out of Order" hangs on a machine
    if (!instance_exists(speaker)) return message.box.CenterText && !instance_exists(oIntro) ? NovaWritten.Paper : NovaWritten.Not;
    if (speaker.object_index != oSign) return NovaWritten.Not;
    // A sign that is hidden is the text of something else that stands there
    if (!speaker.Hidden) return NovaWritten.Wood;
    return string_pos("Book of", speaker.Dialogue) > 0 || string_pos("Codex", speaker.Dialogue) > 0 ? NovaWritten.Paper : NovaWritten.Stone;
}

// line: colour and opacity, parchment has none. light: how much it has of the tone of what is read and of the room, how bright it is in the
// dark and in the sun. ink: the letters, a heading, words that stand out, and how much light lies on the lower edge of what is carved
function NovaWritten_Looks() {
    static looks = [undefined,
        {line: [0.36, 0.20, 0.08, 0.55], light: [0, 0.25, 0.77, 0.98], ink: {colour: #200E04, title: #661804, key: #6A1A02, edge: 0.45}},
        {line: [0.16, 0.15, 0.14, 0.50], light: [0.75, 0, 0.74, 0.88], ink: {colour: #15110D, title: #15110D, key: #641C06, edge: 0.45}},
        {light: [0, 0.15, 0.96, 1.12], ink: NovaParchment_Ink()}];
    return looks;
}

function NovaWritten_Ink(on) { return on == NovaWritten.Not ? undefined : NovaWritten_Looks()[on].ink; }

// ---- The light of the place

// `thing` is what is read, if it stands in the room. Answers the surface with the one pixel, made if it is not there yet
function NovaWritten_TakeLight(surface, on, thing) {
    static u = {reach: shader_get_uniform(shd_NovaWrittenLight, "u_Reach"), light: shader_get_uniform(shd_NovaWrittenLight, "u_Light")};
    if (!surface_exists(surface)) surface = surface_create(1, 1);
    if (!surface_exists(oRender.NovaFrame)) return surface;
    var place = instance_exists(thing) ? NovaHD_Point(thing.x, thing.y) : [128, 112];
    var scale = surface_get_width(oRender.NovaFrame) / 256;
    // Its upper half, because the hero stands before it
    var left = clamp(place[0] - 6, 0, 244) * scale;
    var top = clamp(place[1] - 22, 0, 212) * scale;
    surface_set_target(surface);
    gpu_set_blendenable(false);
    shader_set(shd_NovaWrittenLight);
    shader_set_uniform_f(u.reach, 6 / 256, 6 / 224);
    shader_set_uniform_f_array(u.light, NovaWritten_Looks()[on].light);
    draw_surface_part_ext(oRender.NovaFrame, left, top, 12 * scale, 12 * scale, 0, 0, 1 / (12 * scale), 1 / (12 * scale), c_white, 1);
    shader_reset();
    gpu_set_blendenable(true);
    surface_reset_target();
    return surface;
}

// ---- Drawing

// `sheet` says which one of all parchments it is, `folds` how often it was folded. Their edges are worn off, so they are a little larger than
// a board
function NovaWritten_Draw(on, light, x, y, width, height, alpha, sheet, folds) {
    if (on == NovaWritten.Paper) {
        NovaParchment_DrawKept(x - 3, y - 2, width + 6, height + 4.5, sheet, {worn: 0.6, folds_x: folds, shade: 5}, alpha, light);
        return;
    }
    static u = {box: shader_get_uniform(shd_NovaWritten, "u_Box"), scale: shader_get_uniform(shd_NovaWritten, "u_Scale"),
        look: shader_get_uniform(shd_NovaWritten, "u_Look"), line: shader_get_uniform(shd_NovaWritten, "u_Line"),
        shape: shader_get_uniform(shd_NovaWritten, "u_Shape"), shade: shader_get_uniform(shd_NovaWritten, "u_Shade"),
        picture: shader_get_sampler_index(shd_NovaWritten, "u_Picture")};
    var ui = global.NovaUI;
    x = NovaUI_SnapX(x);
    y = NovaUI_SnapY(y);
    shader_set(shd_NovaWritten);
    texture_set_stage(u.picture, sprite_get_texture(sNovaWritten, on - 1));
    shader_set_uniform_f(u.box, x, y, x + width, y + height);
    shader_set_uniform_f(u.scale, ui.pixels);
    shader_set_uniform_f(u.look, ui.pixels, alpha * ui.alpha, (on - 1) / 2, 1 / 2);
    shader_set_uniform_f_array(u.line, NovaWritten_Looks()[on].line);
    shader_set_uniform_f(u.shape, 3.6, 1.9, 0.45, 5);
    shader_set_uniform_f(u.shade, 0.6, 1.5, NovaWrittenHeight);
    draw_surface_stretched_ext(light, x - 6, y - 6, width + 12, height + 13.5, c_white, 1);
    shader_reset();
}

// A heading and a line below it, where glass has the tag with the name
function NovaWritten_DrawHeading(on, x, y, width, text, alpha) {
    var ui = global.NovaUI;
    var ink = NovaWritten_Ink(on);
    ui.ink = ink;
    NovaUI_Text(x, y, text, 0.9, ink.title, 0, alpha);
    ui.ink = undefined;
    NovaUI_Fill(x, y + 14.2, width, max(0.45, 1 / ui.pixels), ink.colour, alpha * 0.45);
}

// Below the last line: an arrow while the text goes on, a diamond at its end. Of ink on parchment, cut into stone, of brass on wood
function NovaWritten_DrawMark(on, goes_on, x, y) {
    var breath = goes_on ? 0.5 + 0.5 * sin(current_time / 190) : 1;
    var metal = on == NovaWritten.Wood;
    var size = 8 / sprite_get_width(sNovaMark);
    draw_sprite_ext(sNovaMark, (on - 1) * 2 + (goes_on ? 0 : 1), x - 4, y - 4, size, size, 0, metal ? merge_color(#D8D0C8, c_white, breath) : c_white,
        (metal ? 1 : lerp(0.5, 1, breath)) * global.NovaUI.alpha);
}
