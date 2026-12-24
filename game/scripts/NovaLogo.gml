// Our logo: DUNGEONS OF INFINITY, a ring that never ends as the handle of two keys, and BEYOND. The picture sNovaLogo holds all of it
// at once, 1600 pixels wide. Here it is drawn with a filter, so it can have any size, and its parts can come one after the other.
//
//   NovaLogo_Draw(x, y, width, alpha, gleam)   all of it. x and y are its upper left corner
//   NovaLogo_DrawParts(x, y, width, parts)     as far as it has come: ring, key, letters, light
//   NovaLogo_Spark(x, y, size, colour, alpha)  a point of light, between NovaLogo_Begin(shd_NovaSpark) and NovaLogo_End()
//   NovaLogo_Free()                            the smaller pictures. The next Draw makes them again

#macro NovaLogo_Wide 1600
#macro NovaLogo_High 728
#macro NovaLogo_RingX 800
#macro NovaLogo_RingY 498

global.NovaLogo = undefined;

function NovaLogo_Init() {
    if (global.NovaLogo != undefined) return;
    var logo = {half: -1, quarter: -1, pieces: [], shine: shader_get_uniform(shd_NovaLogo, "u_Shine"), go: shader_get_uniform(shd_NovaLogoKey, "u_Go"),
        alone: shader_get_uniform(shd_NovaLogo, "u_Alone"), key_alone: shader_get_uniform(shd_NovaLogoKey, "u_Alone")};
    // Between which columns the letters of a line stand. The pieces lie edge to edge, so the soft shade has no gaps
    NovaLogo_AddLine(logo.pieces, 0, 0, 166, [300, 427, 530, 638, 742, 822, 930, 1040, 1125, 1214, 1300]);
    NovaLogo_AddLine(logo.pieces, 1, 166, 262, [0, 186, 437, 605, 718, 966, 1072, 1275, 1600]);
    NovaLogo_AddLine(logo.pieces, 2, 576, 152, [300, 417, 525, 655, 771, 854, 954, 1058, 1168, 1300]);
    // The first and the last letter of the large line reach further down than the others
    logo.pieces[10].height = 410;
    logo.pieces[17].height = 410;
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

function NovaLogo_Draw(x, y, width, alpha = 1, gleam = -1) {
    NovaLogo_Init();
    var smaller = NovaLogo_Choose(width * global.NovaScreen.scale);
    NovaLogo_Begin(shd_NovaLogo);
    shader_set_uniform_f(global.NovaLogo.shine, gleam, gleam > -1 ? 1 : 0, 0, 0);
    shader_set_uniform_f(global.NovaLogo.alone, 0, 0);
    NovaLogo_Piece(smaller, 0, 0, NovaLogo_Wide, NovaLogo_High, x, y, width / NovaLogo_Wide, NovaLogo_Colour(1, 0, NovaLogo_Wide), alpha);
    NovaLogo_End();
}

// parts: ring, key       0 to 1, how far they are drawn
//        letters, steps  for each line how far its first letter has come, and how much less each one after it
//        glow, gleam     light on all of it, and where the gleam is, -1 without one
//        flare           light on the ring alone
function NovaLogo_DrawParts(x, y, width, parts) {
    NovaLogo_Init();
    var logo = global.NovaLogo;
    var scale = width / NovaLogo_Wide;
    var smaller = NovaLogo_Choose(width * global.NovaScreen.scale);
    var drawing = parts.key < 1 || parts.flare > 0;
    // How much of the letters above and below the keys is missing, by the middle ones
    var above = 1 - clamp(parts.letters[1] - 4 * parts.steps[1], 0, 1), below = 1 - clamp(parts.letters[2] - 4 * parts.steps[2], 0, 1);
    if (drawing && parts.ring > 0) {
        NovaLogo_Begin(shd_NovaLogoKey);
        shader_set_uniform_f(logo.go, parts.ring, parts.key, parts.flare, 1);
        shader_set_uniform_f(logo.key_alone, above, below);
        NovaLogo_Piece(smaller, 240, 346, 1120, 304, x, y, scale, c_white, 1);
        NovaLogo_End();
    }
    NovaLogo_Begin(shd_NovaLogo);
    shader_set_uniform_f(logo.shine, parts.gleam, parts.gleam > -1 ? 1 : 0, parts.glow, 0);
    var whole = !drawing;
    for (var i = 0; i < 3; i++) whole = whole && parts.letters[i] - 9 * parts.steps[i] >= 1;
    shader_set_uniform_f(logo.alone, whole ? 0 : above, whole ? 0 : below);
    if (whole) NovaLogo_Piece(smaller, 0, 0, NovaLogo_Wide, NovaLogo_High, x, y, scale, NovaLogo_Colour(1, 0, NovaLogo_Wide), 1);
    else {
        if (!drawing) NovaLogo_Piece(smaller, 186, 428, 1089, 148, x, y, scale, NovaLogo_Colour(1, 186, 1089), 1);
        shader_set_uniform_f(logo.alone, 0, 0);
        for (var i = 0; i < array_length(logo.pieces); i++) {
            var piece = logo.pieces[i];
            var go = min(1, parts.letters[piece.line] - piece.number * parts.steps[piece.line]);
            if (go > 0) NovaLogo_Piece(smaller, piece.left, piece.top, piece.width, piece.height, x, y, scale, NovaLogo_Colour(go, piece.left, piece.width), 1);
        }
    }
    NovaLogo_End();
}
