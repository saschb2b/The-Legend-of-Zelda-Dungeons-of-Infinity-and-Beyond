// What all of our pages and everything over the HD-2D picture is made of: glass panels, letters, light.
//
// A page is laid out in units, as large as pixels of the game, but drawn in pixels of the screen, so lines are thin and letters sharp
// everywhere. The target needs the pixels of the screen for that: Draw GUI, or the view of the menus (NovaScreen.gml).
//
//   NovaUI_Begin(x, y, scale)         units of this size from here on
//   NovaUI_BeginPage(x, y, w, h)      a page of 400 x 300 units in this part of the screen
//   NovaUI_BeginOver()                the same page over the game, on a phone in the part that its buttons leave to that
//   NovaUI_BeginMenu()                the same page in the Draw events of the title and the main menu
//   NovaUI_BeginWorld(x, y, scale)    as NovaUI_Begin, for what stands in the room itself: its letters are smooth until the End
//   NovaUI_BeginPixels(x, y, pixels)  units of whole pixels of the screen, from a place in the units of now on
//   NovaUI_End()                      back to what was before
//   global.NovaUI.alpha               opacity of everything that follows, 1 after every Begin
//   global.NovaUI.more                how much higher than 300 units a page is (NovaMenuHigh.gml), 0 after every Begin
//   global.NovaUI.written             the leading edge of a line, writing is 1 to the right and -1 to the left
//   global.NovaUI.ink                 the colours of letters on something light (NovaWritten.gml), undefined on glass
//
//   NovaUI_Panel(x, y, w, h)          dark glass with a line of gold. NovaUI_Glass draws it in one of the other kinds
//   NovaUI_Button, _Slot, _Tab, _Bar  as their names say. What is chosen gets NovaUI_Cursor on top, whose corners glide there
//   NovaUI_Shade(x, y, w, h, reach)   a soft dark place, so that something can be read without a panel. In another colour it is light
//   NovaUI_Breath(x, y, w, size)      so little of it that nobody sees it, behind words that stand alone
//   NovaUI_Line(x, y, w)              a line with a diamond in its middle. NovaUI_LineDown(x, y, h) goes from above down
//   NovaUI_Arrow(x, y, size)          a triangle: something goes on there
//   NovaUI_Hearts, _Heart             hearts of glass
//   NovaUI_Sprite(sprite, frame, …)   a picture of the game as a small body with a shade
//   NovaUI_Backdrop(…)                the picture of the game, blurred and darkened, made once
//   NovaUI_BeginSurface, _DrawSurface something that rarely changes, drawn once
//   NovaUI_Text, _Paragraph, _Heading, _Glyph: NovaUIText.gml. What the buttons do: NovaHints.gml
//   NovaUI_Sample()                   all of it on one page (NovaUISample.gml)
//
// Sizes: text of size 1 has capitals of 11 units. Over the game a unit has at least 2 pixels, in menus 1.6, on the smallest screen of
// 640x480. Letters may not get smaller than 14 pixels there: size 0.65 over the game, 0.8 in menus.
// Between Begin and End pictures are filtered, so draw those of the game with NovaUI_Sprite. All of it leaves shaders and colours as
// draw_text and draw_sprite need them. engine/docs/INTERFACE.md has the rules for all that lies over the picture.

#macro NovaCream #F4EEE0
#macro NovaWhite #FFFCF0
#macro NovaQuiet #CEC6CE
#macro NovaKeyWord #FF9648
#macro NovaInk #140F1A
#macro NovaShade #08050E
#macro NovaWhole 100000

// The first two are the choices in Accessibility. Labels in the room always keep their own scale.
enum NovaLettering {Clear, Classic, World}

enum NovaGlass {
    Panel,   // a line of gold
    Plain,   // a line that nobody looks at
    Button,
    Chosen,  // the button or slot under the cursor
    Pressed, // the button under a finger
    Slot,
    Tag,     // around the thing in hand
    Name,    // of who speaks, on the edge of a panel
    Track,   // below a bar
    Meter,   // around one that has to be seen when it is empty
    Count
}

global.NovaUI = undefined;

