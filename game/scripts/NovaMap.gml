// What the map knows: which rooms are on it, what lies in them, where the hero is. NovaMapSheet.gml draws the page of the HD-2D view from
// it, which says what the flat map says and no more. Functions of oMap, which has:
//   HD           whether this page is shown, the flat map otherwise
//   Symbols      the signs: {sprite, frame, x, y} on the map's 256x256 pixels, a pixel is 8 of a room
//   Legend       the signs that this floor has, one of each kind: {sprite, frame, label}
//   Area         the part of the map that has rooms: {x, y, w, h}
// Below there are also single rooms as small raised plates, for the options and for players without a picture (NovaMap_MakeRoom).

// Ground and walls of such a room on each floor, as one remembers them
global.NovaMapColors = [
    [[70, 130, 70], [28, 84, 60]],
    [[122, 142, 164], [196, 164, 84]],
    [[60, 84, 110], [98, 80, 158]],
    [[112, 108, 72], [124, 136, 150]],
    [[104, 90, 60], [134, 112, 90]],
    [[52, 104, 116], [100, 116, 146]],
    [[124, 164, 100], [70, 110, 60]],
    [[170, 126, 54], [196, 138, 96]],
    [[104, 92, 110], [168, 172, 100]],
    [[86, 120, 190], [70, 96, 200]],
    [[112, 72, 44], [140, 84, 50]],
    [[104, 84, 74], [150, 124, 90]],
    [[150, 60, 80], [122, 92, 150]],
    [[120, 96, 130], [150, 60, 80]],
    [[88, 106, 144], [156, 134, 116]]  // the small room in the options, which is no floor
];

// What is marked on the map of somebody who has a compass
function NovaMap_Symbols() {
    var found = [];
    if (global.Level.IsBossLevel) {
        var boss = global.Level.DungeonTemplate.Rooms[global.Level.RoomIndex_Boss];
        array_push(found, {sprite: sLargeMap_Boss, frame: 0, x: boss.x / 8 + 9, y: boss.y / 8 + 8});
    }
    for (var i = 0; i < ds_list_size(global.LargeMapItems); i++) {
        var thing = global.LargeMapItems[| i];
        var where = global.Level.Rooms[thing.RoomIndex];
        if (where.Secret != -1 && !where.Visited) continue;
        var px = round(thing.x / 8);
        var py = round(thing.y / 8);
        switch (thing.object_index) {
            case oCrystalSwitch: array_push(found, {sprite: sLargeMap_Crystal, frame: global.Level.SwitchBlock_ActiveColor, x: px, y: py + 4}); break;
            case oDoor:
                var beside = thing.Location == "Left" || thing.Location == "Right";
                var above = thing.Location == "Top" || thing.Location == "Bottom";
                px += above ? 2 : beside;
                py += beside;
                if (thing.Status == DoorStatus.Locked) array_push(found, {sprite: sLargeMap_LockedDoor, frame: 0, x: px, y: py + 1});
                if (thing.Status == DoorStatus.Exit) array_push(found, {sprite: sLargeMap_Down, frame: 0, x: px, y: py + 1});
                break;
            case oKeyBlock: array_push(found, {sprite: sLargeMap_LockedDoor, frame: 0, x: px + 1, y: py}); break;
            case oShop: array_push(found, {sprite: sLargeMap_Shop, frame: 0, x: px + thing.TileW / 2 - 1, y: py + thing.TileH / 2 - 1}); break;
            case oItem_Kinstone_Main: array_push(found, {sprite: sLargeMap_Kinstone, frame: thing.Index, x: px, y: py + 4}); break;
            case oRodCharger:
                // In the village it stands in a house. The map has it where that house is.
                if (global.Level.Index == DungeonLevel.Village) {
                    where = global.Level.Rooms[global.Level.Map_RoomIndex[2][3]];
                    array_push(found, {sprite: sLargeMap_RodCharger, frame: 0, x: where.MapX + 33, y: where.MapY + 41});
                } else array_push(found, {sprite: sLargeMap_RodCharger, frame: 0, x: px, y: py});
                break;
            case oFairy_Health:
            case oItem_Fairy: array_push(found, {sprite: sLargeMap_Fairy, frame: 0, x: where.MapX + 7, y: where.MapY + 7}); break;
            case oGemPondWater: array_push(found, {sprite: sLargeMap_GemPond, frame: 0, x: where.MapX + 8, y: where.MapY + 8}); break;
            case oWarp: array_push(found, {sprite: sLargeMap_Warp, frame: 0, x: px - 3, y: py - 3}); break;
        }
    }
    return found;
}

