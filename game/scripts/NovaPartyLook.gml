// What those wear who play along. The colour of a tunic says how good it is, so it can't say who he is as well.
//
// Each hero has a small palette: its first column has the colours that are in his pictures, the others say what becomes of them with a better tunic. Each one
// has a palette of his own with one column more, for the clothes that he comes with. The first one stays as everybody knows him: green. The second one is red, the third one blue and the
// fourth one violet.
// Some of these look alike to some of us. So their band on the cap is nearly white as well, and nothing of the first one is, and everybody has a sign of so many stones as his place says.
// At Christmas the first one has a red cap with a white band already. Then the second one's is green.

enum NovaPartyDress {
    Cap,     // his cap is red, and the seam of his tunic. The tunic itself says how good it is, as always
    Clothes, // all of it is red, and only the seam says how good the tunic is
    Count
}
global.NovaPartyDress = NovaPartyDress.Cap;

#macro NovaPartyGreen #6FD84A // their colours on the glass: marks, frames and lights
#macro NovaPartyRed #FF5A48
#macro NovaPartyBlue #4FA8FF
#macro NovaPartyViolet #C98BFF

function NovaPartyLook_Colour(who) {
    static colours = [NovaPartyGreen, NovaPartyRed, NovaPartyBlue, NovaPartyViolet];
    return colours[global.Xmas && who < 2 ? 1 - who : who];
}

// Which column of his palette the hero of this moment wears
function NovaPartyLook_Column() {
    var dyed = NovaOutfit_Wearing() ? global.NovaGuestDyes[beyond_party_now()] != noone : NovaPartyLook_HasDress();
    return max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0) + (dyed ? 1 : 0);
}
function NovaPartyLook_HasDress(who = beyond_party_now()) { return global.NovaPartyPalettes[who] != undefined; }
global.NovaPartyPalettes = array_create(NovaPartyMost, undefined); // the sprite of each
global.NovaPartyPainted = {}; // pictures of them in their clothes

// Of the one who comes in
function NovaPartyLook_Dress() {
    var who = beyond_party_now();
    NovaPartyLook_Free(who);
    var character = global.LinkCharacterIndex, from = global.LinkCharacterPal[character];
    if (from == noone) return;
    global.NovaPartyPalettes[who] = NovaPartyLook_Tint(who, from);
    var palettes = [];
    array_copy(palettes, 0, global.LinkCharacterPal, 0, array_length(global.LinkCharacterPal));
    palettes[character] = global.NovaPartyPalettes[who];
    global.LinkCharacterPal = palettes;
}

function NovaPartyLook_Tint(who, from) {
    if (from == noone) return noone;
    var levels = sprite_get_width(from), rows = sprite_get_height(from), canvas = NovaPartyLook_Begin(levels + 1, rows), picture = canvas.picture;
    draw_clear_alpha(c_black, 1);
    draw_sprite_part(from, 0, 0, 0, 1, rows, 0, 0);
    draw_sprite(from, 0, 1, 0);
    surface_reset_target();
    var changes = NovaPartyLook_Changes(picture, levels, rows, NovaPartyLook_Clothes(who));
    surface_set_target(picture);
    for (var i = 0; i < array_length(changes); i++) {
        draw_set_color(changes[i][2]);
        draw_rectangle(changes[i][0], changes[i][1], changes[i][0], changes[i][1], false);
    }
    draw_set_color(c_white);
    return NovaPartyLook_End(canvas, 0, 0);
}

function NovaPartyLook_Free(who) {
    if (global.NovaPartyPalettes[who] != undefined) sprite_delete(global.NovaPartyPalettes[who]);
    global.NovaPartyPalettes[who] = undefined;
    var painted = global.NovaPartyPainted, names = [$"winner{who}", $"head{who}"];
    for (var i = 0; i < array_length(names); i++) if (variable_struct_exists(painted, names[i])) {
        sprite_delete(painted[$ names[i]]);
        variable_struct_remove(painted, names[i]);
    }
}

// How this one holds up what all of them have won, for the end (NovaEnd.gml), and his head on the maps: in the clothes that he came with
function NovaPartyLook_Winner(who) { return NovaOutfit_Pose(who, global.LinkSpr_HoldingItem2, NovaPartyLook_Painted("winner", global.LinkSpr_HoldingItem2, who)); }
function NovaPartyLook_Head(who) { return NovaOutfit_Pose(who, global.LinkSpr_MapIcon, NovaPartyLook_Painted("head", global.LinkSpr_MapIcon, who)); }