function NovaUI_Uniforms(ui) {
    ui.letters_u = {size: shader_get_uniform(shd_NovaLetters, "u_Size"), pixel: shader_get_uniform(shd_NovaLetters, "u_Pixel"),
        written: shader_get_uniform(shd_NovaLetters, "u_Written")};
    ui.sprite_u = {size: shader_get_uniform(shd_NovaSprite, "u_Size"), pixel: shader_get_uniform(shd_NovaSprite, "u_Pixel"),
        body: shader_get_uniform(shd_NovaSprite, "u_Body")};
    ui.serif_edge = shader_get_uniform(shd_NovaSerif, "u_Edge");
    ui.serif_written = shader_get_uniform(shd_NovaSerif, "u_Written");
    ui.heart_edge = shader_get_uniform(shd_NovaHeart, "u_Edge");
    ui.glyph_step = shader_get_uniform(shd_NovaGlyph, "u_Step");
    ui.blur_step = shader_get_uniform(shd_NovaBlur, "u_Step");
    ui.panel = {box: shader_get_uniform(shd_NovaPanel, "u_Box"), scale: shader_get_uniform(shd_NovaPanel, "u_Scale"),
        look: shader_get_uniform(shd_NovaPanel, "u_Look"), glass: shader_get_uniform(shd_NovaPanel, "u_Glass"),
        line: shader_get_uniform(shd_NovaPanel, "u_Line"), shape: shader_get_uniform(shd_NovaPanel, "u_Shape"),
        shade: shader_get_uniform(shd_NovaPanel, "u_Shade")};
    ui.shade_u = {box: shader_get_uniform(shd_NovaShade, "u_Box"), reach: shader_get_uniform(shd_NovaShade, "u_Reach")};
    ui.light = {box: shader_get_uniform(shd_NovaLight, "u_Box"), scale: shader_get_uniform(shd_NovaLight, "u_Scale"),
        look: shader_get_uniform(shd_NovaLight, "u_Look"), colour: shader_get_uniform(shd_NovaLight, "u_Colour"),
        glow: shader_get_uniform(shd_NovaLight, "u_Glow")};
}

function NovaUI_Init() {
    if (global.NovaUI != undefined) return;
    var ui = {scale: 1, pixels: 1, x: 0, y: 0, more: 0, alpha: 1, written: NovaWhole, writing: 1, ink: undefined, lettering: NovaLettering.Classic, stack: [], backdrop: -1, backdrop_ends: false};
    ui.letters = font_add_letters(sNovaLetters, -5);
    ui.serif = font_add_letters(sNovaSerif, -20);
    ui.kerning = NovaUI_Kerning(NovaUI_SerifPairs());
    ui.heading = {letters: ui.serif, kerning: ui.kerning, bold: 0.12, shades: 1, drop: 0.03, known: {}};
    // Thin letters get lost over a picture. So these are a little bolder, and the shade lies all round them
    ui.smooth_letters = {letters: font_add_letters(sNovaSans, -20), kerning: NovaUI_Kerning(NovaUI_SansPairs()), bold: 0.3, shades: 2, drop: 0, known: {}};
    NovaUI_Uniforms(ui);
    // glass: colour and opacity. line: the same. shape: cut of the corners, distance of the line from the edge, its width, reach of the
    // shade. shade: opacity, how far down it falls, opacity of the weave, light along the line. sheen: light from above
    ui.glasses = array_create(NovaGlass.Count);
    ui.glasses[NovaGlass.Panel] = {glass: [0.078, 0.059, 0.102, 0.84], line: [0.973, 0.816, 0.376, 0.78], shape: [3.6, 1.4, 0.4, 5], shade: [0.6, 1.5, 0.035, 0.10], sheen: 0.045};
    ui.glasses[NovaGlass.Plain] = {glass: [0.078, 0.059, 0.102, 0.84], line: [0.85, 0.78, 0.90, 0.24], shape: [3, 1.3, 0.35, 5], shade: [0.55, 1.5, 0.03, 0], sheen: 0.04};
    ui.glasses[NovaGlass.Button] = {glass: [0.105, 0.080, 0.135, 0.80], line: [0.85, 0.78, 0.90, 0.30], shape: [2.4, 1, 0.35, 3], shade: [0.45, 1, 0, 0], sheen: 0.06};
    ui.glasses[NovaGlass.Chosen] = {glass: [0.230, 0.165, 0.170, 0.86], line: [0.973, 0.816, 0.376, 0.75], shape: [2.4, 1, 0.4, 4], shade: [0.5, 1, 0, 0.35], sheen: 0.10};
    ui.glasses[NovaGlass.Pressed] = {glass: [0.440, 0.310, 0.175, 0.94], line: [1, 0.890, 0.560, 0.95], shape: [2.4, 1, 0.4, 4], shade: [0.2, 0, 0, 0.5], sheen: 0};
    ui.glasses[NovaGlass.Slot] = {glass: [0.275, 0.220, 0.338, 0.42], line: [0.784, 0.706, 0.824, 0.32], shape: [2.4, 0.3, 0.35, 0], shade: [0, 0, 0, 0], sheen: 0.05};
    ui.glasses[NovaGlass.Tag] = {glass: [0.078, 0.059, 0.102, 0.80], line: [0.973, 0.816, 0.376, 0.68], shape: [2.4, 1, 0.4, 3], shade: [0.5, 1, 0, 0], sheen: 0.05};
    ui.glasses[NovaGlass.Name] = {glass: [0.118, 0.090, 0.140, 0.97], line: [0.973, 0.816, 0.376, 0.80], shape: [2.6, 1, 0.4, 3], shade: [0.4, 1, 0, 0.12], sheen: 0.06};
    ui.glasses[NovaGlass.Track] = {glass: [0.045, 0.035, 0.065, 0.78], line: [0.85, 0.78, 0.90, 0.34], shape: [1.2, 0, 0.35, 2], shade: [0.45, 0.6, 0, 0], sheen: 0};
    ui.glasses[NovaGlass.Meter] = {glass: [0.045, 0.035, 0.065, 0.86], line: [0.957, 0.925, 0.847, 0.90], shape: [2.6, 0.5, 1, 3], shade: [0.55, 0.8, 0, 0], sheen: 0};
    global.NovaUI = ui;
}

