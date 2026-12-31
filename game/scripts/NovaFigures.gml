// The game's nine heroes as small bodies for the menus: standing, walking on the spot and turned to each side, put together from their sheets
// once and drawn in clean steps at any size.

// The characters in the order of LinkCharacter
global.NovaCharacterNames = ["Link", "Girl", "Monkey", "Frog", "Fox", "Penguin", "Rabbit", "Wolf", "Mouse"];
function NovaCharacter_Name(character) { return Say(["menus.setup.heroes.1", "menus.setup.heroes.2", "menus.setup.heroes.3", "menus.setup.heroes.4", "menus.setup.heroes.5", "menus.setup.heroes.6", "menus.setup.heroes.7", "menus.setup.heroes.8", "menus.setup.heroes.9"][character]); }

#macro NovaFigureW 24
#macro NovaFigureH 30
#macro NovaFigureRows NovaCustom_Count()

enum NovaPose {
    Down,
    Right,
    Up,
    Left,
    Walk,  // eight pictures from here on
    Count = 12
}

global.NovaFigures = -1;
// Which of them wears another tunic than the green one, and which, and the place of whoever has clothes of his own (NovaPartyLook.gml)
global.NovaFiguresDress = [-1, 0, 0];

function NovaFigures_Dress(character, tunic) {
    var who = beyond_party_now();
    var dyed = global.NovaGuestLooks[who] >= 0 && global.NovaGuestLooks[who] == character;
    var friend = character >= 0 && (dyed ? global.NovaGuestDyes[who] != noone : NovaPartyLook_HasDress()) ? who : 0;
    var dress = tunic + friend > 0 ? [character, tunic, friend] : [-1, 0, 0];
    if (array_equals(dress, global.NovaFiguresDress)) return;
    global.NovaFiguresDress = dress;
    if (surface_exists(global.NovaFigures)) surface_free(global.NovaFigures);
}

// Where the parts lie in a sheet: head and body with their places in a picture of 18x26, and whether the body is mirrored
global.NovaFigureParts = [
    [[16, 0, 1, 2], [48, 16, 1, 10, 1]],
    [[0, 0, 0, 2], [0, 16, 1, 10, 1]],
    [[32, 0, 1, 2], [16, 32, 1, 10, 1]],
    [[0, 0, 0, 2], [0, 16, 1, 10, 1]],
    [[16, 0, 1, 2], [64, 16, 1, 10, -1]],
    [[16, 0, 1, 1], [80, 16, 1, 10, 1]],
    [[16, 0, 1, 0], [80, 288, 1, 10, 1]],
    [[16, 0, 1, 2], [96, 288, 1, 10, 1]],
    [[16, 0, 1, 2], [64, 16, 1, 10, 1]],
    [[16, 0, 1, 1], [80, 16, 1, 10, -1]],
    [[16, 0, 1, 0], [80, 288, 1, 10, -1]],
    [[16, 0, 1, 2], [96, 288, 1, 10, -1]]
];

// A single pose, also for the guest who tries on a new colour without changing the figures on anybody else's page
function NovaFigure_Parts(character, pose, px, py, scale = 1) {
    var sheet = global.LinkCharacterSpr[character], parts = global.NovaFigureParts[pose], head = parts[0], body = parts[1];
    var turn = pose == NovaPose.Left ? -scale : scale;
    if (turn < 0) px += 18 * scale;
    draw_sprite_part_ext(sheet, 0, body[0], body[1], 16, 16, px + (body[2] + (body[4] < 0 ? 16 : 0)) * turn, py + body[3] * scale, turn * body[4], scale, c_white, 1);
    draw_sprite_part_ext(sheet, 0, head[0], head[1], 16, 16, px + head[2] * turn, py + head[3] * scale, turn, scale, c_white, 1);
}

