// The panels at the sides of the HD-2D picture: what the hero wears and has found on the left, the small map and the floors on the right.
// Where they fit beside the picture they stand there, or below it (NovaSidesLow.gml). Everywhere else the status button lets them come in over it. On
// a phone a short form of them stands between the buttons until then. They show what the panels of the flat picture show (oHUD's own drawing).
// Each is a surface that is drawn again when something on it changes.
// Functions of oRender, which has them in `Sides`.

#macro NovaSidesWidth 58
#macro NovaSidesHeight 187
#macro NovaSidesShort 100
#macro NovaSidesMargin 7   // around them, for their shade
#macro NovaSidesMapX 5
#macro NovaSidesMapSize 48
#macro NovaSidesMapInset 3  // the arrow reaches four units, and the parchment goes one further than the map
#macro NovaSidesLightRows 8  // of the light in each bar beside the picture
#macro NovaSidesSigns [[3, 0], [7, 0], [11, 0], [6, 1], [10, 2]]  // the floors with a boss, then the village and the town of the dwarves, and their pictures
#macro NovaSidesButtons [NovaTouch.L, NovaTouch.R, NovaTouch.Select, NovaTouch.Start, NovaTouch.Pad, NovaTouch.Y]  // of a touch screen, above and below them

function NovaSides_New() {
    return {motion: NovaUI_NewMotion(), height: NovaSidesHeight, left: -1, right: -1, seen: "", asked: 0, scale: 0, things: [], news: [], map: -1, fit: undefined, light: -1, now: -1, takes: false, lies_low: false, form: undefined, open: false};
}

function NovaSides_Free() {
    if (surface_exists(Sides.left)) surface_free(Sides.left);
    if (surface_exists(Sides.right)) surface_free(Sides.right);
    if (surface_exists(Sides.map)) surface_free(Sides.map);
    if (surface_exists(Sides.light)) surface_free(Sides.light);
    if (surface_exists(Sides.now)) surface_free(Sides.now);
}