// ---- Where and how large

function NovaUI_Begin(x, y, scale, pixels = scale) {
    NovaUI_Init();
    NovaUI_Keep();
    var ui = global.NovaUI;
    ui.x = x * pixels / scale;
    ui.y = y * pixels / scale;
    ui.scale = scale;
    ui.pixels = pixels;
    ui.more = 0;
    ui.alpha = 1;
    ui.lettering = NovaLettering.Classic;
    matrix_set(matrix_world, matrix_build(x, y, 0, 0, 0, 0, scale, scale, 1));
    gpu_set_texfilter(true);
    draw_set_alpha(1);
    draw_set_color(c_white);
}

// What stands in the room has no page's letters, but small, smooth ones, as the names of the places do
function NovaUI_BeginWorld(x, y, scale) {
    NovaUI_Begin(x, y, scale);
    global.NovaUI.lettering = NovaLettering.World;
}

// What follows until its End may be moved without a trace
function NovaUI_Keep() {
    var ui = global.NovaUI;
    array_push(ui.stack, {world: matrix_get(matrix_world), filter: gpu_get_texfilter(), x: ui.x, y: ui.y, scale: ui.scale, pixels: ui.pixels, more: ui.more, alpha: ui.alpha, lettering: ui.lettering});
}

// From here on a page begins at (x, y) of what it was, and is smaller by this `part`
function NovaUI_Shrink(x, y, part) {
    var ui = global.NovaUI;
    matrix_set(matrix_world, matrix_multiply(matrix_build(x, y, 0, 0, 0, 0, part, part, 1), matrix_get(matrix_world)));
    ui.x += x * ui.pixels;
    ui.y += y * ui.pixels;
    ui.scale *= part;
    ui.pixels *= part;
}

function NovaUI_End() {
    var ui = global.NovaUI;
    var before = array_pop(ui.stack);
    matrix_set(matrix_world, before.world);
    gpu_set_texfilter(before.filter);
    ui.x = before.x;
    ui.y = before.y;
    ui.scale = before.scale;
    ui.pixels = before.pixels;
    ui.more = before.more;
    ui.alpha = before.alpha;
    ui.lettering = before.lettering;
    draw_set_alpha(1);
    draw_set_color(c_white);
    draw_set_halign(fa_left);
    draw_set_valign(fa_top);
}

