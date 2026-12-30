// Heroes of our own. The rooms have them as bodies in 3D (engine/view/hero_figure.h), which move by what the game's own hero does. So the game needs nothing else of
// them than a sheet for all that it counts and measures, which is Link's. For the menus there are pictures of them (engine/tools/models/hero/menu.py).

// Whether this copy of the game has them. Until they are whole only that for tests does (game/later.txt), and the menus know nine heroes
global.NovaOwnIsHere = file_exists("models/heroes/taper.glb");

function NovaOwn_Is(character) { return global.NovaOwnIsHere && character == LinkCharacter.Taper; }

// They are read when somebody looks at them for the first time
function NovaOwn_Pictures(character) {
    static pictures = sprite_add("models/heroes/taper-menu.png", 13, false, false, 20 * NovaOwnFine, 32 * NovaOwnFine);
    return pictures;
}

function NovaOwn_Head(character) {
    static head = sprite_add("models/heroes/taper-head.png", 1, false, false, 0, 0);
    return head;
}

// On the map and in the list of floors, where the game takes a head out of the sheet
function NovaOwn_DrawHead(character) {
    if (!NovaOwn_Is(character)) return false;
    draw_sprite(NovaOwn_Head(character), 0, 0, 0);
    return true;
}

#macro NovaOwnFine 7  // so all of them side by side are no wider than any graphics chip takes

// As NovaFigure_Draw. The poses are those of NovaPose.
function NovaOwn_Draw(character, pose, px, py, scale, alpha, colour, shade) {
    var pictures = NovaOwn_Pictures(character), size = scale / NovaOwnFine, filter = gpu_get_texfilter();
    alpha *= global.NovaUI.alpha;
    gpu_set_texfilter(true);
    for (var i = 0; i < 3 && shade > 0; i++) draw_sprite_ext(pictures, pose, px + (i - 1) * 0.6 * scale, py + (0.7 + (i mod 2) * 0.7) * scale, size, size, 0, c_black, alpha * shade * 0.6);
    draw_sprite_ext(pictures, pose, px, py, size, size, 0, colour, alpha);
    gpu_set_texfilter(filter);
}

// For the end: he holds up what he has won, with both hands
#macro NovaOwnWins 12
function NovaOwn_DrawWinner(px, py, scale, colour, shade) {
    if (!NovaOwn_Is(global.LinkCharacterIndex) || NovaOutfit_Wearing(0)) return false;
    NovaOwn_Draw(global.LinkCharacterIndex, NovaOwnWins, px, py, scale, 1, colour, shade);
    return true;
}

// As NovaFigure_Mirror
function NovaOwn_Mirror(character, pose, px, py, scale, depth, alpha, colour) {
    var pictures = NovaOwn_Pictures(character), size = scale / NovaOwnFine, filter = gpu_get_texfilter(), wide = sprite_get_width(pictures);
    var feet = sprite_get_yoffset(pictures) + NovaOwnFine, last = min(depth, 12 * scale);
    gpu_set_texfilter(true);
    for (var i = 0; i * scale < last; i++) {
        draw_sprite_part_ext(pictures, pose, 0, feet - (i + 1) * NovaOwnFine, wide, NovaOwnFine, px - sprite_get_xoffset(pictures) * size, py + (i + 1) * scale, size, -size, colour,
            alpha * global.NovaUI.alpha * (1 - i * scale / last));
    }
    gpu_set_texfilter(filter);
}

// The game's flat picture shows everybody in large pixels. A hero of ours the engine draws like that, from the same body as in the rooms (engine/view/flat_hero.h), and takes
// the place of this function. False: it cannot, and Link stays there.
function NovaOwn_Paint(page, sprite, picture, px, py, lit, passed) { return false; }

#macro NovaOwnPage 64  // as HeroFigure::kPage
#macro NovaOwnFeet 45  // The middle of his feet is a row below the hero's place

// Whether his blade, shield and bow are in that picture already
function NovaOwn_IsFlat() { return NovaOwn_Is(global.LinkCharacterIndex) && !NovaHD_On() && !NovaOutfit_Wearing(); }

// Now, for the hero himself. `goes`: he moves. Of his picture only so many rows are drawn, from the top
function NovaOwn_DrawFlat(px, py, goes = !global.Paused, sprite = sprite_index, picture = image_index, rows = NovaOwnPage) {
    static pages = [];  // one for each player
    if (!NovaOwn_IsFlat()) return false;
    var who = max(beyond_party_now(), 0);
    while (array_length(pages) <= who) array_push(pages, -1);
    if (!surface_exists(pages[who])) pages[who] = surface_create(NovaOwnPage, NovaOwnPage);
    if (!NovaOwn_Paint(pages[who], sprite, picture, px, py, global.Inventory.ItemData[ItemClass.Lamp].Index >= 0, goes)) return false;
    draw_surface_part(pages[who], 0, 0, NovaOwnPage, rows, px - NovaOwnPage / 2, py - NovaOwnFeet);
    return true;
}
// On the stairs of the flat picture, whose doorway cuts him off: so far has Link gone in each of his drawings there. It is drawn onto a surface as large as the doorway.
function NovaOwn_DrawOnStairs(left, top) {
    static ways = [
        [[0, 0], [0, -1], [0, -1], [0, -2], [0, -2], [0, -3], [-2, -4], [-2, -5], [-3, -5], [-4, -4], [-4, -5], [-5, -5], [-6, -5], [-6, -4], [-7, -4], [-8, -3], [-9, -4], [-9, -3], [-10, -3], [-12, -2]],
        [[], [], [7, -12], [8, -10], [5, -10], [4, -10], [3, -8], [2, -7], [1, -6], [0, -3], [0, -2]],
        [[0, 0], [0, 1], [0, 2], [0, 4], [0, 5], [0, 6], [0, 7], [1, 9], [1, 10], [2, 12], [3, 13], [4, 15], [6, 15], [6, 17], [7, 18], [8, 19], [9, 19], [10, 20], [11, 21], [13, 21]],
        [[], [], [-12, 5], [-11, 5], [-10, 4], [-8, 4], [-8, 4], [-5, 3], [-3, 3], [-1, 4], [0, 1], [0, 0]]
    ];
    if (!NovaOwn_IsFlat()) return false;
    var here = array_get_index([global.LinkSpr_Descending_Top1, global.LinkSpr_Descending_Top2, global.LinkSpr_Descending_Bottom1, global.LinkSpr_Descending_Bottom2], sprite_index);
    if (here < 0) return false;
    var way = ways[here], picture = floor(image_index), goes = picture < array_length(way) ? way[picture] : [];
    return array_length(goes) == 0 || NovaOwn_DrawFlat(left + goes[0], top + goes[1]);
}
// So much lower is a find there that a hero of ours holds up: her arms are shorter than Link's. In the rooms the engine lays it on her fist
function NovaOwn_LowersFind() {
    if (!NovaOwn_IsFlat()) return 0;
    with (oLink) return State == LinkState.HoldingItem && ItemHolding == other.id ? 4 : 0;
    return 0;
}
function NovaOwn_DrawDead() {
    with (oLink) return NovaOwn_DrawFlat(x, y, true);
    return false;
}