// The light beside the picture is a tiny picture itself: dots along its edge, and from there outwards some rows for the bar at the left or above, then
// as many for the other one. The row next to the picture takes what its edge shows. Every other one takes the row before it, with what lies beside that:
// so light spreads and gets dimmer on its way, or a flame at the edge would throw a beam. All follows slowly, and rain, sparks and flames don't flicker
// there. One picture takes the light, and the next one brings it in
function NovaSides_TakeLight(upright) {
    var sides = Sides;
    var rows = NovaSidesLightRows;
    var width = upright ? 2 * rows : 16;
    if (!surface_exists(sides.light) || !surface_exists(sides.now) || surface_get_width(sides.light) != width) {
        if (surface_exists(sides.light)) surface_free(sides.light);
        if (surface_exists(sides.now)) surface_free(sides.now);
        sides.light = NovaSides_NewLight(width, upright ? 14 : 2 * rows);
        sides.now = NovaSides_NewLight(width, upright ? 14 : 2 * rows);
    }
    sides.takes = !sides.takes;
    surface_set_target(sides.takes ? sides.now : sides.light);
    gpu_set_colorwriteenable(true, true, true, false); // it stays opaque
    if (sides.takes) {
        // Eight places around each dot, the same ones for every picture, or else it would flicker
        for (var i = 0; i < 8; i++) {
            var part = 1 / (i + 1); // so that it becomes the mean of them
            var along = (i - 3.5) / 8;
            var across = (i * 3 mod 8) * 4;
            if (upright) {
                draw_surface_part_ext(NovaFrame, across, 0, 8, 896, rows - 1, along, 1 / 8, 14 / 896, c_white, part);
                draw_surface_part_ext(NovaFrame, 1016 - across, 0, 8, 896, rows, along, 1 / 8, 14 / 896, c_white, part);
            } else {
                draw_surface_part_ext(NovaFrame, 0, across, 1024, 8, along, rows - 1, 16 / 1024, 1 / 8, c_white, part);
                draw_surface_part_ext(NovaFrame, 0, 888 - across, 1024, 8, along, rows, 16 / 1024, 1 / 8, c_white, part);
            }
        }
        for (var i = 0; i < 3; i++) {
            var aside = i == 2 ? -1 : i;
            NovaSides_DrawRows(sides.light, upright, 1, rows - 1, 0, aside, #E0E0E0, 1 / (i + 1));
            NovaSides_DrawRows(sides.light, upright, rows, rows - 1, rows + 1, aside, #E0E0E0, 1 / (i + 1));
        }
    } else {
        NovaSides_DrawRows(sides.now, upright, 0, rows - 1, 0, 0, c_white, 1);
        NovaSides_DrawRows(sides.now, upright, rows + 1, rows - 1, rows + 1, 0, c_white, 1);
        NovaSides_DrawRows(sides.now, upright, rows - 1, 2, rows - 1, 0, c_white, 0.1);
    }
    gpu_set_colorwriteenable(true, true, true, true);
    surface_reset_target();
}

function NovaSides_NewLight(width, height) {
    var surface = surface_create(width, height);
    surface_set_target(surface);
    draw_clear_alpha(c_black, 1);
    surface_reset_target();
    return surface;
}

// Some rows of that tiny picture, which are its columns where the bars are upright, to another place in the other one
function NovaSides_DrawRows(surface, upright, from, count, to, aside, colour, part) {
    if (upright) draw_surface_part_ext(surface, from, 0, count, surface_get_height(surface), to, aside, 1, 1, colour, part);
    else draw_surface_part_ext(surface, 0, from, surface_get_width(surface), count, aside, to, 1, 1, colour, part);
}

// The picture throws its light on the black beside it, or above and below it. It begins as bright as the picture and gets dark from there,
// black at the edge of the window. Mist at the edges has run out into black before, and then there is no light either, nor beside a picture that
// has gone dark: what follows slowly would stay there without it
function NovaSides_Light(layout) {
    var right = layout.world_left + layout.world_width, bottom = layout.world_top + layout.world_height;
    var full_w = layout.screen_width, full_h = layout.screen_height;
    var beside = layout.world_left, above = layout.world_top, below = full_h - bottom;
    var upright = beside >= max(above, below);
    if (max(beside, above, below) < 8) return;
    below = min(below, max(above, layout.world_height * 0.3)); // it is dark behind the buttons of a phone that is held upright
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    NovaSides_TakeLight(upright);
    var light = Sides.light, rows = NovaSidesLightRows;
    var clear = merge_color(c_black, c_white, NovaHD_LightBeside(upright));
    // A row for as much of the bar as a dot is wide, so light spreads as much beside a wide picture as above a high one
    if (upright) {
        var far = clamp(beside * 14 / layout.world_height, 1, rows - 1);
        draw_surface_part_ext(light, rows - 0.5 - far, 0.5, far, 13, 0, 0, beside / far, full_h / 13, clear, 1);
        draw_surface_part_ext(light, rows + 0.5, 0.5, far, 13, right, 0, (full_w - right) / far, full_h / 13, clear, 1);
    } else {
        var far_up = clamp(above * 16 / layout.world_width, 1, rows - 1), far_down = clamp(below * 16 / layout.world_width, 1, rows - 1);
        draw_surface_part_ext(light, 0.5, rows - 0.5 - far_up, 15, far_up, 0, 0, full_w / 15, above / far_up, clear, 1);
        draw_surface_part_ext(light, 0.5, rows + 0.5, 15, far_down, 0, bottom, full_w / 15, below / far_down, clear, 1);
    }
    NovaUI_Begin(0, 0, 1);
    if (upright) {
        var reach = beside * 0.7, deep = beside * 0.3;
        NovaUI_Shade(-reach, -reach, reach + deep, full_h + 2 * reach, reach, 1, c_black);
        NovaUI_Shade(full_w - deep, -reach, reach + deep, full_h + 2 * reach, reach, 1, c_black);
    } else {
        if (above > 0) NovaUI_Shade(-above, -0.7 * above, full_w + 2 * above, above, 0.7 * above, 1, c_black);
        NovaUI_Shade(-below, bottom + 0.7 * below, full_w + 2 * below, below, 0.7 * below, 1, c_black);
    }
    NovaUI_End();
    gpu_set_texfilter(filter);
}

// How high those are that stand there by themselves, or 0. The short form may have to get a little smaller between large buttons
function NovaSides_Fit(layout) {
    var scale = NovaStatus_Scale(layout), free = NovaSides_FreeRows(layout), rows = (free[1] - free[0]) / scale;
    if (layout.beside >= (NovaSidesWidth + 6) * scale) {
        if (rows >= NovaSidesHeight + 4) return NovaSidesHeight;
        if (rows >= 0.75 * (NovaSidesShort + 4)) return NovaSidesShort;
    }
    return layout.low == undefined ? 0 : NovaSidesLow;
}

// Where they stand by themselves they are open, and over the picture only when somebody asks for them. So they open and close as that room comes and goes: an
// adventure begins, somebody pulls the window to another shape, a phone is turned. Beside or below the picture nobody has to ask for them, so STATUS leaves the glass
function NovaSides_Follow(layout) {
    if (NovaThird_On()) return; // there they would lie on the picture, and only come when somebody asks for them
    var form = layout.sides != 0 ? layout.sides : layout.docked;
    if (Sides.form != form && !NovaBench_Runs()) NovaSides_Open(layout.docked);
    Sides.form = form;
    if ((layout.sides != 0 || layout.docked) && !NovaTouchPage_Moves()) NovaTouch_SetAside(NovaTouch.Status);
}

// Whether the player has them open. The game keeps that with his other choices, and of two who share a screen each has his own
function NovaSides_AreOpen() { return NovaParty_IsOn() ? oRender.Sides.open : global.Users[global.UserIndex].Prefs[Pref.HUD]; }

function NovaSides_Open(open) {
    if (NovaParty_IsOn()) oRender.Sides.open = open;
    else global.Users[global.UserIndex].Prefs[Pref.HUD] = open;
}

// Beside the picture, between the buttons of a touch screen, wherever the player has put them
function NovaSides_FreeRows(layout) {
    return NovaTouch_FreeBeside(NovaSidesButtons, layout.stage_left, layout.stage_top, layout.stage_top + layout.stage_height, layout.screen_width, layout.screen_height);
}

// `open` is whether the player wants to see them
function NovaSides_Draw(layout, open, there) {
    var sides = Sides;
    var wanted = open ? (layout.sides == NovaSidesLow ? NovaSidesLow : NovaSidesHeight) : (layout.sides == NovaSidesShort && !NovaThird_On() ? NovaSidesShort : 0);
    there = there && wanted > 0 && instance_exists(oHUD);
    // One form goes before the other comes
    if (there && sides.height != wanted) {
        if (sides.motion.part <= 0) {
            sides.height = wanted;
            sides.scale = 0;
        } else there = false;
    }
    sides.lies_low = there && wanted == NovaSidesLow;
    var part = NovaUI_Move(sides.motion, there, 10);
    if (part <= 0 || !instance_exists(oHUD)) {
        array_resize(sides.things, 0);
        return;
    }
    var place = sides.height == NovaSidesLow ? NovaSidesLow_Place(layout) : NovaSides_FindPlace(sides, layout, part);
    if (place == undefined) return;
    var scale = place.scale, x = place.x, y = place.y, right = place.right;

    // A map can go away in a single step. Ask about the rest just ten times a second.
    var fit = sides.fit, level = global.Level;
    var changed = global.MapHidden ? fit != undefined : fit == undefined || fit.floor != level.Index || fit.plan != level.Map_Sprite_All
        || fit.owned != oHUD.DrawMap || fit.compass != oHUD.DrawCompass || fit.visits != level.RoomsVisted || !surface_exists(sides.map);
    var again = changed || sides.scale != scale || !surface_exists(sides.left) || !surface_exists(sides.right);
    if (again || abs(current_time - sides.asked) >= 100) {
        sides.asked = current_time;
        var things = NovaSides_Things();
        var seen = NovaSides_Seen(things);
        again = again || seen != sides.seen;
        sides.seen = seen;
        NovaSides_FindNews(sides, things);
    }
    var low = sides.height == NovaSidesLow;
    if (again) {
        sides.scale = scale;
        if (changed) NovaSides_MakeMap();
        sides.left = NovaSides_Paint(sides.left, scale, low ? NovaSidesLowThings : NovaSidesWidth, low ? NovaSidesLow_PaintThings : NovaSides_PaintThings);
    }
    var moving = NovaSides_MoveMap();
    if (again || moving) {
        sides.right = NovaSides_Paint(sides.right, scale, low ? NovaSidesLowWay : NovaSidesWidth, low ? NovaSidesLow_PaintWay : NovaSides_PaintWay);
    }
    NovaUI_Begin(place.from, 0, scale);
    var alpha = part * oHUD.MainAlpha;
    var margin = ceil(NovaSidesMargin * scale) / scale;
    NovaUI_DrawSurface(sides.left, x - margin, y - margin, alpha);
    NovaUI_DrawSurface(sides.right, right - margin, y - margin, alpha);
    global.NovaUI.alpha = alpha;
    NovaSides_DrawNews(sides, x, y);
    NovaSides_Hero(NovaUI_SnapX(right - margin) + margin, NovaUI_SnapY(y - margin) + margin + (low ? 1 : 0));
    NovaUI_End();
}

// The left one stands at x and the right one at `right`, counted in `scale` from the pixel `from` on. That is the edge of the window, or that of a picture of
// 16:9 where Framed keeps the panels near the stage
function NovaSides_FindPlace(sides, layout, part) {
    var scale = NovaStatus_Scale(layout), from = layout.stage_left - layout.beside, bottom = layout.stage_top + layout.stage_height;
    var bar = layout.beside / scale, width = (layout.stage_width + 2 * layout.beside) / scale;
    var x = 0, y = 0;
    if (sides.height == layout.sides) {
        var place = NovaSides_PlaceBeside(layout);
        width *= scale / place.scale;
        scale = place.scale;
        x = place.x;
        y = place.y;
    } else {
        // Below the magic and the hearts, and above the buttons that lie over the picture
        var top = layout.stage_top / scale + (layout.raised ? 6 : 58);
        if (layout.touch) bottom = min(bottom, NovaTouch_Free([NovaTouch.Select, NovaTouch.Start], layout.screen_height, NovaTouchUse.Play)[1]);
        var fits = min(1, (bottom / scale - 4 - top) / NovaSidesHeight);
        scale *= fits;
        width /= fits;
        x = max(5, bar / fits - NovaSidesWidth + 34);
        if (layout.touch) x = max(x, 2 + ((layout.screen_width - NovaTouch_FreeWidth(layout.screen_width, bottom, NovaTouchUse.Play)) / 2 - from) / scale);
        x = min(x, width / 2 - NovaSidesWidth - 1) - 24 * (1 - part); // both have room, whatever lies there
        y = max(top / fits, ((layout.stage_top + bottom) / scale - NovaSidesHeight) / 2);
    }
    return {scale: scale, from: from, x: x, right: width - x - NovaSidesWidth, y: y};
}

// The distance from the edge for both the equipment panels and the cards of players sharing a picture.
function NovaSides_Inset(layout, bar) {
    var middle = (bar - NovaSidesWidth) / 2;
    return layout.wide_edge ? min(12, middle) : max(bar - NovaSidesWidth - 12, middle);
}

// Where the left one stands beside the picture
function NovaSides_PlaceBeside(layout) {
    var free = NovaSides_FreeRows(layout), scale = NovaStatus_Scale(layout);
    scale *= min(1, (free[1] - free[0]) / scale / (layout.sides + 4));
    var bar = layout.beside / scale;
    var y = layout.stacked_y ?? ((free[0] + free[1]) / scale - layout.sides) / 2;
    return {scale: scale, x: NovaSides_Inset(layout, bar), y: y};
}

function NovaSides_Paint(surface, scale, width, paint) {
    var margin = ceil(NovaSidesMargin * scale);
    surface = NovaUI_BeginSurface(surface, ceil(width * scale) + 2 * margin, ceil(Sides.height * scale) + 2 * margin, margin, margin, scale);
    paint();
    NovaUI_EndSurface();
    return surface;
}

// ---- What they show

// Pictures of the nine things, the pendants and the crystals, in the order of their places. Each has a grey picture for what is missing
function NovaSides_Things() {
    var items = global.Inventory.ItemData;
    var things = [
        [sHUD_Sword, items[ItemClass.Sword].Index + 1], [sHUD_Tunic, max(items[ItemClass.Tunic].Index, 0), true], [sHUD_Shield, items[ItemClass.Shield].Index + 1],
        [sHUD_Map, oHUD.DrawMap ? 1 : 0], [sHUD_Compass, oHUD.DrawCompass ? 1 : 0], [sHUD_Gloves, items[ItemClass.Gloves].Index + 1],
        [sHUD_MoonPearl, items[ItemClass.MoonPearl].Owns[0] ? global.Level.SwitchBlock_ActiveColor + 1 : 0], [sHUD_MasterKey, items[ItemClass.MasterKey].Owns[0] ? 1 : 0],
        [sHUD_Lamp, items[ItemClass.Lamp].Index + 1]];
    for (var i = 0; i < PendantCount; i++) {
        var owned = items[ItemClass.Pendant].Owns[i];
        array_push(things, [owned ? sHUD_Pendents : sHUD_Pendents_Grey, i, owned]);
    }
    for (var i = 0; i < 3; i++) array_push(things, [sHUD_Crystal, oHUD.ShowCrystals && i < oHUD.BossesDefeated ? 1 : 0]);
    return things;
}

function NovaSides_Owns(thing) { return array_length(thing) > 2 ? thing[2] : thing[1] > 0; }

// Where one of them stands: [x, y, size]
function NovaSides_Place(index) {
    if (Sides.height == NovaSidesLow) return NovaSidesLow_ThingAt(index);
    if (index < 9) return [3 + (index mod 3) * 17.5, 24 + (index div 3) * 17.5, 17];
    if (index < 17) return [5 + ((index - 9) mod 2) * 25, 84 + ((index - 9) div 2) * 17.5, 23, 16];
    return [6 + (index - 17) * 16, Sides.height == NovaSidesShort ? 84 : 163, 14];
}

// The short form has no room for the pendants
function NovaSides_Has(index) { return Sides.height != NovaSidesShort || index < 9 || index >= 17; }

// Everything that the surfaces depend on, besides their size
function NovaSides_Seen(things) {
    var level = global.Level;
    var seen = string(oHUD.DrawMap) + string(oHUD.DrawCompass) + string(global.MapHidden) + "," + string(oLink.AttackPoints) + "," + string(oLink.DefensePoints)
        + "," + string(level.Index) + string(global.SaveLevel) + "," + string(level.RoomsVisted) + "," + string(level.RoomCount) + "," + string(oHUD.BossesDefeated) + "," + string(global.LinkSpr_DungeonIcon) + ",";
    for (var i = 0; i < array_length(things); i++) seen += string(things[i][1]) + (NovaSides_Owns(things[i]) ? "+" : "-");
    return seen;
}

// ---- Left

function NovaSides_PaintThings() {
    NovaUI_Panel(0, 0, NovaSidesWidth, Sides.height);
    NovaUI_Sprite(sHUD_Icon_Attack, 0, 6, 6);
    NovaUI_Text(17, 3.6, string(oLink.AttackPoints), 1, oHUD.AttackColor);
    NovaUI_Sprite(sHUD_Icon_Defense, 0, 32, 6);
    NovaUI_Text(43.5, 3.6, string(oLink.DefensePoints), 1, oHUD.DefenseColor);
    NovaUI_Line(5, 20.5, 48, 0.55, NovaGold);
    NovaUI_Line(5, 80.5, 48, 0.55, NovaGold);
    if (NovaSides_Has(9)) NovaUI_Line(5, 157.5, 48, 0.55, NovaGold);
    NovaSides_PaintEach();
}

function NovaSides_PaintEach() {
    var things = NovaSides_Things();
    for (var i = 0; i < array_length(things); i++) {
        if (!NovaSides_Has(i)) continue;
        var place = NovaSides_Place(i);
        var owned = NovaSides_Owns(things[i]);
        var tall = array_length(place) > 3 ? place[3] : place[2];
        if (i < 9) NovaUI_Glass(NovaGlass.Slot, place[0], place[1], 17, 17, owned ? 1 : 0.55);
        NovaUI_Sprite(things[i][0], things[i][1], place[0] + (place[2] - sprite_get_width(things[i][0])) / 2 + sprite_get_xoffset(things[i][0]),
            place[1] + (tall - sprite_get_height(things[i][0])) / 2 + sprite_get_yoffset(things[i][0]), 1, owned ? 1 : 0.38, c_white, owned ? 0.5 : 0, owned ? 1 : 0);
    }
}

// Something new gets the light of the cursor for a while
function NovaSides_FindNews(sides, things) {
    var known = array_length(sides.things) == array_length(things);
    for (var i = 0; i < array_length(things); i++) {
        if (known && NovaSides_Owns(things[i]) && (things[i][0] != sides.things[i][0] || things[i][1] != sides.things[i][1])) array_push(sides.news, {index: i, time: current_time});
    }
    sides.things = things;
}

function NovaSides_DrawNews(sides, x, y) {
    for (var i = array_length(sides.news) - 1; i >= 0; i--) {
        var age = (current_time - sides.news[i].time) / 2400;
        if (age >= 1) {
            array_delete(sides.news, i, 1);
            continue;
        }
        if (!NovaSides_Has(sides.news[i].index)) continue;
        var place = NovaSides_Place(sides.news[i].index);
        NovaUI_Cursor(undefined, x + place[0], y + place[1], place[2], array_length(place) > 3 ? place[3] : place[2], 1 - NovaUI_Ease(age * 2 - 1));
    }
}

// ---- Right

function NovaSides_PaintWay() {
    NovaUI_Panel(0, 0, NovaSidesWidth, Sides.height);
    NovaSides_PaintMap(NovaSidesMapX, 4);
    NovaUI_Line(5, 55.5, 48, 0.55, NovaGold);
    NovaSides_PaintFloors(59.5);
}

// The first three squares keep one size. Give the arrow some air on small floors, but never shrink a full grid.
function NovaSides_MapView(area) {
    var zoom = max(NovaSidesMapSize / 256, (NovaSidesMapSize - 2 * NovaSidesMapInset) / max(3 * 32, area.w, area.h));
    var middle = NovaSidesMapSize / 2;
    return {x: middle - (area.x + area.w / 2) * zoom, y: middle - (area.y + area.h / 2) * zoom, zoom: zoom};
}

// Ease only discoveries. A new floor or a loss of sight must leave no trace of the old plan.
function NovaSides_FitMap(area) {
    var fit = Sides.fit, to = NovaSides_MapView(area), level = global.Level, from = undefined;
    if (fit != undefined && fit.floor == level.Index && fit.plan == level.Map_Sprite_All
        && fit.visits <= level.RoomsVisted && (!fit.owned || oHUD.DrawMap)) {
        fit.visits = level.RoomsVisted;
        fit.owned = oHUD.DrawMap;
        fit.compass = oHUD.DrawCompass;
        if (fit.to.x == to.x && fit.to.y == to.y && fit.to.zoom == to.zoom) return;
        from = fit.view;
    }
    Sides.fit = {floor: level.Index, plan: level.Map_Sprite_All, visits: level.RoomsVisted, owned: oHUD.DrawMap, compass: oHUD.DrawCompass,
                 view: to, from: from, to: to, time: current_time};
}

// Move the origin and scale together so each point takes a straight path. Only the right panel needs repainting.
function NovaSides_MoveMap() {
    var fit = Sides.fit;
    if (fit == undefined || fit.from == undefined) return false;
    var part = NovaUI_Ease((current_time - fit.time) / 150);
    var from = fit.from, to = fit.to;
    fit.view = {x: lerp(from.x, to.x, part), y: lerp(from.y, to.y, part), zoom: lerp(from.zoom, to.zoom, part)};
    if (part >= 1) fit.from = undefined;
    return true;
}

// The plan of the small map, drawn like the large one (NovaMapSheet.gml)
function NovaSides_MakeMap() {
    if (surface_exists(Sides.map)) surface_free(Sides.map);
    Sides.map = -1;
    if (global.MapHidden) {
        Sides.fit = undefined;
        return;
    }
    NovaSides_FitMap(NovaMap_Area(oHUD.DrawMap));
    NovaMap_DrawRooms(oHUD.DrawMap, oHUD.DrawCompass);
    var plan = NovaMap_SortPlan(-1);
    Sides.map = NovaMap_HalvePlan(plan);
    surface_free(plan);
}

function NovaSides_PaintMap(x, y) {
    // Not as bright as the large one, because it stays beside a dark picture
    var light = merge_color(NovaParchment_Light(), c_black, 0.22);
    NovaParchment_Draw(x - 2, y - 1, NovaSidesMapSize + 4, NovaSidesMapSize + 2, global.Level.Index + 1, {worn: 0.5, folds_x: 1, folds_y: 1, shade: 2, light: light});
    if (!surface_exists(Sides.map)) return;
    // Clip only the source. Even a room in the very corner stays centred on the parchment.
    var view = Sides.fit.view, zoom = 2 * view.zoom; // the plan was halved
    var left = max(0, -view.x / zoom), top = max(0, -view.y / zoom);
    var right = min(128, (NovaSidesMapSize - view.x) / zoom), bottom = min(128, (NovaSidesMapSize - view.y) / zoom);
    var part = {x: left, y: top, w: right - left, h: bottom - top};
    NovaMap_DrawInk(Sides.map, part, x + max(0, view.x), y + max(0, view.y), zoom, global.Level.Index, false);
}

// A thread with a diamond for each floor, down to Agahnim. The one he is on is lit. The short form has the four around him, and Agahnim
// is as high as two of them
function NovaSides_PaintFloors(y) {
    var step = 8.9;
    var thread = 29;
    var here = max(global.Level.Index, 1);
    var whole = Sides.height == NovaSidesHeight;
    var first = whole ? 1 : (here < 11 ? clamp(here - 1, 1, 9) : 11);
    var last = whole ? 12 : min(first + 3, 12);
    y -= (first - 1) * step;
    NovaUI_Fill(thread - 0.3, y + (first - 0.5) * step, 0.6, (last - first + 0.5) * step, NovaGold, 0.32);
    var here_y = here >= 13 ? y + 12 * step + 9 : y + (here - 0.5) * step + (global.SaveLevel ? step / 2 : 0);
    var tall = here >= 13 ? 18 : 10;
    NovaUI_Glass(NovaGlass.Chosen, 3, here_y - tall / 2, 52, tall);
    for (var i = first; i <= last; i++) {
        var row = y + (i - 0.5) * step;
        var at = i == here && !global.SaveLevel;
        NovaSides_PaintFloor(i, here, at, thread, row);
        NovaUI_Text(thread - 5, row - 4.9, string(i), 0.65, at ? c_white : NovaQuiet, 1, i <= here ? 1 : 0.75);
    }
    // Bosses that live, and the two places with people
    for (var i = 0; i < array_length(NovaSidesSigns); i++) {
        var sign = NovaSidesSigns[i];
        if (sign[0] < first || sign[0] > last || i < oHUD.BossesDefeated) continue;
        NovaUI_Sprite(sHUD_DungeonIcons, sign[1], thread + 6, y + (sign[0] - 0.5) * step - 4);
    }
    // Shelters between two floors
    for (var i = 3; i <= 11; i += 2) if (i >= first && i < last) NovaUI_Sprite(sHUD_DungeonIcons, 3, thread + 16, y + i * step - 4);
    if (whole || first == 11) NovaSides_PaintAgahnim(thread - 17, y + 12 * step + 1.5);
    NovaUI_Sprite(NovaOutfit_Pose(beyond_party_now(), global.LinkSpr_DungeonIcon), 0, 9.5, here_y + 7, 0.75);
}

// Its diamond, with its middle at (x, y)
function NovaSides_PaintFloor(floor, here, at, x, y) {
    var size = at ? 5 : 3.6;
    NovaUI_Fill(x - size / 2, y - size / 2, size, size, floor <= here ? (at ? #FFF0B0 : NovaGold) : #7A6E8C, floor < here ? 0.85 : 1, size / 2);
}

// The game has him only in the frame of its own panel
function NovaSides_PaintAgahnim(x, y) {
    var ui = global.NovaUI;
    var texture = sprite_get_texture(sHUD_Side2, 0);
    var texel_x = texture_get_texel_width(texture);
    var texel_y = texture_get_texel_height(texture);
    shader_set(shd_NovaSprite);
    shader_set_uniform_f(ui.sprite_u.size, 1 / texel_x, 1 / texel_y);
    shader_set_uniform_f(ui.sprite_u.pixel, ui.pixels, texel_x, texel_y);
    shader_set_uniform_f(ui.sprite_u.body, 0);
    draw_sprite_part_ext(sHUD_Side2, 0, 25, 199, 34, 15, x, y, 1, 1, c_white, ui.alpha);
    shader_reset();
    NovaUI_DrawGlass({glass: [0, 0, 0, 0], line: [0.973, 0.816, 0.376, 0.7], shape: [0, 0.3, 0.6, 0], shade: [0, 0, 0, 0], sheen: 0}, x - 0.4, y - 0.4, 34.8, 15.8, 1);
}

// A marker can be ahead of the ink for a few steps at a door. Keep it on the paper without moving the plan.
function NovaSides_MapPoint(place, low) {
    var view = Sides.fit.view, high = NovaSidesMapSize - low;
    return {x: clamp(view.x + place.x * view.zoom, low, high), y: clamp(view.y + place.y * view.zoom, low, high)};
}

function NovaSides_Hero(x, y) {
    if (Sides.fit == undefined) return;
    var link = NovaSides_MapPoint(NovaMap_Link(), oLink.House_Inside ? 1 : NovaSidesMapInset);
    var hero_x = x + NovaSidesMapX + link.x;
    var hero_y = y + 4 + link.y;
    var friends = NovaPartyStatus_FriendsOnMap();
    for (var i = 0; i < array_length(friends); i++) {
        var dot = NovaSides_MapPoint(friends[i], 1.2);
        NovaPartyStatus_DotOnMap(x + NovaSidesMapX + dot.x, y + 4 + dot.y, friends[i].who);
    }
    if (!oLink.House_Inside) {
        NovaMap_DrawArrow(hero_x, hero_y, 0, 4.4, #FFFFF0, NovaSepia);
        return;
    }
    NovaUI_Fill(hero_x - 1.9, hero_y - 1.9, 3.8, 3.8, NovaSepia, 1, 1.9);
    NovaUI_Fill(hero_x - 1.2, hero_y - 1.2, 2.4, 2.4, #FFFFF0, 1, 1.2);
}
