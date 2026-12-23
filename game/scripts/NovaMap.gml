// The map of the HD-2D view: the rooms of a floor as small raised plates in the floor's own colours, what lies in them as signs, the
// floors of the dungeon at the side, the name of the place and what the signs mean. It says what the flat map says and no more.
// These are functions of oMap, which has:
//   HD           whether this page is shown, the flat map otherwise
//   Symbols      the signs: {sprite, frame, x, y} on the map's 256x256 pixels, a pixel is 8 of a room
//   Legend       the signs that this floor has, one of each kind: {sprite, frame, label}
//   Area         the part of the map that has rooms: {x, y, w, h}
//   Plates       the finished rooms, a surface. PlatesDetail is how many of its pixels one of the map has.

#macro NovaMapMargin 6  // pixels of the map around the rooms

// Ground and walls of the rooms on each floor, as one remembers them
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
        case sLargeMap_Boss: return "Boss";
        case sLargeMap_Crystal: return "Crystal";
        case sLargeMap_LockedDoor: return "Locked";
        case sLargeMap_Down: return "Way on";
        case sLargeMap_Shop: return "Shop";
        case sLargeMap_Kinstone: return "Kinstone";
        case sLargeMap_RodCharger: return "Charger";
        case sLargeMap_Fairy: return "Fairy";
        case sLargeMap_GemPond: return "Gem pond";
        case sLargeMap_Warp: return "Warp";
    }
    return "";
}

function NovaMap_Init(map_owned, compass_owned) {
    HD = NovaHD_On();
    MapOwned = map_owned;
    CompassOwned = compass_owned;
    Symbols = compass_owned ? NovaMap_Symbols() : [];
    Legend = [];
    Plates = -1;
    PlatesDetail = 0;
    if (!HD) return;
    for (var i = 0; i < array_length(Symbols); i++) {
        var known = false;
        for (var k = 0; k < array_length(Legend); k++) known |= Legend[k].sprite == Symbols[i].sprite;
        if (!known) array_push(Legend, {sprite: Symbols[i].sprite, frame: Symbols[i].frame, label: NovaMap_Label(Symbols[i].sprite)});
    }
    Area = NovaMap_Area();
}

function NovaMap_Free() {
    if (surface_exists(Plates)) surface_free(Plates);
}

// Whether a room is on the map, as Map_Init and Map_UpdateExploredRooms decide it
function NovaMap_Shows(_RoomIndex) {
    var village = TemplateCheck(_RoomIndex, RoomTemplateClass.Village, RoomTemplateClass_Village.House);
    var house = village || TemplateCheck(_RoomIndex, RoomTemplateClass.Mines, RoomTemplateClass_Mines.House);
    if (Room.Visited && (!house || global.Level.Index == DungeonLevel.Start)) return true;
    if (!MapOwned || house || Room.Secret != -1) return false;
    if (!global.Level.IsBossLevel && TemplateCheck(_RoomIndex, RoomTemplateClass.Other, RoomTemplateClass_Other.Boss)) return false;
    if (global.Level.Index != DungeonLevel.Mines) return true;
    var cave = Room.GridY >= 5 || (Room.GridY == 4 && Room.GridX != 4 && Room.GridX != 5);
    return !cave && !(Room.GridX == 5 && Room.GridY == 1);
}

function NovaMap_Area() {
    var left = 256;
    var top = 256;
    var right = 0;
    var bottom = 0;
    for (var _RoomIndex = 0; _RoomIndex < global.Level.RoomCount; _RoomIndex++) {
        if (!NovaMap_Shows(_RoomIndex)) continue;
        left = min(left, Room.MapX);
        top = min(top, Room.MapY);
        right = max(right, Room.MapX + Room.MapW);
        bottom = max(bottom, Room.MapY + Room.MapH);
    }
    if (right <= left) return {x: 0, y: 0, w: 256, h: 256};
    return {x: left, y: top, w: right - left, h: bottom - top};
}

// The rooms in the colours of the flat map, for shd_NovaMap. Doors are red where one has been and green elsewhere.
function NovaMap_DrawRooms() {
    if (!surface_exists(global.MapSurface)) global.MapSurface = surface_create(256, 256);
    surface_set_target(global.MapSurface);
    draw_clear_alpha(c_black, 0);
    if (MapOwned) draw_sprite(global.Level.Map_Sprite_All, 0, 0, 0);
    draw_sprite(global.Level.Map_Sprite_Explored, 0, 0, 0);
    if (CompassOwned) {
        if (MapOwned) draw_sprite_ext(global.Level.Map_Sprite_Doors_All, 0, 0, 0, 1, 1, 0, c_lime, 1);
        draw_sprite_ext(global.Level.Map_Sprite_Doors_Explored, 0, 0, 0, 1, 1, 0, c_red, 1);
    }
    surface_reset_target();
}

// Makes the plates, `detail` pixels for one of the map, with a margin for shadows
function NovaMap_MakePlates(detail) {
    if (surface_exists(Plates) && PlatesDetail == detail) return;
    NovaMap_Free();
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_build_identity());
    NovaMap_DrawRooms();
    PlatesDetail = detail;
    Plates = surface_create((Area.w + 2 * NovaMapMargin) * detail, (Area.h + 2 * NovaMapMargin) * detail);
    var link = NovaMap_Link();
    surface_set_target(Plates);
    draw_clear_alpha(c_black, 0);
    NovaMap_SetShader(global.Level.Index, link.x, link.y);
    draw_surface_part_ext(global.MapSurface, Area.x - NovaMapMargin, Area.y - NovaMapMargin, Area.w + 2 * NovaMapMargin, Area.h + 2 * NovaMapMargin, 0, 0, detail, detail, c_white, 1);
    NovaMap_EndShader();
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