function NovaMap_Label(sprite) {
    switch (sprite) {
        case sLargeMap_Boss: return Say("play.map.boss");
        case sLargeMap_Crystal: return Say("play.map.crystal");
        case sLargeMap_LockedDoor: return Say("play.map.locked");
        case sLargeMap_Down: return Say("play.map.way_on");
        case sLargeMap_Shop: return Say("play.map.shop");
        case sLargeMap_Kinstone: return Say("play.map.kinstone");
        case sLargeMap_RodCharger: return Say("play.map.charger");
        case sLargeMap_Fairy: return Say("play.map.fairy");
        case sLargeMap_GemPond: return Say("play.map.gem_pond");
        case sLargeMap_Warp: return Say("play.map.warp");
    }
    return "";
}

function NovaMap_Init(map_owned, compass_owned) {
    // When the page moves from one LCD to the other, keep the same paper in either room view.
    HD = NovaHD_On() || (NovaWindow_CompactHD() && global.NovaCompanionWanted);
    MapOwned = map_owned;
    CompassOwned = compass_owned;
    Symbols = compass_owned && !global.MapHidden ? NovaMap_Symbols() : [];
    Legend = [];
    Plan = -1;
    Sheet = -1;
    SheetPixels = 0;
    SheetMore = 0;
    SheetButton = "";
    if (!HD) return;
    Legend = NovaMap_Legend(Symbols);
    Area = NovaMap_Area();
}

function NovaMap_Legend(symbols) {
    var signs = [];
    for (var i = 0; i < array_length(symbols); i++) {
        var known = false, symbol = symbols[i];
        for (var k = 0; k < array_length(signs); k++) known |= signs[k].sprite == symbol.sprite;
        if (!known) array_push(signs, {sprite: symbol.sprite, frame: symbol.frame, label: NovaMap_Label(symbol.sprite)});
    }
    return signs;
}

// Whether a room is on the map, as Map_Init and Map_UpdateExploredRooms decide it
function NovaMap_Shows(_RoomIndex, have_map) {
    var village = TemplateCheck(_RoomIndex, RoomTemplateClass.Village, RoomTemplateClass_Village.House);
    var house = village || TemplateCheck(_RoomIndex, RoomTemplateClass.Mines, RoomTemplateClass_Mines.House);
    if (Room.Visited && (!house || global.Level.Index == DungeonLevel.Start)) return true;
    if (!have_map || house || Room.Secret != -1) return false;
    // A rotated floor can have several possible boss rooms. Only one was drawn.
    if ((!global.Level.IsBossLevel || _RoomIndex != global.Level.RoomIndex_Boss)
        && TemplateCheck(_RoomIndex, RoomTemplateClass.Other, RoomTemplateClass_Other.Boss)) return false;
    if (!sprite_exists(Room.MapSpr)) return false;
    if (global.Level.Index != DungeonLevel.Mines) return true;
    var cave = Room.GridY >= 5 || (Room.GridY == 4 && Room.GridX != 4 && Room.GridX != 5);
    return !cave && !(Room.GridX == 5 && Room.GridY == 1);
}

function NovaMap_Area(have_map = MapOwned) {
    var left = 256;
    var top = 256;
    var right = 0;
    var bottom = 0;
    for (var _RoomIndex = 0; _RoomIndex < global.Level.RoomCount; _RoomIndex++) {
        if (!NovaMap_Shows(_RoomIndex, have_map)) continue;
        left = min(left, Room.MapX);
        top = min(top, Room.MapY);
        right = max(right, Room.MapX + Room.MapW);
        bottom = max(bottom, Room.MapY + Room.MapH);
    }
    if (right <= left) return {x: 0, y: 0, w: 256, h: 256};
    return {x: left, y: top, w: right - left, h: bottom - top};
}