// A page of 400 x 300 units, from (0, -38) on as in the main menu, in the middle of this part of the screen
function NovaUI_BeginPage(left, top, width, height) {
    var scale = min(width / 400, height / 300);
    NovaUI_Begin(floor(left + (width - 400 * scale) / 2), floor(top + (height - 300 * scale) / 2 + 38 * scale), scale);
}

function NovaUI_BeginOver() {
    var part = NovaTouch_Part();
    NovaUI_BeginPage(part[0], part[1], part[2], part[3]);
}

// The same in the Draw events of the title and the main menu, whose view has these units already (NovaScreen.gml)
function NovaUI_BeginMenu() {
    var seen = global.NovaScreen;
    NovaUI_Begin(0, 0, 1, seen.scale);
    global.NovaUI.x = -seen.left * seen.scale;
    global.NovaUI.y = -seen.top * seen.scale;
}

// Every stroke of a letter of size 1 is as wide as the next one there
function NovaUI_BeginPixels(x, y, pixels) {
    var ui = global.NovaUI;
    var world = matrix_get(matrix_world);
    x = NovaUI_SnapX(x);
    y = NovaUI_SnapY(y);
    var left = ui.x + x * ui.pixels, top = ui.y + y * ui.pixels, alpha = ui.alpha, lettering = ui.lettering;
    NovaUI_Begin(world[12] + x * ui.scale, world[13] + y * ui.scale, pixels * ui.scale / ui.pixels, pixels);
    ui.x = left;
    ui.y = top;
    ui.alpha = alpha;
    ui.lettering = lettering;
}

// Around what is written beside something in the room and fills this box. All of it stands on whole pixels as one piece, however far the picture has
// scrolled, and goes with what it belongs to (NovaHD_Tie). `whose` and `which` tell it from the others
function NovaUI_BeginSign(whose, which, x, y, width, height) {
    var ui = global.NovaUI;
    var world = matrix_get(matrix_world);
    var left = ui.x + x * ui.pixels, top = ui.y + y * ui.pixels, alpha = ui.alpha, lettering = ui.lettering;
    var right = round(left) - left, down = round(top) - top, unit = ui.scale / ui.pixels;
    var from_x = ui.x + right, from_y = ui.y + down;
    NovaHD_Tie(whose, which, left, top, width * ui.pixels, height * ui.pixels);
    NovaUI_Begin(world[12] + right * unit, world[13] + down * unit, ui.scale, ui.pixels);
    ui.x = from_x;
    ui.y = from_y;
    ui.alpha = alpha;
    ui.lettering = lettering;
}
function NovaUI_EndSign() {
    NovaUI_End();
    NovaHD_Untie();
}

// The place on the nearest whole pixel of the screen
function NovaUI_SnapX(x) { return (round(x * global.NovaUI.pixels + global.NovaUI.x) - global.NovaUI.x) / global.NovaUI.pixels; }
function NovaUI_SnapY(y) { return (round(y * global.NovaUI.pixels + global.NovaUI.y) - global.NovaUI.y) / global.NovaUI.pixels; }

// How far two boxes [x, y, width, height] are apart, less than 0 if one lies over the other
function NovaUI_Apart(one, other) {
    return max(one[0] - other[0] - other[2], other[0] - one[0] - one[2], one[1] - other[1] - other[3], other[1] - one[1] - one[3]);
}
// The same for the nearest of many
function NovaUI_Room(box, others) {
    var room = 10000;
    for (var i = 0; i < array_length(others); i++) room = min(room, NovaUI_Apart(box, others[i]));
    return room;
}

// ---- Movement

// 0 to 1, soft at both ends
function NovaUI_Ease(part) {
    part = clamp(part, 0, 1);
    return part * part * (3 - 2 * part);
}

// 0 to 1, quick at first
function NovaUI_EaseOut(part) {
    part = 1 - clamp(part, 0, 1);
    return 1 - part * part * part;
}

// Something that comes and goes: {part: 0 to 1}. It takes `steps` steps, however often it is drawn
function NovaUI_NewMotion() { return {part: 0, time: current_time}; }
function NovaUI_Move(motion, there, steps = 8) {
    var passed = clamp((current_time - motion.time) * 0.06, 0, 6);
    motion.time = current_time;
    motion.part = clamp(motion.part + (there ? passed : -passed) / steps, 0, 1);
    return NovaUI_Ease(motion.part);
}

// ---- Glass

