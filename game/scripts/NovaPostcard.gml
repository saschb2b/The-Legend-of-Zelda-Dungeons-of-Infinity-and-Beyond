// A small picture of the place where a player has saved, for the menus. It lies beside the save as a file of its own, 320x240 pixels,
// and nothing goes wrong without it: then the menus show a small room in the colours of the floor.

#macro NovaPostcardW 320
#macro NovaPostcardH 240

// The pictures that a menu has loaded, one for each player: undefined before it has looked for one, -1 if there is none
global.NovaPostcards = array_create(5, undefined);
global.NovaPostcardRooms = array_create(5, -1);

function NovaPostcard_File(player, floor_index) { return "place-" + string(player) + "-" + string(floor_index) + ".png"; }

function NovaFloor_Name(floor_index) { return floor_index > 0 && floor_index < array_length(global.DungeonNames) ? global.DungeonNames[floor_index] : Say("play.places.forest"); }

// Takes the picture when the game saves: the room as the player sees it
function NovaPostcard_Keep() {
    NovaPostcard_Remove(global.UserIndex);
    if (!instance_exists(oRender) || !surface_exists(oRender.NovaFrame) || !is_struct(global.Level)) return;
    var picture = surface_create(NovaPostcardW, NovaPostcardH);
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    surface_set_target(picture);
    draw_clear_alpha(c_black, 1);
    // Around the hero, a bit more than half of the picture's width
    var link = NovaHD_Point(oLink.x, oLink.y);
    var part_w = 640;
    var part_h = 560;
    draw_surface_part_ext(oRender.NovaFrame, clamp(link[0] * 4 - part_w / 2, 0, 1024 - part_w), clamp(link[1] * 4 - part_h / 2, 0, 896 - part_h), part_w, part_h,
        0, 0, NovaPostcardW / part_w, NovaPostcardH / part_h, c_white, 1);
    surface_reset_target();
    gpu_set_texfilter(filter);
    surface_save_part(picture, NovaPostcard_File(global.UserIndex, global.Level.Index), 0, 0, NovaPostcardW, NovaPostcardH);
    surface_free(picture);
}

function NovaPostcard_Remove(player) {
    for (var i = 0; i < DungeonLevels; i++) {
        var name = NovaPostcard_File(player, i);
        if (file_exists(name)) file_delete(name);
    }
    NovaPostcard_Forget(player);
}

function NovaPostcard_Forget(player) {
    var picture = global.NovaPostcards[player];
    if (picture != undefined && picture != -1 && sprite_exists(picture)) sprite_delete(picture);
    global.NovaPostcards[player] = undefined;
    if (surface_exists(global.NovaPostcardRooms[player])) surface_free(global.NovaPostcardRooms[player]);
    global.NovaPostcardRooms[player] = -1;
}

function NovaPostcards_Forget() { for (var i = 0; i < global.MaxUsers; i++) NovaPostcard_Forget(i); }

function NovaPostcard_Picture(player, floor_index) {
    if (global.NovaPostcards[player] == undefined) {
        var name = NovaPostcard_File(player, floor_index);
        global.NovaPostcards[player] = file_exists(name) ? sprite_add(name, 1, false, false, 0, 0) : -1;
    }
    return global.NovaPostcards[player];
}

function NovaPostcard_Draw(player, summary, x, y, width, height, alpha = 1) {
    var picture = summary.saved ? NovaPostcard_Picture(player, summary.floor) : -1;
    if (picture != -1 && sprite_exists(picture)) draw_sprite_stretched_ext(picture, 0, x, y, width, height, c_white, alpha * global.NovaUI.alpha);
    else NovaPostcard_DrawRoom(player, summary, x, y, width, height, alpha);
    // A thin line around it, as around everything of glass
    NovaUI_DrawGlass({glass: [0, 0, 0, 0], line: [0.973, 0.816, 0.376, 0.55], shape: [0, 0.2, 0.4, 0], shade: [0, 0, 0, 0], sheen: 0}, x, y, width, height, alpha);
}

// A small room in the colours of the floor with the hero in it
function NovaPostcard_DrawRoom(player, summary, x, y, width, height, alpha) {
    NovaUI_Fill(x, y, width, height, #171220, alpha, 0, 0.08);
    var detail = max(1, ceil(global.NovaUI.pixels * width / 44));
    if (!surface_exists(global.NovaPostcardRooms[player])) global.NovaPostcardRooms[player] = NovaMap_MakeRoom(summary.floor, 44, 33, detail);
    var scale = width / surface_get_width(global.NovaPostcardRooms[player]);
    draw_surface_ext(global.NovaPostcardRooms[player], x, y, scale, scale, 0, c_white, alpha * global.NovaUI.alpha);
    NovaFigure_Draw(summary.character, NovaPose.Down, x + width / 2, y + height * 0.66, height / 57, alpha);
}