// The rooms in the colours of the flat map, for shd_NovaMap. Doors are red where one has been and green elsewhere.
function NovaMap_DrawRooms(have_map = MapOwned, have_compass = CompassOwned) {
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_build_identity());
    if (!surface_exists(global.MapSurface)) global.MapSurface = surface_create(256, 256);
    surface_set_target(global.MapSurface);
    draw_clear_alpha(c_black, 0);
    if (have_map) draw_sprite(global.Level.Map_Sprite_All, 0, 0, 0);
    draw_sprite(global.Level.Map_Sprite_Explored, 0, 0, 0);
    if (have_compass) {
        if (have_map) draw_sprite_ext(global.Level.Map_Sprite_Doors_All, 0, 0, 0, 1, 1, 0, c_lime, 1);
        draw_sprite_ext(global.Level.Map_Sprite_Doors_Explored, 0, 0, 0, 1, 1, 0, c_red, 1);
    }
    surface_reset_target();
    matrix_set(matrix_world, world);
}

// The light of the hero falls on a place of the map
function NovaMap_SetShader(floor_index, hero_x, hero_y, height = 1, shade = 1, light = 1) {
    var colors = global.NovaMapColors[clamp(floor_index, 0, array_length(global.NovaMapColors) - 1)];
    gpu_set_blendenable(false);
    shader_set(shd_NovaMap);
    shader_set_uniform_f(shader_get_uniform(shd_NovaMap, "FloorColor"), colors[0][0] / 255, colors[0][1] / 255, colors[0][2] / 255);
    shader_set_uniform_f(shader_get_uniform(shd_NovaMap, "WallColor"), colors[1][0] / 255, colors[1][1] / 255, colors[1][2] / 255);
    shader_set_uniform_f(shader_get_uniform(shd_NovaMap, "Hero"), hero_x, hero_y);
    shader_set_uniform_f(shader_get_uniform(shd_NovaMap, "Look"), height, shade, light);
}

function NovaMap_EndShader() {
    shader_reset();
    gpu_set_blendenable(true);
}

function NovaMap_Link() {
    return oLink.House_Inside ? {x: oLink.House_OldX / 8, y: oLink.House_OldY / 8} : {x: oLink.x / 8, y: oLink.y / 8};
}

// On the Classic map the rooms stay put while friends can move, change clothes or leave.
// Use the same 256-pixel map and origin as the blinking head made by oMap.
function NovaMap_DrawFriends(lift) {
    var friends = NovaPartyStatus_FriendsOnMap();
    NovaUI_Begin(MapX, MapY + lift, MapScale);
    gpu_set_texfilter(false);
    for (var i = 0; i < array_length(friends); i++) {
        var friend = friends[i], y = friend.y + 12;
        draw_sprite_ext(NovaPartyLook_Head(friend.who), 0, friend.x, y, 1, 1, 0, c_white, Alpha);
        NovaPartyStatus_Stones(friend.x, y - 23, friend.who, Alpha);
    }
    NovaUI_End();
}

// One small room as the map would show it, for the pictures of players without one of their own. `look` is how high, shaded and lit it is.
// Answers the surface
function NovaMap_MakeRoom(floor_index, width, height, detail, look = [1, 1, 1]) {
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_build_identity());
    var plan = surface_create(256, 256);
    surface_set_target(plan);
    draw_clear_alpha(c_black, 0);
    var left = 6;
    var right = width - 7;
    var top = 7;
    var bottom = height - 5;
    draw_set_color(MapColor_WallsUpper);
    draw_rectangle(left, top, right, bottom, false);
    draw_set_color(MapColor_OutOfBounds);
    draw_rectangle(left + 2, top + 2, right - 2, bottom - 2, false);
    // A door above, and a corner that is another one on each floor
    draw_rectangle(width div 2 - 2, top, width div 2 + 1, top + 2, false);
    draw_set_color(MapColor_WallsUpper);
    if (floor_index mod 3 == 1) draw_rectangle(right - 9, top, right, top + 6, false);
    if (floor_index mod 3 == 2) draw_rectangle(left, bottom - 6, left + 8, bottom, false);
    draw_set_color(c_white);
    surface_reset_target();

    var made = surface_create(width * detail, height * detail);
    surface_set_target(made);
    draw_clear_alpha(c_black, 0);
    NovaMap_SetShader(floor_index, width / 2, height * 0.6, look[0], look[1], look[2]);
    draw_surface_part_ext(plan, 0, 0, width, height, 0, 0, detail, detail, c_white, 1);
    NovaMap_EndShader();
    surface_reset_target();
    surface_free(plan);
    matrix_set(matrix_world, world);
    return made;
}