function NovaUI_Glass(kind, x, y, width, height, alpha = 1) { NovaUI_DrawGlass(global.NovaUI.glasses[kind], x, y, width, height, alpha); }

// A plain area in one colour, with edges as sharp as those of the glass
function NovaUI_Fill(x, y, width, height, colour, alpha = 1, cut = 0, sheen = 0) {
    var glass = [color_get_red(colour) / 255, color_get_green(colour) / 255, color_get_blue(colour) / 255, 1];
    NovaUI_DrawGlass({glass: glass, line: [0, 0, 0, 0], shape: [cut, -9, 0, 0], shade: [0, 0, 0, 0], sheen: sheen}, x, y, width, height, alpha);
}

// Dark in the box, from there on softer and gone at `reach` around it
function NovaUI_Shade(x, y, width, height, reach, alpha = 0.4, colour = NovaShade) {
    var ui = global.NovaUI;
    shader_set(shd_NovaShade);
    shader_set_uniform_f(ui.shade_u.box, x, y, x + width, y + height);
    shader_set_uniform_f(ui.shade_u.reach, 1 / reach);
    draw_set_color(colour);
    draw_set_alpha(alpha * ui.alpha);
    draw_rectangle(x - reach, y - reach, x + width + reach, y + height + reach, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
    shader_reset();
}

// Behind words of this size, y is their middle. It has no edge that one could point at. `rows`: there are so many lines
function NovaUI_Breath(x, y, width, size = 1, alpha = 1, rows = 1) {
    var reach = 6.6 * size, high = (9 + 14.5 * (rows - 1)) * size, inside = min(width / 2 - 0.5 * size, 3 * size);
    NovaUI_Shade(x + inside, y - high / 2, width - 2 * inside, high, reach, 0.25 * alpha);
}

function NovaUI_DrawGlass(look, x, y, width, height, alpha) {
    var ui = global.NovaUI;
    var u = ui.panel;
    x = NovaUI_SnapX(x);
    y = NovaUI_SnapY(y);
    shader_set(shd_NovaPanel);
    shader_set_uniform_f(u.box, x, y, x + width, y + height);
    shader_set_uniform_f(u.scale, ui.pixels, 5.5);
    shader_set_uniform_f(u.look, ui.pixels, alpha * ui.alpha, 5.5, look.sheen);
    shader_set_uniform_f_array(u.glass, look.glass);
    shader_set_uniform_f_array(u.line, look.line);
    shader_set_uniform_f_array(u.shape, look.shape);
    shader_set_uniform_f_array(u.shade, look.shade);
    var reach = look.shape[3] + 1;
    draw_rectangle(x - reach, y - reach, x + width + reach, y + height + reach + look.shade[1], false);
    shader_reset();
}

function NovaUI_Panel(x, y, width, height, alpha = 1) { NovaUI_Glass(NovaGlass.Panel, x, y, width, height, alpha); }

function NovaUI_Slot(x, y, size, chosen = false, alpha = 1) { NovaUI_Glass(chosen ? NovaGlass.Chosen : NovaGlass.Slot, x, y, size, size, alpha); }

// `press` says what a finger does with it (NovaPress.gml)
function NovaUI_Button(x, y, width, height, label, chosen = false, size = 1.25, alpha = 1, press = NovaPress.None) {
    var down = press == NovaPress.Down;
    if (down) y += 0.8;
    NovaUI_Glass(down ? NovaGlass.Pressed : (chosen ? NovaGlass.Chosen : NovaGlass.Button), x, y, width, height, alpha);
    size = NovaUI_Fitting(label, width - 5, size);
    NovaUI_Text(x + width / 2, y + (height - 11 * size) / 2 - 2 * size, label, size, chosen ? c_white : NovaQuiet, 0.5, alpha);
}

// A row of a list with a value at its right end. The cursor shows which one is chosen
function NovaUI_Row(x, y, width, height, label, chosen = false, value = "", size = 1.25, alpha = 1) {
    var text_y = y + (height - 11 * size) / 2 - 2 * size;
    var rtl = beyond_right_to_left(label);
    NovaUI_Text(rtl ? x + width : x, text_y, label, size, chosen ? c_white : NovaQuiet, rtl ? 1 : 0, alpha);
    if (value != "") NovaUI_Text(rtl ? x : x + width, text_y, value, size, chosen ? NovaGold : NovaQuiet, rtl ? 0 : 1, alpha);
}

// One name in a row of pages. The open one stands in gold over a line with a diamond. Answers its width
function NovaUI_Tab(x, y, label, open, size = 1.25, alpha = 1) {
    var width = NovaUI_TextWidth(label, size);
    NovaUI_Text(x, y, label, size, open ? NovaGold : NovaQuiet, 0, alpha * (open || global.NovaUI.lettering == NovaLettering.Clear ? 1 : 0.85));
    if (open) NovaUI_Line(x - 5, y + 16.5 * size, width + 10, alpha, NovaGold);
    return width;
}

// How full something is, from 0 to 1
function NovaUI_Bar(x, y, width, height, part, colour = NovaGold, alpha = 1) {
    NovaUI_Glass(NovaGlass.Track, x, y, width, height, alpha);
    var edge = max(1, round(global.NovaUI.pixels)) / global.NovaUI.pixels;
    var length = (width - 2 * edge) * clamp(part, 0, 1);
    if (length > 0) NovaUI_Fill(x + edge, y + edge, length, height - 2 * edge, colour, alpha, 0.6, 0.3);
}

// ---- Light

function NovaUI_DrawLight(x, y, width, height, arm, thick, colour, glow, strength, alpha) {
    var ui = global.NovaUI;
    var u = ui.light;
    shader_set(shd_NovaLight);
    shader_set_uniform_f(u.box, x, y, x + width, y + height);
    shader_set_uniform_f(u.scale, ui.pixels);
    shader_set_uniform_f(u.look, ui.pixels, alpha * ui.alpha, arm, thick);
    shader_set_uniform_f(u.colour, color_get_red(colour) / 255, color_get_green(colour) / 255, color_get_blue(colour) / 255);
    shader_set_uniform_f(u.glow, color_get_red(glow) / 255, color_get_green(glow) / 255, color_get_blue(glow) / 255, strength);
    draw_rectangle(x - 5, y - 5, x + width + 5, y + height + 5, false);
    shader_reset();
}

// Four corners of light around what is chosen. They glide from one place to the next, so a page keeps its cursor in a variable:
// Cursor = NovaUI_NewCursor() and in every picture NovaUI_Cursor(Cursor, …). Without one they stand still
function NovaUI_NewCursor() { return {x: 0, y: 0, width: 0, height: 0, time: -1}; }

function NovaUI_Cursor(cursor, x, y, width, height, alpha = 1) {
    if (cursor != undefined) {
        // After a pause it is somewhere else at once
        var passed = current_time - cursor.time;
        var part = cursor.time < 0 || passed > 250 ? 1 : 1 - power(0.6, passed * 0.06);
        cursor.time = current_time;
        cursor.x = lerp(cursor.x, x, part);
        cursor.y = lerp(cursor.y, y, part);
        cursor.width = lerp(cursor.width, width, part);
        cursor.height = lerp(cursor.height, height, part);
        x = cursor.x;
        y = cursor.y;
        width = cursor.width;
        height = cursor.height;
    }
    var breath = 0.5 + 0.5 * sin(current_time / 320);
    var out = 1.2 + 0.5 * breath;
    NovaUI_DrawLight(x - out, y - out, width + 2 * out, height + 2 * out, clamp(min(width, height) * 0.28, 3.5, 7), 1.25, #FFF4A8, #FFD860, 0.5 + 0.2 * breath, alpha);
}

function NovaUI_Line(x, y, width, alpha = 1, colour = NovaWhite) {
    NovaUI_DrawLight(x, y - 2.2, width, 4.4, 0, 0.45, colour, colour, 0.12, alpha);
}

// The same from above down
function NovaUI_LineDown(x, y, height, alpha = 1, colour = NovaWhite) {
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_multiply([0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], world)); // x and y change places
    NovaUI_Line(y, x, height, alpha, colour);
    matrix_set(matrix_world, world);
}

// Its middle is at (x, y). direction: 1 down, 2 up, 3 right, 4 left
function NovaUI_Arrow(x, y, size, direction = 1, alpha = 1, colour = NovaGold) {
    var width = direction < 3 ? size : size * 0.55;
    var height = direction < 3 ? size * 0.55 : size;
    NovaUI_DrawLight(x - width / 2, y - height / 2, width, height, -1, direction, colour, colour, 0.35, alpha);
}

// ---- Hearts and pictures

// `full` from 0 to 1. `flash` makes it white, `glow` shine
function NovaUI_Heart(x, y, size, full, alpha = 1, flash = 0, glow = 0) {
    NovaUI_BeginHearts(size);
    NovaUI_DrawHeart(x, y, size, full, alpha, flash, glow);
    shader_reset();
}

// Many of them, of about this size. shader_reset ends it
function NovaUI_BeginHearts(size) {
    shader_set(shd_NovaHeart);
    shader_set_uniform_f(global.NovaUI.heart_edge, size * global.NovaUI.pixels * 10 / 48);
}

function NovaUI_DrawHeart(x, y, size, full, alpha, flash = 0, glow = 0) {
    draw_sprite_stretched_ext(sNovaHeart, 0, x, y, size, size, make_color_rgb(255 * clamp(full, 0, 1), 255 * clamp(flash, 0, 1), 255 * clamp(glow, 0, 1)), alpha * global.NovaUI.alpha);
}

// Quarters count, as in the game. `step` is the way from one heart to the next
function NovaUI_Hearts(x, y, health, capacity, size = 10, step = 9, columns = 10, alpha = 1) {
    NovaUI_BeginHearts(size);
    for (var i = 0; i < capacity; i++) NovaUI_DrawHeart(x + (i mod columns) * step, y + (i div columns) * step, size, NovaUI_Quarters(health - i), alpha);
    shader_reset();
}

function NovaUI_Quarters(part) {
    part = clamp(part, 0, 1);
    return part >= 1 ? 1 : (part > 0 ? max(1, floor(part * 4)) / 4 : 0);
}

// A picture of the game with its origin at (x, y). `body` lets it catch light at its edges, `shade` is the opacity of its shade
function NovaUI_Sprite(sprite, frame, x, y, scale = 1, alpha = 1, colour = c_white, shade = 0.5, body = 1) {
    var ui = global.NovaUI;
    var texture = sprite_get_texture(sprite, frame);
    var texel_x = texture_get_texel_width(texture);
    var texel_y = texture_get_texel_height(texture);
    alpha *= ui.alpha;
    shader_set(shd_NovaSprite);
    shader_set_uniform_f(ui.sprite_u.size, 1 / texel_x, 1 / texel_y);
    shader_set_uniform_f(ui.sprite_u.pixel, ui.pixels * scale, texel_x, texel_y);
    shader_set_uniform_f(ui.sprite_u.body, body);
    if (shade > 0) {
        for (var i = 0; i < 3; i++) {
            draw_sprite_ext(sprite, frame, x + (i - 1) * 0.6 * scale, y + (0.7 + (i mod 2) * 0.7) * scale, scale, scale, 0, c_black, alpha * shade * 0.6);
        }
    }
    draw_sprite_ext(sprite, frame, x, y, scale, scale, 0, colour, alpha);
    shader_reset();
}

// A part of a picture, from (left, top) on, with its corner at (x, y). It has no shade
function NovaUI_SpritePart(sprite, frame, left, top, width, height, x, y, xscale, yscale, alpha = 1) {
    if (yscale <= 0) return;
    var ui = global.NovaUI;
    var texture = sprite_get_texture(sprite, frame);
    var texel_x = texture_get_texel_width(texture);
    var texel_y = texture_get_texel_height(texture);
    shader_set(shd_NovaSprite);
    shader_set_uniform_f(ui.sprite_u.size, 1 / texel_x, 1 / texel_y);
    shader_set_uniform_f(ui.sprite_u.pixel, ui.pixels * xscale, texel_x, texel_y);
    shader_set_uniform_f(ui.sprite_u.body, 0);
    draw_sprite_part_ext(sprite, frame, left, top, width, height, x, y, xscale, yscale, c_white, alpha * ui.alpha);
    shader_reset();
}

// A picture of any size in the middle of a square, as large as whole pixels allow
function NovaUI_Icon(sprite, frame, x, y, size, alpha = 1, shade = 0.5) {
    var width = sprite_get_width(sprite);
    var height = sprite_get_height(sprite);
    var scale = size / max(width, height);
    if (scale > 1) scale = max(1, floor(scale * 4) / 4);
    NovaUI_Sprite(sprite, frame, x + (size - width * scale) / 2 + sprite_get_xoffset(sprite) * scale,
        y + (size - height * scale) / 2 + sprite_get_yoffset(sprite) * scale, scale, alpha, c_white, shade);
}

// ---- Surfaces for what rarely changes

// What is drawn between these two gets into a surface of this many pixels, whose colours are multiplied by their opacity then. (x, y)
// is where the units begin in it. It is made if it is not there or has another size: surface = NovaUI_BeginSurface(surface, …)
function NovaUI_BeginSurface(surface, width, height, x, y, scale) {
    width = max(width, 1);  // in a window of a few pixels nothing is left of it, and a surface has at least one
    height = max(height, 1);
    if (surface_exists(surface) && (surface_get_width(surface) != width || surface_get_height(surface) != height)) surface_free(surface);
    if (!surface_exists(surface)) surface = surface_create(width, height);
    surface_set_target(surface);
    draw_clear_alpha(c_black, 0);
    gpu_set_blendmode_ext_sepalpha(bm_src_alpha, bm_inv_src_alpha, bm_one, bm_inv_src_alpha);
    NovaUI_Begin(x, y, scale);
    return surface;
}

function NovaUI_EndSurface() {
    NovaUI_End();
    gpu_set_blendmode(bm_normal);
    surface_reset_target();
}

// Pixel for pixel, with its corner at (x, y)
function NovaUI_DrawSurface(surface, x, y, alpha) {
    var size = 1 / global.NovaUI.pixels;
    var light = 255 * alpha;
    gpu_set_blendmode_ext(bm_one, bm_inv_src_alpha);
    draw_surface_ext(surface, NovaUI_SnapX(x), NovaUI_SnapY(y), size, size, 0, make_color_rgb(light, light, light), alpha);
    gpu_set_blendmode(bm_normal);
}

// ---- The picture of the game behind a page

// Makes a soft, dark copy of a surface (oRender.NovaFrame holds the finished picture). A page does this once when it opens
function NovaUI_MakeBackdrop(source, dark = 0.5, tint = #141022) {
    NovaUI_Init();
    var ui = global.NovaUI;
    NovaUI_FreeBackdrop();
    if (!surface_exists(source)) return;
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    gpu_set_blendenable(false);
    var half = surface_create(512, 384);
    var quarter = surface_create(160, 120);
    var other = surface_create(160, 120);
    NovaUI_BlurPass(source, half, 1 / surface_get_width(source), 0);
    NovaUI_BlurPass(half, quarter, 1 / 512, 1 / 384);
    for (var i = 0; i < 3; i++) {
        NovaUI_BlurPass(quarter, other, 1 / 160, 0);
        NovaUI_BlurPass(other, quarter, 0, 1 / 120);
    }
    gpu_set_blendenable(true);
    surface_set_target(quarter);
    gpu_set_colorwriteenable(true, true, true, false); // it stays opaque
    draw_set_color(tint);
    draw_set_alpha(dark);
    draw_rectangle(0, 0, 160, 120, false);
    draw_set_alpha(1);
    gpu_set_colorwriteenable(true, true, true, true);
    draw_set_color(c_white);
    surface_reset_target();
    surface_free(half);
    surface_free(other);
    ui.backdrop = quarter;
    ui.backdrop_ends = false;
    gpu_set_texfilter(filter);
}

function NovaUI_BlurPass(from, to, step_x, step_y) {
    surface_set_target(to);
    draw_clear_alpha(c_black, 1);
    shader_set(shd_NovaBlur);
    shader_set_uniform_f(global.NovaUI.blur_step, step_x, step_y);
    draw_surface_stretched(from, 0, 0, surface_get_width(to), surface_get_height(to));
    shader_reset();
    surface_reset_target();
}

function NovaUI_Backdrop(x, y, width, height, alpha = 1) {
    if (surface_exists(global.NovaUI.backdrop)) draw_surface_stretched_ext(global.NovaUI.backdrop, x, y, width, height, c_white, alpha * global.NovaUI.alpha);
}

function NovaUI_FreeBackdrop() {
    if (global.NovaUI == undefined) return;
    if (surface_exists(global.NovaUI.backdrop)) surface_free(global.NovaUI.backdrop);
    global.NovaUI.backdrop = -1;
}