function NovaMap_Layout() {
    var view = {x: 49, y: -30, w: 272, h: 284, tower_x: 16, tower_y: -28, side_x: 328, side_w: 66};
    // As large as it fits, but small places don't become giants
    view.zoom = min((view.w - 10) / (Area.w + 2), (view.h - 12) / (Area.h + 5), 1.5);
    view.left = view.x + (view.w - Area.w * view.zoom) / 2;
    view.top = view.y + (view.h - Area.h * view.zoom) / 2 + view.zoom;
    return view;
}

function NovaMap_DrawRoomsPage(view) {
    var ui = global.NovaUI;
    NovaMap_MakePlates(clamp(ceil(view.zoom * ui.pixels * 1.4), 2, 7));
    var shown = view.zoom / PlatesDetail;
    draw_surface_ext(Plates, view.left - NovaMapMargin * view.zoom, view.top - NovaMapMargin * view.zoom, shown, shown, 0, c_white, ui.alpha);
    for (var i = 0; i < array_length(Symbols); i++) {
        var sign = Symbols[i];
        NovaUI_Sprite(sign.sprite, sign.frame, view.left + (sign.x - Area.x) * view.zoom, view.top + (sign.y - Area.y - 1.5) * view.zoom, max(1.25, view.zoom), 1, c_white, 0.8);
    }
    var link = NovaMap_Link();
    NovaUI_Sprite(global.LinkSpr_MapIcon, 0, view.left + (link.x - Area.x) * view.zoom, view.top + (link.y - Area.y + 10) * view.zoom, max(1.25, view.zoom), 1, c_white, 0.9);
}

// The floors of the dungeon, the first one above, with what the status panel shows of them: bosses that are left, the village, the mines, tents
function NovaMap_DrawTower(view) {
    var here = global.Level.Index;
    var step = 21.8;
    for (var i = 1; i < DungeonLevels; i++) {
        var py = view.tower_y + (i - 1) * step;
        var colors = global.NovaMapColors[i][0];
        var known = i <= here;
        var color = known ? make_color_rgb(colors[0], colors[1], colors[2]) : #3A3250;
        NovaUI_Fill(view.tower_x, py + 3, 26, 14, merge_color(color, c_black, 0.6), 1, 2);
        NovaUI_Fill(view.tower_x, py, 26, 14, color, known ? 1 : 0.9, 2, 0.12);
        NovaUI_Text(view.tower_x + 13, py - 0.6, string(i), 0.95, i == here ? c_white : (known ? NovaCream : NovaQuiet), 0.5, known ? 1 : 0.7);
        if (i == here) NovaUI_Cursor(undefined, view.tower_x, py, 26, 16);
    }
    // Beside them bosses, the village, the mines, and the tents between two floors
    var signs = [[3, 0], [7, 0], [11, 0], [13, 0], [6, 1], [10, 2], [3.5, 3], [5.5, 3], [7.5, 3], [9.5, 3], [11.5, 3]];
    var bosses = oHUD.BossesDefeated;
    for (var i = 0; i < array_length(signs); i++) {
        var at = signs[i][0];
        var past = i < 4 ? i < bosses : at < here;
        NovaUI_Sprite(sHUD_DungeonIcons, signs[i][1], view.tower_x - 11, view.tower_y + (at - 1) * step + 3.5, 1, past ? 0.4 : 1);
    }
}

function NovaMap_DrawSide(view) {
    var px = view.side_x + view.side_w / 2;
    var words = string_split(NovaFloor_Name(global.Level.Index), " ", true);
    var py = -26;
    for (var i = 0; i < array_length(words); i++) {
        NovaUI_Heading(px, py, words[i], min(13, 66 / NovaUI_HeadingWidth(words[i], 1)), 0.5);
        py += 13;
    }
    NovaUI_Line(view.side_x + 4, py + 3, view.side_w - 8, 0.8, NovaGold);
    if (global.Level.Index > 0) NovaUI_Text(px, py + 9, "Floor " + string(global.Level.Index), 0.95, NovaGold, 0.5);
    py += 34;
    for (var i = 0; i < array_length(Legend); i++) {
        var sign = Legend[i];
        NovaUI_Icon(sign.sprite, sign.frame, view.side_x, py - 1, 15);
        NovaUI_Text(view.side_x + 19, py, sign.label, 0.9, NovaCream);
        py += 18;
    }
}

// Over the finished picture, in pixels of the window
function NovaMap_DrawOver() {
    NovaMenu_Backdrop(oRender.NovaFrame, NovaUI_Ease(Alpha));
    NovaUI_BeginPage(0, 0, display_get_gui_width(), display_get_gui_height());
    global.NovaUI.alpha = NovaUI_Ease(Alpha);
    var view = NovaMap_Layout();
    NovaUI_Panel(view.x, view.y, view.w, view.h);
    if (!global.MapHidden) NovaMap_DrawRoomsPage(view);
    else NovaUI_Text(view.x + view.w / 2, view.y + view.h / 2 - 8, "The map is hidden.", 1.1, NovaQuiet, 0.5);
    NovaMap_DrawTower(view);
    NovaMap_DrawSide(view);
    NovaMenu_Hints([], "Close");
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
