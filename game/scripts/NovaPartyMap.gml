// The map in the part of the window that is left over where three pictures stand and four would fit: the floor in ink like the page of the map (NovaMapSheet.gml), and on it everybody's
// head with his stones, so that they find each other. What one of them knows all of them see. It is only there to look at.
// The sheet is painted anew when something on it changes, and the heads come over it in every picture. It is drawn below all pictures (NovaPartySight_Under), in pixels of its own part.

#macro NovaPartyMapEdge 6    // units of the window around the sheet,
#macro NovaPartyMapInside 9  // between its edge and the rooms,
#macro NovaPartyMapTitle 27  // and above them for the name of the floor
#macro NovaPartyMapMost 1.9  // a pixel of the map is never larger, or a few rooms would be giants

// With the variables that the functions of oMap read (NovaMap.gml)
global.NovaPartyMap = NovaPartyMap_New();

function NovaPartyMap_New() {
    return {MapOwned: false, CompassOwned: false, Symbols: [], Legend: [], Area: undefined, Plan: -1, sheet: -1, hidden: false, seen: "", asked: undefined, view: undefined};
}

// As soon as nothing is left over it needs no memory
function NovaPartyMap_Free(map = global.NovaPartyMap) {
    if (surface_exists(map.sheet)) surface_free(map.sheet);
    map.sheet = -1;
    map.asked = undefined;
}

// `place`: left, top, width and height in the window
function NovaPartyMap_Draw(place) {
    beyond_party_draw_in(place[0], place[1], place[2], place[3]);
    var map = global.NovaPartyMap, scale = NovaStatus_Scale(NovaHUDLayout(place[2], place[3])), size = [place[2], place[3], scale];
    if (map.asked == undefined || abs(current_time - map.asked) >= 100) NovaPartyMap_Ask(map);
    NovaUI_Begin(0, 0, scale);
    if (!surface_exists(map.sheet) || map.view.seen != map.seen || !array_equals(map.view.size, size)) NovaPartyMap_Paint(map, size);
    NovaUI_DrawSurface(map.sheet, 0, 0, 1);
    if (!map.hidden) NovaPartyMap_DrawHeads(map);
    NovaUI_End();
    beyond_party_draw_in();
}

// To ask for everything takes longer than to draw it, so that is done ten times a second
function NovaPartyMap_Ask(map, personal = false) {
    var before = beyond_party_now();
    map.asked = current_time;
    // A personal screen has exactly the map its owner can open. The spare fourth part of a shared window has everybody's.
    map.MapOwned = oHUD.DrawMap;
    map.CompassOwned = oHUD.DrawCompass;
    map.hidden = global.MapHidden;
    if (!personal) {
        for (var i = 0; i >= 0; i = beyond_party_next(i)) {
            beyond_party_turn(i);
            map.MapOwned |= oHUD.DrawMap;
            map.CompassOwned |= oHUD.DrawCompass;
            map.hidden &= global.MapHidden;
        }
        beyond_party_turn(before);
    }
    map.Symbols = map.CompassOwned && !map.hidden ? NovaMap_Symbols() : [];
    map.seen = string(global.Level.Index) + "," + string(global.Level.RoomsVisted) + "," + string(map.MapOwned) + string(map.CompassOwned) + string(map.hidden);
    for (var i = 0; i < array_length(map.Symbols); i++) map.seen += "," + string(map.Symbols[i].sprite) + ":" + string(map.Symbols[i].frame) + ":" + string(map.Symbols[i].x) + ":" + string(map.Symbols[i].y);
}

function NovaPartyMap_Paint(map, size, tabs = false) {
    var scale = size[2], width = size[0] / scale, height = size[1] / scale, edge = NovaPartyMapEdge, inside = NovaPartyMapInside, name = NovaFloor_Name(global.Level.Index);
    with (map) Area = NovaMap_Area();
    var side = tabs ? 36 : 0;
    var free_w = width - side - 2 * (edge + inside), free_h = height - 2 * edge - inside - NovaPartyMapTitle, zoom = min(free_w / map.Area.w, free_h / map.Area.h, NovaPartyMapMost);
    map.view = {size: size, seen: map.seen, zoom: zoom, left: (width + side - map.Area.w * zoom) / 2, top: edge + NovaPartyMapTitle + (free_h - map.Area.h * zoom) / 2};
    if (!map.hidden) with (map) NovaMap_PaintPlan(view, tabs);
    map.sheet = NovaUI_BeginSurface(map.sheet, size[0], size[1], 0, 0, scale);
    NovaParchment_BeginInk();
    // Not as bright as the page, because it stays beside dark pictures
    var strip = {tabs_x: edge + 3, tabs_y: edge + 3, tab_step: (height - 2 * edge - 2) / 13};
    if (tabs) for (var i = 1; i < DungeonLevels; i++) if (i != global.Level.Index) NovaMap_PaintTab(strip, i);
    NovaParchment_Draw(edge + side, edge, width - side - 2 * edge, height - 2 * edge, global.Level.Index + 1, {folds_x: 3, folds_y: 1, shade: 5, light: merge_color(NovaParchment_Light(), c_black, 0.22)});
    if (tabs && global.Level.Index > 0) NovaMap_PaintTab(strip, global.Level.Index);
    NovaUI_Heading((width + side) / 2, edge + 8, name, min(14, free_w / NovaUI_HeadingWidth(name, 1)), 0.5, 1, NovaSepiaRed);
    if (map.hidden) NovaUI_Text((width + side) / 2, height * 0.5, Say("play.map.hidden"), NovaUI_Fitting(Say("play.map.hidden"), free_w, 1.1), NovaSepia, 0.5);
    else with (map) NovaMap_PaintRooms(view);
    NovaParchment_EndInk();
    NovaUI_EndSurface();
    if (surface_exists(map.Plan)) surface_free(map.Plan);
    map.Plan = -1;
}

// Those who are close to each other stand beside each other there, in their order
function NovaPartyMap_DrawHeads(map) {
    var before = beyond_party_now(), heads = [], view = map.view, size = clamp(view.zoom, 1, 1.3), near = 11.5 * size;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if (!instance_exists(oLink)) continue;
        var link = NovaMap_Link();
        array_push(heads, {who: i, x: view.left + (link.x - map.Area.x) * view.zoom, y: view.top + (link.y - map.Area.y - 1.5) * view.zoom + 11.5 * size});
    }
    beyond_party_turn(before);
    for (var pass = 0; pass < NovaPartyMost; pass++) for (var i = 0; i < array_length(heads); i++) for (var j = i + 1; j < array_length(heads); j++) {
        var one = heads[i], next = heads[j], far = next.x - one.x, short = near - abs(far);
        if (short <= 0 || abs(next.y - one.y) >= near * 1.3) continue;
        one.x -= (far >= 0 ? short : -short) / 2;
        next.x += (far >= 0 ? short : -short) / 2;
    }
    for (var i = 0; i < array_length(heads); i++) NovaPartyStatus_HeadOnMap(heads[i].x, heads[i].y, size, heads[i].who);
}
