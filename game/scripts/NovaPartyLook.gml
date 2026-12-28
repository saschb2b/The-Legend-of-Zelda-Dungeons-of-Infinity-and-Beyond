// What the second one wears. The colour of a tunic says how good it is, so it can't say who he is as well.
//
// Each hero has a small palette: its first column has the colours that are in his pictures, the others say what becomes of them with a better tunic. The second
// one has a palette of his own with one column more, for the clothes that he comes with. The first one stays as everybody knows him.
// Red and green look alike to some of us. So the second one's band on the cap is nearly white as well, and nothing of the first one is.
// At Christmas the first one has a red cap with a white band already. Then the second one's is green.

enum NovaPartyDress {
    Cap,     // his cap is red, and the seam of his tunic. The tunic itself says how good it is, as always
    Clothes, // all of it is red, and only the seam says how good the tunic is
    Count
}
global.NovaPartyDress = NovaPartyDress.Cap;

#macro NovaPartyGreen #6FD84A // the colours of both on the glass: marks, frames and lights
#macro NovaPartyRed #FF5A48

function NovaPartyLook_Colour(who) { return (who == 0) == !global.Xmas ? NovaPartyGreen : NovaPartyRed; }

// Which column of his palette the hero of this moment wears
function NovaPartyLook_Column() { return max(global.Inventory.ItemData[ItemClass.Tunic].Index, 0) + (beyond_party_now() > 0 && NovaPartyLook_HasDress() ? 1 : 0); }
function NovaPartyLook_HasDress() { return global.NovaPartyPalette != undefined; }
global.NovaPartyPalette = undefined; // the sprite of it
global.NovaPartyPainted = {}; // pictures of him in his clothes

// Of the one who comes in
function NovaPartyLook_Dress() {
    NovaPartyLook_Free();
    var character = global.LinkCharacterIndex, from = global.LinkCharacterPal[character];
    if (from == noone) return;
    var levels = sprite_get_width(from), rows = sprite_get_height(from), canvas = NovaPartyLook_Begin(levels + 1, rows), picture = canvas.picture;
    draw_clear_alpha(c_black, 1);
    draw_sprite_part(from, 0, 0, 0, 1, rows, 0, 0);
    draw_sprite(from, 0, 1, 0);
    surface_reset_target();
    var changes = NovaPartyLook_Changes(picture, levels, rows);
    surface_set_target(picture);
    for (var i = 0; i < array_length(changes); i++) {
        draw_set_color(changes[i][2]);
        draw_rectangle(changes[i][0], changes[i][1], changes[i][0], changes[i][1], false);
    }
    draw_set_color(c_white);
    global.NovaPartyPalette = NovaPartyLook_End(canvas, 0, 0);
    var palettes = [];
    array_copy(palettes, 0, global.LinkCharacterPal, 0, array_length(global.LinkCharacterPal));
    palettes[character] = global.NovaPartyPalette;
    global.LinkCharacterPal = palettes;
}

function NovaPartyLook_Free() {
    if (global.NovaPartyPalette != undefined) sprite_delete(global.NovaPartyPalette);
    var names = variable_struct_get_names(global.NovaPartyPainted);
    for (var i = 0; i < array_length(names); i++) sprite_delete(global.NovaPartyPainted[$ names[i]]);
    global.NovaPartyPalette = undefined;
    global.NovaPartyPainted = {};
}

// How he holds up what both of them have won, for the end (NovaEnd.gml), and his head on the maps: in the clothes that he came with, as the first one is there
function NovaPartyLook_Winner() { return NovaPartyLook_Painted("winner", global.LinkSpr_HoldingItem2); }
function NovaPartyLook_Head(who) { return who == 0 ? global.LinkSpr_MapIcon : NovaPartyLook_Painted("head", global.LinkSpr_MapIcon); }

function NovaPartyLook_Painted(name, sprite) {
    var painted = global.NovaPartyPainted, left = sprite_get_xoffset(sprite), top = sprite_get_yoffset(sprite);
    if (!NovaPartyLook_HasDress()) return sprite;
    if (variable_struct_exists(painted, name)) return painted[$ name];
    var canvas = NovaPartyLook_Begin(sprite_get_width(sprite), sprite_get_height(sprite));
    draw_clear_alpha(c_black, 0);
    PixelRender(false, false, true, global.NovaPartyPalette, 1, false, []);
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

// Which places of the palette get another colour: [column, row, colour]. The heroes have their colours in different rows, but the same ones for the same thing
function NovaPartyLook_Changes(picture, levels, rows) {
    var clothes = global.NovaPartyDress == NovaPartyDress.Clothes && !global.Xmas, changes = [], seams = [#F7DE42, #6AA8FF, #FF9AC0, #FFF8B0];
    for (var row = 0; row < rows; row++) {
        var colour = surface_getpixel(picture, 0, row), changed = undefined;
        if (levels > 1 && surface_getpixel(picture, 2, row) != colour) { // the tunic itself: one row for its light side and one for its shade
            if (clothes) changed = NovaPartyLook_Bright(colour) > 0.6 ? #E8483C : #A01418;
        } else switch (colour) {
            case #7BBD21: changed = #E8483C; break; // the cap
            case #529410: changed = #A81818; break;
            case #E83848: changed = #54BE4A; break; // that of Christmas
            case #B81020: changed = #1F7038; break;
            case #F0D840: changed = #9BE27A; break;
            case #FF7B00:
            case #FF8C00: changed = #FFE9A8; break; // the band on it
            case #F7DE42: changed = clothes ? seams : #FF6A50; break;
        }
        if (changed == undefined) continue;
        for (var i = 0; i < levels; i++) array_push(changes, [i + 1, row, is_array(changed) ? changed[min(i, 3)] : changed]);
    }
    return changes;
}

function NovaPartyLook_Bright(colour) { return max(color_get_red(colour), color_get_green(colour), color_get_blue(colour)) / 255; }