function NovaPartyLook_Painted(what, sprite, who) {
    var painted = global.NovaPartyPainted, name = $"{what}{who}", left = sprite_get_xoffset(sprite), top = sprite_get_yoffset(sprite);
    if (!NovaPartyLook_HasDress(who)) return sprite; // the first one, and a hero who has no palette
    if (variable_struct_exists(painted, name)) return painted[$ name];
    var canvas = NovaPartyLook_Begin(sprite_get_width(sprite), sprite_get_height(sprite));
    draw_clear_alpha(c_black, 0);
    PixelRender(false, false, true, global.NovaPartyPalettes[who], 1, false, []);
    draw_sprite(sprite, 0, left, top);
    shader_reset();
    painted[$ name] = NovaPartyLook_End(canvas, left, top);
    return painted[$ name];
}

// A small canvas for a picture that becomes a sprite
function NovaPartyLook_Begin(width, height) {
    var canvas = {picture: surface_create(width, height), world: matrix_get(matrix_world), filter: gpu_get_texfilter()};
    surface_set_target(canvas.picture);
    matrix_set(matrix_world, matrix_build_identity());
    gpu_set_texfilter(false);
    return canvas;
}
function NovaPartyLook_End(canvas, left, top) {
    surface_reset_target();
    matrix_set(matrix_world, canvas.world);
    gpu_set_texfilter(canvas.filter);
    var picture = canvas.picture, made = sprite_create_from_surface(picture, 0, 0, surface_get_width(picture), surface_get_height(picture), false, false, left, top);
    surface_free(picture);
    return made;
}

// What the cap of this one is like, its light side and its shade, and the seam of his tunic. If all of his clothes have his colour: that of the light side and the shade of the tunic
function NovaPartyLook_Clothes(who) {
    static all_clothes = [
        {cap: #54BE4A, shade: #1F7038, seam: #9BE27A, tunic: #4FB844, below: #1F7038},
        {cap: #E8483C, shade: #A81818, seam: #FF6A50, tunic: #E8483C, below: #A01418},
        {cap: #4AACFF, shade: #1F6CD0, seam: #84CAFF, tunic: #3C92F0, below: #1A52A8},
        {cap: #C07AFF, shade: #7F3CCC, seam: #DFAEFF, tunic: #A864EC, below: #6A2CB0}
    ];
    return all_clothes[who];
}

// Which places of the palette get another colour: [column, row, colour]. The heroes have their colours in different rows, but the same ones for the same thing
function NovaPartyLook_Changes(picture, levels, rows, wears) {
    var clothes = global.NovaPartyDress == NovaPartyDress.Clothes && !global.Xmas, changes = [], seams = [#F7DE42, #6AA8FF, #FF9AC0, #FFF8B0];
    var xmas = wears.cap == #E8483C ? NovaPartyLook_Clothes(0) : wears; // the first one's is red then
    for (var row = 0; row < rows; row++) {
        var colour = surface_getpixel(picture, 0, row), changed = undefined;
        if (levels > 1 && surface_getpixel(picture, 2, row) != colour) { // the tunic itself: one row for its light side and one for its shade
            if (clothes) changed = NovaPartyLook_Bright(colour) > 0.6 ? wears.tunic : wears.below;
        } else switch (colour) {
            case #7BBD21: changed = wears.cap; break; // the cap
            case #529410: changed = wears.shade; break;
            case #E83848: changed = xmas.cap; break; // that of Christmas
            case #B81020: changed = xmas.shade; break;
            case #F0D840: changed = xmas.seam; break;
            case #FF7B00:
            case #FF8C00: changed = #FFE9A8; break; // the band on it
            case #F7DE42: changed = clothes ? seams : wears.seam; break;
        }
        if (changed == undefined) continue;
        for (var i = 0; i < levels; i++) array_push(changes, [i + 1, row, is_array(changed) ? changed[min(i, 3)] : changed]);
    }
    return changes;
}

function NovaPartyLook_Bright(colour) { return max(color_get_red(colour), color_get_green(colour), color_get_blue(colour)) / 255; }
