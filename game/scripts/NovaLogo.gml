// Our logo: DUNGEONS OF INFINITY, a castle's long wall with a gate behind a gate behind a gate and light at the end, AND BEYOND. The picture
// sNovaLogo holds all of it at once, 1600 pixels wide. Here it is drawn with a filter, so it can have any size, and its parts can come one after
// the other.
//
//   NovaLogo_Draw(x, y, width, alpha, gleam, light)  all of it. x and y are its upper left corner
//   NovaLogo_DrawParts(x, y, width, parts)           as far as it has come: gates, castle, letters, light
//   NovaLogo_Life(time)                              how the light in the gate lives when all is there
//   NovaLogo_Spark(x, y, size, colour, alpha)        a point of light, between NovaLogo_Begin(shd_NovaSpark) and NovaLogo_End()
//   NovaLogo_Free()                                  the smaller pictures. The next Draw makes them again

#macro NovaLogo_Wide 1600
#macro NovaLogo_High 728
// The light at the end of the gates, and half the width of the front one
#macro NovaLogo_GateX 800
#macro NovaLogo_GateY 531.25
#macro NovaLogo_GateHalf 50

global.NovaLogo = undefined;

function NovaLogo_Init() {
    if (global.NovaLogo != undefined) return;
    var logo = {half: -1, quarter: -1, pieces: [], shine: shader_get_uniform(shd_NovaLogo, "u_Shine"), alone: shader_get_uniform(shd_NovaLogo, "u_Alone"),
        come: shader_get_uniform(shd_NovaLogoGate, "u_Come"), light: shader_get_uniform(shd_NovaLogoGate, "u_Light"), gate_alone: shader_get_uniform(shd_NovaLogoGate, "u_Alone")};
    // Between which columns the letters of a line stand. The pieces lie edge to edge, so the soft shade has no gaps
    NovaLogo_AddLine(logo.pieces, 0, 0, 166, [300, 427, 530, 638, 742, 822, 930, 1040, 1125, 1214, 1300]);
    NovaLogo_AddLine(logo.pieces, 1, 166, 262, [0, 186, 437, 605, 718, 966, 1072, 1275, 1600]);
    NovaLogo_AddLine(logo.pieces, 2, 588, 140, [300, 417, 525, 655, 771, 854, 954, 1058, 1168, 1300]);
    // The first and the last letter of the large line reach further down than the others
    logo.pieces[10].height = 422;
    logo.pieces[17].height = 422;
    global.NovaLogo = logo;
}

function NovaLogo_AddLine(pieces, line, top, height, columns) {
    for (var i = 0; i < array_length(columns) - 1; i++) {
        array_push(pieces, {line: line, number: i, left: columns[i], top: top, width: columns[i + 1] - columns[i], height: height});
    }
}

function NovaLogo_Free() {
    var logo = global.NovaLogo;
    if (logo == undefined) return;
    if (surface_exists(logo.half)) surface_free(logo.half);
    if (surface_exists(logo.quarter)) surface_free(logo.quarter);
}

// The filter looks at four pixels only, so a picture that is drawn much smaller breaks up. Exactly half of it is right.
function NovaLogo_Half(source, width, height) {
    var half = surface_create(width, height);
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    gpu_set_blendenable(false);
    surface_set_target(half);
    draw_clear_alpha(c_black, 0);
    if (source < 0) draw_sprite_ext(sNovaLogo, 0, 0, 0, 0.5, 0.5, 0, c_white, 1);
    else draw_surface_ext(source, 0, 0, 0.5, 0.5, 0, c_white, 1);
    surface_reset_target();
    gpu_set_blendenable(true);
    gpu_set_texfilter(filter);
    return half;
}

// The picture for so many pixels of the screen: how much smaller it is, the logo itself being 1
function NovaLogo_Choose(pixels) {
    var logo = global.NovaLogo;
    if (pixels > NovaLogo_Wide * 0.56) return 1;
    if (!surface_exists(logo.half)) logo.half = NovaLogo_Half(-1, NovaLogo_Wide / 2, NovaLogo_High / 2);
    if (pixels > NovaLogo_Wide * 0.28) return 2;
    if (!surface_exists(logo.quarter)) logo.quarter = NovaLogo_Half(logo.half, NovaLogo_Wide / 4, NovaLogo_High / 4);
    return 4;
}

function NovaLogo_Begin(shader) {
    global.NovaLogo.filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    gpu_set_blendmode_ext(bm_one, bm_inv_src_alpha);
    shader_set(shader);
}

function NovaLogo_End() {
    shader_reset();
    gpu_set_blendmode(bm_normal);
    gpu_set_texfilter(global.NovaLogo.filter);
}

// A part of the logo. Left, top, width and height are pixels of the largest picture, x and y the place of its whole upper left corner
function NovaLogo_Piece(smaller, left, top, width, height, x, y, scale, colour, alpha) {
    var logo = global.NovaLogo;
    var px = x + left * scale, py = y + top * scale;
    left /= smaller;
    top /= smaller;
    width /= smaller;
    height /= smaller;
    scale *= smaller;
    if (smaller == 1) draw_sprite_part_ext(sNovaLogo, 0, left, top, width, height, px, py, scale, scale, colour, alpha);
    else draw_surface_part_ext(smaller == 2 ? logo.half : logo.quarter, left, top, width, height, px, py, scale, scale, colour, alpha);
}

