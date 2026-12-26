// Where the picture of the game, its side panels and hints are on a screen of any size.

// The playfield keeps the SNES 4:3 picture, or 8:7 with square pixels; other screen shapes add borders.
function NovaWorldRect(width, height) {
    var aspect = global.NovaSquarePixels ? 8 / 7 : 4 / 3;
    var h = min(height, floor(width / aspect));
    // Integer scaling gives every game pixel the same whole number of screen rows.
    if (global.NovaIntegerScale && h >= 224) h = 224 * floor(h / 224);
    var w = min(width, round(h * aspect));
    return {x: floor((width - w) / 2), y: floor((height - h) / 2), w: w, h: h};
}

// `tilted` is whether it is for the HD-2D picture
function NovaHUDLayout(width, height, tilted = NovaHD_On()) {
    var world = NovaWorldRect(width, height);
    var fit = min(world.w / 256, world.h / 224);
    var scale = max(1, min(floor(fit), round(fit * 0.75)));
    var columns = floor(world.w / scale);
    var rows = floor(world.h / scale);
    var left = world.x + floor((world.w - columns * scale) / 2);
    var top = world.y + floor((world.h - rows * scale) / 2);
    // Side gutters wide enough for the original 72-pixel Status panels dock them there, on a phone between its buttons
    var free = !tilted && NovaTouch_There() ? NovaSides_FreeRows(height) : [0, height];
    var panel_top = max(world.y, free[0]);
    var panel_bottom = min(world.y + world.h, free[1]);
    var panel_scale = floor(min((world.x - 8) / 72, (panel_bottom - panel_top) / 224));
    // Those of the HD-2D picture are smaller, but not in every size. And nothing of its own lies under the buttons of a phone
    var sides = tilted ? NovaSides_Fit(world, height) : 0;
    var docked = tilted ? sides == NovaSidesHeight : panel_scale >= 2;
    var touch = tilted && NovaTouch_There();
    free = touch ? NovaTouch_Free([NovaTouch.Status, NovaTouch.Select, NovaTouch.Start], height) : [0, height];
    return {scale: scale, width: columns, height: rows, x: left, y: top,
        world_left: world.x, world_top: world.y, world_width: world.w, world_height: world.h,
        screen_width: width, screen_height: height, panel_scale: panel_scale, docked: docked,
        panel_y: floor((panel_top + panel_bottom - 224 * panel_scale) / 2),
        world_x: world.w / 256, world_y: world.h / 224,
        sides: sides, touch: touch, covered_top: max(0, free[0] - world.y), covered_bottom: max(0, world.y + world.h - free[1]),
        right: left + (columns - 16) * scale, footer_y: top + (rows - 15) * scale,
        footer_left: left + 16 * scale, footer_width: (columns - 32) * scale};
}
