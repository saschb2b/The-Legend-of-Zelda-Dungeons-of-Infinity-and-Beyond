// Where the picture of the game, its side panels and hints are on a screen of any size.
//
// The 256x224 of the game are the stage: as large as they fit, in the middle of the window or above the buttons of a phone that is held upright.
// In the HD-2D picture:
//
//   magic, item, counters and hearts   right above the stage (`raised`), or in its upper corners where a window has no room there
//   the panels                         beside it, or below it (`sides`). Where neither has room they come over it when somebody asks for them
//   hints and messages                 as far down below the stage as there is room, or over its lower edge
//
// Framed keeps the panels within 16:9. Full uses the outer edges of a wide or high window. Prompts for things in the room stay at those things.

// Whether wide and tall windows use the whole screen and push the display to its edges (Options > Display > Extended view). Touch screens keep their button layout.
function NovaLayout_IsFull() { return global.NovaHDView && global.NovaExtendedView == 0 && !NovaTouch_There(); }

// 4:3 as on the SNES, or 8:7 with square pixels. Every other shape has something free beside it, or above and below it
function NovaLayout_StageIn(width, height) {
    var aspect = global.NovaSquarePixels ? 8 / 7 : 4 / 3;
    var h = min(height, floor(width / aspect));
    // Integer scaling gives every game pixel the same whole number of screen rows.
    if (global.NovaIntegerScale && h >= 224) h = 224 * floor(h / 224);
    var w = min(width, round(h * aspect));
    return {x: floor((width - w) / 2), y: floor((height - h) / 2), w: w, h: h};
}

// Where it rests, in pixels of what scripts draw on: also behind the buttons of a phone (NovaTouch_Fill)
function NovaLayout_Stage() {
    var part = NovaTouch_Part(), stage = NovaLayout_StageIn(part[2], part[3]);
    stage.x += part[0];
    stage.y += part[1];
    return stage;
}

// Where the 256x224 of the game are now. What stands at a thing in the room counts from there (NovaHD_Point). The eye behind Link sees as far aside as the screen is
// wide, so its picture has all of the window, and hearts and panels stand where they stand around a stage. On a phone that is held upright it ends at the buttons,
// or he would walk behind them
function NovaWorldRect(width, height) {
    if (!NovaThird_On()) return NovaLayout_StageIn(width, height);
    var part = NovaTouch_Part();
    return {x: 0, y: 0, w: width, h: NovaTouch_There() && height > width ? part[1] + part[3] : height};
}

// The HD-2D picture has all of the window, also on a phone. While it flies into the game, the flight says what it needs. Of oRender, for the picture that comes:
// before its first one the view is not on yet, so there the player's wish says it
function NovaLayout_Fill() { if (global.NovaFlight == undefined) NovaTouch_Fill(NovaShownWidth > 0 ? NovaHD_On() : global.NovaHDView); }

// `tilted` is whether it is for the HD-2D picture
function NovaHUDLayout(width, height, tilted = NovaHD_On()) {
    var stage = tilted ? NovaLayout_Stage() : NovaLayout_StageIn(width, height), world = tilted && NovaThird_On() ? NovaWorldRect(width, height) : stage;
    var fit = min(world.w / 256, world.h / 224);
    var scale = max(1, min(floor(fit), round(fit * 0.75)));
    var columns = floor(world.w / scale);
    var rows = floor(world.h / scale);
    var left = world.x + floor((world.w - columns * scale) / 2);
    var top = world.y + floor((world.h - rows * scale) / 2);
    // Side gutters wide enough for the original 72-pixel Status panels dock them there, on a phone between its buttons
    var panel_top = world.y, panel_bottom = world.y + world.h;
    var free = !tilted && NovaTouch_There() ? NovaTouch_FreeBeside(NovaSidesButtons, world.x, panel_top, panel_bottom, width, height) : [panel_top, panel_bottom];
    var panel_scale = floor(min((world.x - 8) / 72, (free[1] - free[0]) / 224));
    var layout = {scale: scale, width: columns, height: rows, x: left, y: top,
        world_left: world.x, world_top: world.y, world_width: world.w, world_height: world.h, world_x: world.w / 256, world_y: world.h / 224,
        stage_left: stage.x, stage_top: stage.y, stage_width: stage.w, stage_height: stage.h,
        screen_width: width, screen_height: height, panel_scale: panel_scale, docked: panel_scale >= 2,
        panel_y: floor((free[0] + free[1] - 224 * panel_scale) / 2),
        above: 0, below: 0, beside: stage.x, raised: false, sides: 0, low: undefined, touch: false, covered_bottom: 0,
        full: false, wide_edge: false, stacked_y: undefined,
        right: left + (columns - 16) * scale, footer_y: top + (rows - 15) * scale,
        footer_left: left + 16 * scale, footer_width: (columns - 32) * scale};
    if (tilted) NovaLayout_Arrange(layout);
    return layout;
}

// What is free around the stage, in pixels and up to a notch or to round corners, and what stands there over the HD-2D picture
function NovaLayout_Arrange(layout) {
    var lost = NovaWindow_Edges(), right = layout.screen_width - layout.stage_left - layout.stage_width;
    layout.above = max(0, layout.stage_top - lost[1]);
    layout.below = max(0, layout.screen_height - layout.stage_top - layout.stage_height - lost[3]);
    layout.touch = NovaTouch_There();
    layout.full = NovaLayout_IsFull();
    layout.wide_edge = layout.full && layout.screen_width > ceil(layout.screen_height * 16 / 9);
    layout.beside = max(0, min(layout.stage_left - lost[0], right - lost[2]));
    if (!layout.wide_edge) layout.beside = min(layout.beside, ceil((layout.screen_height * 16 / 9 - layout.stage_width) / 2));
    if (layout.touch) layout.covered_bottom = max(0, layout.stage_top + layout.stage_height - NovaTouch_Free([NovaTouch.Select, NovaTouch.Start], layout.screen_height)[1]);
    layout.low = NovaSidesLow_Find(layout);
    layout.sides = NovaSides_Fit(layout);
    if (layout.wide_edge && layout.sides == NovaSidesHeight) {
        // Leave the top corners for the item and hearts, the bottom ones for hints. In a short window they stand beside the panels.
        var scale = NovaStatus_Scale(layout), start = NovaStatusTall + 10;
        var bottom = NovaHint_Corner(layout.stage_width, layout.stage_height)[1] / scale - 15;
        if (bottom - start >= NovaSidesHeight + 6) layout.stacked_y = layout.stage_top / scale + (start + bottom - NovaSidesHeight) / 2;
    }
    layout.docked = layout.sides == NovaSidesHeight || layout.sides == NovaSidesLow;
    layout.raised = NovaStatus_FitsAbove(layout);
}
