// The map page of the HD-2D view: a sheet of parchment that lies on the blurred place, with the plan of the floor in ink. Rooms where one
// has been are washed in the colour of their area, of others there are only thin lines. The floors of the dungeon are tabs at its left
// edge, its name and what the signs mean stand at the right, or above and below in a high window. What is known and where it lies comes from NovaMap.gml.
// Nothing on it moves, so it is drawn once, into a surface. Functions of oMap, which has besides those of NovaMap.gml:
//   Plan         the game's map with its colours sorted (shd_NovaPlan), 256x256, or half of it on a small display
//   Sheet        the finished sheet, a surface. SheetPixels is how many pixels of the screen one of its units has,
//                SheetMore how much higher than a page it is, SheetButton the button that stands on it

#macro NovaMapMargin 4        // pixels of the map around the rooms, for hands that shake
#macro NovaMapSheetMargin 8   // units around the page, for shades
#macro NovaMapTabStep 21.8    // from one floor to the next
#macro NovaMapHigher 150      // so much higher the sheet may be in a high window
#macro NovaMapSignStep 18     // from one row of its signs to the next
#macro NovaMapLeastPixels 1.1 // pixels of the screen that one of the map needs for walls in ink

// Paint of the ground and of the walls on each floor: the large colour of the area and its shade
global.NovaMapPaints = [
    [#5C9450, #1C3B38], [#5F83A8, #1B2340], [#62649E, #1C1D3E], [#8A8752, #1A2230], [#84705A, #2A2026], [#368A7E, #10232B], [#6A964C, #3C3050],
    [#CB9040, #4A2438], [#86749E, #1E302C], [#3A88AE, #0C2C44], [#A85C38, #2A1512], [#82808C, #1C1F2C], [#9C4658, #231A40], [#7C689A, #20143A]
];

function NovaMap_Paints(floor_index) { return global.NovaMapPaints[clamp(floor_index, 0, array_length(global.NovaMapPaints) - 1)]; }

function NovaMap_FreeSheet() {
    if (surface_exists(Plan)) surface_free(Plan);
    if (surface_exists(Sheet)) surface_free(Sheet);
}

// ---- The plan in ink, also for the small map (NovaSides.gml)

// Sorts what is in global.MapSurface into a surface of the same size. Answers it
function NovaMap_SortPlan(plan) {
    if (!surface_exists(plan)) plan = surface_create(256, 256);
    var world = matrix_get(matrix_world);
    var filter = gpu_get_texfilter();
    matrix_set(matrix_world, matrix_build_identity());
    gpu_set_texfilter(false);
    gpu_set_blendenable(false);
    surface_set_target(plan);
    shader_set(shd_NovaPlan);
    draw_surface(global.MapSurface, 0, 0);
    shader_reset();
    surface_reset_target();
    gpu_set_blendenable(true);
    gpu_set_texfilter(filter);
    matrix_set(matrix_world, world);
    return plan;
}

// The same plan in half the size, for a small map: there a line of the pen is wider than one of its pixels otherwise
function NovaMap_HalvePlan(plan) {
    var world = matrix_get(matrix_world);
    var filter = gpu_get_texfilter();
    var half = surface_create(128, 128);
    matrix_set(matrix_world, matrix_build_identity());
    gpu_set_texfilter(true);
    gpu_set_blendenable(false);
    surface_set_target(half);
    draw_surface_ext(plan, 0, 0, 0.5, 0.5, 0, c_white, 1);
    surface_reset_target();
    gpu_set_blendenable(true);
    gpu_set_texfilter(filter);
    matrix_set(matrix_world, world);
    return half;
}

// Draws a part of a sorted plan with its corner at (x, y). `zoom` is how large one of its pixels gets
function NovaMap_DrawInk(plan, part, x, y, zoom, floor_index, large = true) {
    var paints = NovaMap_Paints(floor_index);
    shader_set(shd_NovaInk);
    shader_set_uniform_f(shader_get_uniform(shd_NovaInk, "u_Size"), surface_get_width(plan));
    shader_set_uniform_f(shader_get_uniform(shd_NovaInk, "u_Plan"), surface_get_width(plan), zoom * global.NovaUI.pixels, large ? 1 : 0, floor_index + 1);
    shader_set_uniform_f(shader_get_uniform(shd_NovaInk, "u_Ground"), color_get_red(paints[0]) / 255, color_get_green(paints[0]) / 255, color_get_blue(paints[0]) / 255, 0.76);
    shader_set_uniform_f(shader_get_uniform(shd_NovaInk, "u_Wall"), color_get_red(paints[1]) / 255, color_get_green(paints[1]) / 255, color_get_blue(paints[1]) / 255, 0.9);
    shader_set_uniform_f(shader_get_uniform(shd_NovaInk, "u_Line"), color_get_red(NovaSepia) / 255, color_get_green(NovaSepia) / 255, color_get_blue(NovaSepia) / 255);
    draw_surface_part_ext(plan, part.x, part.y, part.w, part.h, x, y, zoom, zoom, c_white, 1);
    shader_reset();
}

// An arrow from (x, y) in the direction in which he looks, its middle so far away. The rim keeps it clear on everything
function NovaMap_DrawArrow(x, y, away, size, colour, rim) {
    var to_x = (oLink.Facing == RIGHT) - (oLink.Facing == LEFT);
    var to_y = (oLink.Facing == DOWN) - (oLink.Facing == UP);
    var direction = to_x != 0 ? (to_x > 0 ? 3 : 4) : (to_y > 0 ? 1 : 2);
    for (var i = 1; i >= 0; i--) {
        // The rim is 0.9 units wide on all three sides
        var long = size * 0.75 + i * 2.5;
        var wide = long / 0.75;
        var width = to_x != 0 ? long : wide;
        var height = to_x != 0 ? wide : long;
        var middle = away + i * 0.36;
        NovaUI_DrawLight(x + to_x * middle - width / 2, y + to_y * middle - height / 2, width, height, -1, direction, i ? rim : colour, c_white, 0, 1);
    }
}

// ---- The page

// `buttons` are those of PAUSE, BAG and STATUS that lie over the sheet
function NovaMap_Layout(buttons) {
    var more = global.NovaUI.more;
    var view = {sheet_x: 41, sheet_y: -34, sheet_w: 354, sheet_h: 292 + more, x: 49, y: -30, w: 274, h: 284 + more, tabs_x: 6, tabs_y: -27.5, tab_step: NovaMapTabStep + more / 13, side_x: 328, side_w: 58, signs: undefined};
    // As large as it fits, but small places don't become giants
    var free = NovaMap_FreeRows(view, buttons);
    view.zoom = NovaMap_Zoom(view.w, free[1] - free[0], 1.5);
    if (more > 0) {
        // The rooms may have all of the sheet from left to right, with its name above them and the signs below
        var signs = NovaMap_PlaceSigns(338), top = -1, bottom = 250 + more - signs.rows * NovaMapSignStep, zoom = NovaMap_Zoom(338, bottom - top, 1.8);
        if (zoom > view.zoom * 1.04) {
            view.signs = signs;
            view.zoom = zoom;
            view.w = 338;
            view.y = top;
            view.h = bottom - top;
            free = [top, bottom];
        }
    }
    view.left = view.x + (view.w - Area.w * view.zoom) / 2;
    view.top = (free[0] + free[1] - Area.h * view.zoom) / 2;
    return view;
}

function NovaMap_Zoom(width, height, most) { return min((width - 10) / (Area.w + 2), (height - 12) / (Area.h + 5), most); }

// Where each sign stands below the rooms: how far from the left and in which of the `rows`. The last of them ends as far before the button as one sign before
// the next
function NovaMap_PlaceSigns(width) {
    var last = width - NovaHint_AloneWidth(NovaMap_Hint()) - 26;
    for (var rows = 1; true; rows++) {
        var places = [], x = 0, row = 0;
        for (var i = 0; i < array_length(Legend); i++) {
            var wide = 18 + NovaUI_TextWidth(Legend[i].label, 0.9);
            if (x > 0 && x + wide > (row == rows - 1 ? last : width)) {
                x = 0;
                row++;
            }
            array_push(places, {x: x, row: row});
            x += wide + 11;
        }
        if (row < rows) return {places: places, rows: rows};
    }
}

function NovaMap_Hint() { return {binding: NovaBinding(NovaVerb_Back), label: Say("menus.hint.close")}; }

// They may lie on the parchment, but not on the rooms
function NovaMap_FreeRows(view, buttons) {
    if (array_length(buttons) == 0) return [view.y, view.y + view.h];
    var ui = global.NovaUI;
    var free = NovaTouch_Free(buttons, window_get_height());
    return [max(view.y, (free[0] - ui.y) / ui.pixels - 3), min(view.y + view.h, (free[1] - ui.y) / ui.pixels + 3)];
}

function NovaMap_PaintSheet(view) {
    var scale = global.NovaUI.pixels, button = NovaUI_GlyphKey(NovaBinding(NovaVerb_Back));
    if (surface_exists(Sheet) && SheetPixels == scale && SheetMore == global.NovaUI.more && SheetButton == button) return;
    SheetPixels = scale;
    SheetMore = global.NovaUI.more;
    SheetButton = button;
    NovaMap_PaintPlan(view);
    var margin = NovaMapSheetMargin;
    Sheet = NovaUI_BeginSurface(Sheet, ceil((400 + 2 * margin) * scale), ceil((300 + SheetMore) * scale), margin * scale, 38 * scale, scale);
    NovaParchment_BeginInk();
    for (var i = 1; i < DungeonLevels; i++) if (i != global.Level.Index) NovaMap_PaintTab(view, i);
    NovaParchment_Draw(view.sheet_x, view.sheet_y, view.sheet_w, view.sheet_h, global.Level.Index + 1, {folds_x: 3, folds_y: SheetMore > 0 ? 2 : 1, shade: 9});
    if (global.Level.Index > 0) NovaMap_PaintTab(view, global.Level.Index);
    if (!global.MapHidden) NovaMap_PaintRooms(view);
    else NovaUI_Text(view.x + view.w / 2, view.y + view.h * 0.36, Say("play.map.hidden"), 1.2, NovaSepia, 0.5);
    if (view.signs == undefined) NovaMap_PaintSide(view);
    else NovaMap_PaintAround(view);
    NovaParchment_EndInk();
    NovaUI_EndSurface();
}

// On a small display the pen is wider than a wall. The rooms are then drawn like those of the small map
function NovaMap_PaintPlan(view, keep_walls = false) {
    NovaMap_DrawRooms();
    if (surface_exists(Plan)) surface_free(Plan);
    Plan = NovaMap_SortPlan(-1);
    if (keep_walls || view.zoom * global.NovaUI.pixels >= NovaMapLeastPixels) return;
    var whole = Plan;
    Plan = NovaMap_HalvePlan(whole);
    surface_free(whole);
}

function NovaMap_PaintRooms(view) {
    var size = surface_get_width(Plan) / 256;
    var margin = NovaMapMargin;
    NovaMap_DrawInk(Plan, {x: (Area.x - margin) * size, y: (Area.y - margin) * size, w: (Area.w + 2 * margin) * size, h: (Area.h + 2 * margin) * size},
        view.left - margin * view.zoom, view.top - margin * view.zoom, view.zoom / size, global.Level.Index, size == 1);
    for (var i = 0; i < array_length(Symbols); i++) {
        var sign = Symbols[i];
        NovaUI_Sprite(sign.sprite, sign.frame, view.left + (sign.x - Area.x) * view.zoom, view.top + (sign.y - Area.y) * view.zoom, max(1.25, view.zoom), 1, c_white, 0.9);
    }
}

// One floor of the dungeon as a tab that looks out from under the sheet, the first one above, washed in its colour as far as one has come.
// The present one lies on the sheet and reaches further out
function NovaMap_PaintTab(view, floor_index) {
    var here = floor_index == global.Level.Index;
    var known = floor_index <= global.Level.Index;
    var px = view.tabs_x;
    var number = px + 19.5;
    var py = view.tabs_y + (floor_index - 1) * view.tab_step;
    var high = view.tab_step - 4.3;
    var paint = NovaMap_Paints(floor_index)[0];
    if (here) {
        NovaParchment_Draw(px - 5, py - 1.5, 51, high + 3, 20 + floor_index, {worn: 0.25, shade: 4, paint: paint, painted: 1});
        py += (high - 17.5) / 2;
        NovaParchment_EndInk();
        NovaUI_Text(number, py - 1.6, string(floor_index), 1.25, NovaWhite, 0.5);
        NovaParchment_BeginInk();
    } else {
        NovaParchment_Draw(px, py, 41, high, 20 + floor_index, {worn: 0.3, shade: 3, paint: merge_color(paint, #E6D2A6, 0.25), painted: known ? 0.85 : 0});
        py += (high - 17.5) / 2;
        NovaUI_Text(number, py + 1, string(floor_index), 0.95, known ? NovaSepia : NovaSepiaPale, 0.5);
    }
    // What the status panel shows of the floors: left of the number a boss, the village or the mines, right of it the tent before the next one
    var past = floor_index < global.Level.Index;
    var bosses = [3, 7, 11, 13];
    for (var i = 0; i < 4; i++) if (bosses[i] == floor_index) NovaMap_PaintSign(0, px + 1.5, py + 3.7, here, i < oHUD.BossesDefeated);
    if (floor_index == DungeonLevel.Village) NovaMap_PaintSign(1, px + 1.5, py + 3.7, here, past);
    if (floor_index == DungeonLevel.Mines) NovaMap_PaintSign(2, px + 1.5, py + 3.7, here, past);
    if (floor_index mod 2 == 1 && floor_index > 1 && floor_index < 13) NovaMap_PaintSign(3, px + 25.5, py + 6, here, past);
}

// Flat, as if it was painted there, and pale when it is past
function NovaMap_PaintSign(frame, x, y, here, past) {
    NovaUI_Sprite(sHUD_DungeonIcons, frame, x, y, 1.25, past ? 0.4 : 1, here ? c_white : #FFF1D8, here ? 0.5 : 0, 0);
}

function NovaMap_PaintSide(view) {
    var px = view.side_x + view.side_w / 2;
    var name = NovaFloor_Name(global.Level.Index), size = 13;
    // Keep a short title whole. A longer one may also break at a soft hyphen.
    var words = NovaUI_HeadingWidth(name, size) <= view.side_w ? [name] : string_split(string_replace_all(name, chr($AD), "- "), " ", true);
    for (var i = 0; i < array_length(words); i++) size = min(size, view.side_w / NovaUI_HeadingWidth(words[i], 1));
    var py = -23;
    for (var i = 0; i < array_length(words); i++) {
        NovaUI_Heading(px, py, words[i], size, 0.5, 1, NovaSepiaRed);
        py += size;
    }
    NovaUI_Line(view.side_x + 2, py + 3, view.side_w - 4, 0.8, NovaSepia);
    if (global.Level.Index > 0) NovaUI_Text(px, py + 9, Say("menus.floor", {number: global.Level.Index}), 0.95, NovaSepia, 0.5);
    py += 34;
    for (var i = 0; i < array_length(Legend); i++) {
        NovaMap_PaintMeaning(Legend[i], view.side_x, py, NovaUI_Fitting(Legend[i].label, 45, 0.9));
        py += NovaMapSignStep;
    }
    // A button of a phone may lie where the hints are on other pages, or at the edge of the sheet
    var hint = NovaMap_Hint();
    if (NovaTouch_There()) NovaHint_DrawAlone(hint, view.side_x + min(NovaHint_AloneWidth(hint), view.side_w), py + 8, NovaSepia, 1, view.side_w);
    else {
        var right = view.side_x + view.side_w, room = right - (view.left + Area.w * view.zoom) - 3;
        NovaHint_DrawAlone(hint, right, NovaHintMiddle + SheetMore, NovaSepia, 1, room);
    }
}

function NovaMap_PaintMeaning(sign, x, y, size = 0.9) {
    NovaUI_Icon(sign.sprite, sign.frame, x - 3, y - 1, 15);
    NovaUI_Text(x + 15, y, sign.label, size, NovaSepia);
}

// The same words where the rooms have all of the sheet from left to right
function NovaMap_PaintAround(view) {
    var middle = view.x + view.w / 2, name = NovaFloor_Name(global.Level.Index);
    NovaUI_Heading(middle, -25, name, min(17, 240 / NovaUI_HeadingWidth(name, 1)), 0.5, 1, NovaSepiaRed);
    NovaUI_Line(middle - 85, -3, 170, 0.8, NovaSepia);
    if (global.Level.Index > 0) NovaUI_Text(view.x + view.w - 5, -24.5, Say("menus.floor", {number: global.Level.Index}), 0.95, NovaSepia, 1);
    for (var i = 0; i < array_length(Legend); i++) {
        var place = view.signs.places[i];
        NovaMap_PaintMeaning(Legend[i], view.x + 6 + place.x, view.y + view.h + 1 + place.row * NovaMapSignStep);
    }
    NovaHint_DrawAlone(NovaMap_Hint(), NovaHintRight, NovaHintMiddle + SheetMore, NovaSepia);
}

function NovaMap_DrawLink(view, lift) {
    var link = NovaMap_Link();
    var x = view.left + (link.x - Area.x) * view.zoom;
    var y = view.top + (link.y - Area.y + 10) * view.zoom + lift;
    var size = max(1.25, view.zoom);
    var friends = NovaPartyStatus_FriendsOnMap();
    for (var i = 0; i < array_length(friends); i++) NovaPartyStatus_HeadOnMap(view.left + (friends[i].x - Area.x) * view.zoom, view.top + (friends[i].y - Area.y + 10) * view.zoom + lift, size, friends[i].who);
    if (!oLink.House_Inside) NovaMap_DrawArrow(x, y - 11.5 * size, 11 * size, 5 * size, NovaSepia, #FFF4D8);
    NovaUI_Sprite(NovaPartyLook_Head(beyond_party_now()), 0, x, y, size, 1, c_white, 0.9);
}

// Over the finished picture, in pixels of the window. The sheet is held up from below
function NovaMap_DrawOver() {
    var part = NovaUI_Ease(Alpha);
    NovaMenu_Backdrop(oRender.NovaFrame, part);
    NovaUI_BeginOver();
    // PAUSE closes the map too, but on the lower edge it would lie on the rooms, and B does the same
    var buttons = NovaTouch_Need([NovaVerb_Back, "map"]);
    NovaMenu_Fit([[1, -28, 42, 250], [49, -28, 323, 252], [328, -26, 394, 100]], array_length(buttons) > 0);
    NovaMenu_Grow(NovaMapHigher);
    var view = NovaMap_Layout(buttons);
    NovaMap_PaintSheet(view);
    var lift = NovaCompanion_Rise() ? (300 + SheetMore) * (1 - NovaCompanion_Lift()) : 16 * (1 - part);
    NovaUI_DrawSurface(Sheet, -NovaMapSheetMargin, -38 + lift, part);
    global.NovaUI.alpha = part;
    if (!global.MapHidden) NovaMap_DrawLink(view, lift);
    if (NovaTap_On(-1000, -1000, 2400, 2300)) NovaTap_Press(NovaVerb_Back); // anywhere, there is nothing else to do
    NovaUI_End();
}