// How far a piece has come, 0 to 1, and where it is: the shader reads both out of the colour
function NovaLogo_Colour(go, left, width) { return make_color_rgb(255 * go, 255 * left / NovaLogo_Wide, 255 * width / NovaLogo_Wide); }

function NovaLogo_Spark(x, y, size, colour, alpha) {
    draw_sprite_ext(sNovaLogo, 0, x - size / 2, y - size / 2, size / NovaLogo_Wide, size / NovaLogo_High, 0, colour, alpha);
}

function NovaLogo_Draw(x, y, width, alpha = 1, gleam = -1, light = 0) {
    NovaLogo_Init();
    var smaller = NovaLogo_Choose(width * global.NovaScreen.scale);
    NovaLogo_Begin(shd_NovaLogo);
    shader_set_uniform_f(global.NovaLogo.shine, gleam, gleam > -1 ? 1 : 0, 0, light);
    shader_set_uniform_f(global.NovaLogo.alone, 0, 0);
    NovaLogo_Piece(smaller, 0, 0, NovaLogo_Wide, NovaLogo_High, x, y, width / NovaLogo_Wide, NovaLogo_Colour(1, 0, NovaLogo_Wide), alpha);
    NovaLogo_End();
}

// Like a torch behind a corner. Slow, and so little that one has to look at it
function NovaLogo_Life(time) { return 0.07 * sin(time / 31) + 0.05 * sin(time / 13.7 + 1) + 0.03 * sin(time / 7.9 + 2); }

// parts: closer          how much closer the castle is than its light, 1 when we have come out of it
//        stones, wall    0 to 1, how much of its front is lit, and how far its wall has come out of the ground
//        reach, strength of the light meanwhile, in half widths of the front gate, and glow, what lies around it
//        painted         how much of the gates is the picture already
//        light           how much brighter the light in the gate is than in the picture
//        letters, steps  for each line how far its first letter has come, and how much less each one after it
//        shine, gleam    light on all of it, and where the gleam is, -1 without one
function NovaLogo_DrawParts(x, y, width, parts) {
    NovaLogo_Init();
    var logo = global.NovaLogo, scale = width / NovaLogo_Wide, pixels = width * global.NovaScreen.scale;
    var comes = parts.wall < 1;
    // How much of the letters above and below the castle is missing, by the middle ones
    var above = 1 - clamp(parts.letters[1] - 4 * parts.steps[1], 0, 1), below = 1 - clamp(parts.letters[2] - 4 * parts.steps[2], 0, 1);
    if (comes) {
        var larger = scale * parts.closer, left = x + NovaLogo_GateX * (scale - larger), top = y + NovaLogo_GateY * (scale - larger);
        var smaller = NovaLogo_Choose(pixels * parts.closer);
        NovaLogo_Begin(shd_NovaLogoGate);
        shader_set_uniform_f(logo.come, parts.closer, parts.stones, parts.wall, parts.painted);
        shader_set_uniform_f(logo.light, parts.reach, parts.strength, parts.around, 0.5 / (NovaLogo_GateHalf * scale * global.NovaScreen.scale));
        shader_set_uniform_f(logo.gate_alone, above, below);
        if (parts.wall > 0) NovaLogo_Piece(smaller, 186, 428, 1089, 160, left, top, larger, c_white, 1);
        else NovaLogo_Piece(smaller, 710, 428, 180, 160, left, top, larger, c_white, 1);
        NovaLogo_End();
    }
    var smaller = NovaLogo_Choose(pixels);
    NovaLogo_Begin(shd_NovaLogo);
    shader_set_uniform_f(logo.shine, parts.gleam, parts.gleam > -1 ? 1 : 0, parts.shine, parts.light);
    var whole = !comes;
    for (var i = 0; i < 3; i++) whole = whole && parts.letters[i] - 9 * parts.steps[i] >= 1;
    shader_set_uniform_f(logo.alone, whole ? 0 : above, whole ? 0 : below);
    if (whole) NovaLogo_Piece(smaller, 0, 0, NovaLogo_Wide, NovaLogo_High, x, y, scale, NovaLogo_Colour(1, 0, NovaLogo_Wide), 1);
    else {
        if (!comes) NovaLogo_Piece(smaller, 186, 428, 1089, 160, x, y, scale, NovaLogo_Colour(1, 186, 1089), 1);
        shader_set_uniform_f(logo.alone, 0, 0);
        for (var i = 0; i < array_length(logo.pieces); i++) {
            var piece = logo.pieces[i];
            var go = min(1, parts.letters[piece.line] - piece.number * parts.steps[piece.line]);
            if (go > 0) NovaLogo_Piece(smaller, piece.left, piece.top, piece.width, piece.height, x, y, scale, NovaLogo_Colour(go, piece.left, piece.width), 1);
        }
    }
    NovaLogo_End();
}