// All of them on one surface: a row for each hero, a column for each pose, with an empty border around every picture
function NovaFigures_Make() {
    if (surface_exists(global.NovaFigures)) return;
    var width = NovaFigureW * NovaPose.Count;
    var height = NovaFigureH * NovaFigureRows;
    var flat = surface_create(width, height);
    var world = matrix_get(matrix_world);
    var filter = gpu_get_texfilter();
    surface_set_target(flat);
    matrix_set(matrix_world, matrix_build_identity());
    gpu_set_texfilter(false);
    draw_clear_alpha(c_black, 0);
    for (var character = 0; character < NovaFigureRows; character++) {
        var dressed = character == global.NovaFiguresDress[0] && global.LinkCharacterPal[character] != noone;
        if (dressed) {
            var friend = global.NovaFiguresDress[2];
            var palette = global.NovaGuestLooks[friend] == character ? global.NovaGuestDyes[friend] : global.LinkCharacterPal[character];
            PixelRender(false, false, true, palette, global.NovaFiguresDress[1] + min(friend, 1), false, []);
        }
        for (var pose = 0; pose < NovaPose.Count; pose++) NovaFigure_Parts(character, pose, pose * NovaFigureW + 3, character * NovaFigureH + 2);
        if (dressed) shader_reset();
    }
    surface_reset_target();

    // Light and shade of their bodies, once for all pictures
    global.NovaFigures = surface_create(width, height);
    surface_set_target(global.NovaFigures);
    draw_clear_alpha(c_black, 0);
    gpu_set_blendenable(false);
    shader_set(shd_NovaFigure);
    shader_set_uniform_f(shader_get_uniform(shd_NovaFigure, "u_Texel"), 1 / width, 1 / height);
    draw_surface(flat, 0, 0);
    shader_reset();
    gpu_set_blendenable(true);
    surface_reset_target();
    surface_free(flat);
    matrix_set(matrix_world, world);
    gpu_set_texfilter(filter);
}

function NovaFigure_Shader(scale) {
    var u = global.NovaUI.sprite_u;
    var width = NovaFigureW * NovaPose.Count;
    var height = NovaFigureH * NovaFigureRows;
    shader_set(shd_NovaSprite);
    shader_set_uniform_f(u.size, width, height);
    shader_set_uniform_f(u.pixel, global.NovaUI.pixels * scale, 1 / width, 1 / height);
    shader_set_uniform_f(u.body, 0);
}

// (px, py) is the ground between the feet. `scale` is units for a pixel of the figure
function NovaFigure_Draw(character, pose, px, py, scale, alpha = 1, colour = c_white, shade = 0.5) {
    NovaFigures_Make();
    px = NovaUI_SnapX(px - NovaFigureW / 2 * scale);
    py = NovaUI_SnapY(py - (NovaFigureH - 2) * scale);
    NovaFigure_Shader(scale);
    var from_x = pose * NovaFigureW;
    var from_y = character * NovaFigureH;
    alpha *= global.NovaUI.alpha;
    if (shade > 0) {
        for (var i = 0; i < 3; i++) draw_surface_part_ext(global.NovaFigures, from_x, from_y, NovaFigureW, NovaFigureH,
            px + (i - 1) * 0.6 * scale, py + (0.7 + (i mod 2) * 0.7) * scale, scale, scale, c_black, alpha * shade * 0.6);
    }
    draw_surface_part_ext(global.NovaFigures, from_x, from_y, NovaFigureW, NovaFigureH, px, py, scale, scale, colour, alpha);
    shader_reset();
}

// The same hero upside down in a polished ground, that ends `depth` units further down
function NovaFigure_Mirror(character, pose, px, py, scale, depth, alpha = 0.3, colour = c_white) {
    NovaFigures_Make();
    px = NovaUI_SnapX(px - NovaFigureW / 2 * scale);
    NovaFigure_Shader(scale);
    var from_x = pose * NovaFigureW;
    var row = character * NovaFigureH + NovaFigureH - 3;
    for (var away = 0; away < min(depth - scale, 12 * scale); away += scale) {
        draw_surface_part_ext(global.NovaFigures, from_x, row, NovaFigureW, 1, px, py + away + scale, scale, -scale, colour,
            alpha * global.NovaUI.alpha * (1 - away / min(depth, 12 * scale)));
        row--;
    }
    shader_reset();
}

// The picture of a hero who walks on the spot, as fast as in the game
function NovaFigure_Walking() { return NovaPose.Walk + floor(current_time * 0.025 * 0.5) mod 8; }

// A soft round shade on the ground below a figure
function NovaFigure_Ground(px, py, width, alpha = 0.5) { NovaStage_Shade(px, py, width * 1.35, alpha * 1.4); }
