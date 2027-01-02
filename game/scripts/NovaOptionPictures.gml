// Beside the options stands a picture of what the chosen one does. In the pause menu those that change the picture of the game show the
// game itself. In the first menu a small room on a table shows them, and the others have a stage with things from the game.

function NovaOptions_DrawPicture(state, row, x, y, width, height) {
    if (row == "menu_text") {
        NovaOptions_DrawMenuText(x, y, width, height);
        return;
    }
    var shown = array_contains(["hd2d", "hd2d_quality", "hd2d_blur", "camera", "shoulder", "crt", "square_pixels", "integer_scale"], row);
    if (shown && state.context == "pause") NovaOptions_DrawGame(row, x, y, width, height);
    else if (row == "companion") NovaOptions_DrawCompanion(x, y, width, height);
    else if (row == "split_screen") NovaOptions_DrawSplit(x, y, width, height);
    else if (row == "stream" || row == "stream_open") NovaOptions_DrawModel("stream", x, y, width, height);
    else if (row == "run_timer") NovaTimer_DrawSample(x, y, width, height);
    else if (row == "frame_rate") NovaPace_DrawSample(x, y, width, height);
    else if (row == "smooth_motion") NovaSmooth_DrawSample(x, y, width, height);
    else if (row == "frame_limit") NovaSmooth_DrawSample(x, y, width, height, NovaLimit_Pictures());
    else if (row == "hdr" || row == "hdr_white") NovaHDR_DrawSample(x, y, width, height);
    else if ((shown && (row != "camera" || global.NovaCamera == 0)) || row == "extended_view" || row == "full_screen" || row == "app_list") NovaOptions_DrawModel(row, x, y, width, height);
    else NovaOptions_DrawScene(row, x, y, width, height);
}

// Each choice in its own letters. The line marks the one in use even without the colour.
function NovaOptions_DrawMenuText(x, y, width, height) {
    var names = SayAll("options.menu_text"), middle = x + width / 2, step = min(29, height / 2);
    var ui = global.NovaUI, chosen = ui.lettering;
    for (var i = 0; i < array_length(names); i++) {
        ui.lettering = i;
        var name = names[i], size = min(step / 20, NovaUI_Fitting(name, width - 12, 1.4));
        var top = y + height / 2 + (i - 0.5) * step - 8 * size;
        var right = NovaUI_Text(middle, top, name, size, i == chosen ? NovaGold : NovaQuiet, 0.5);
        if (i == chosen) NovaUI_Line(2 * middle - right, top + 16 * size, 2 * (right - middle), 1, NovaGold);
    }
    ui.lettering = chosen;
}

// The picture of the game as it is now: around Link in its own size, or all of it where the edges matter
function NovaOptions_DrawGame(row, x, y, width, height) {
    var frame = oRender.NovaFrame;
    if (!surface_exists(frame)) return;
    var ui = global.NovaUI;
    var screen_w = display_get_gui_width();
    var screen_h = display_get_gui_height();
    var world = NovaLayout_Stage();
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    if (row == "square_pixels" || row == "integer_scale") {
        // The screen with its borders
        var fit = min(width / screen_w, height / screen_h);
        var left = x + (width - screen_w * fit) / 2;
        var top = y + (height - screen_h * fit) / 2;
        NovaUI_Fill(left, top, screen_w * fit, screen_h * fit, c_black);
        draw_surface_stretched_ext(frame, left + world.x * fit, top + world.y * fit, world.w * fit, world.h * fit, c_white, ui.alpha);
        NovaUI_Glass(NovaGlass.Slot, left, top, screen_w * fit, screen_h * fit, 0.6);
    } else {
        var zoom = row == "hd2d_blur" ? max(height * ui.pixels / world.h, width * ui.pixels / world.w) : 1;
        var part_w = min(1024, width * ui.pixels / zoom / world.w * 1024);
        var part_h = min(896, height * ui.pixels / zoom / world.h * 896);
        var link = instance_exists(oLink) && instance_exists(oCamera) ? NovaHD_Point(oLink.x, oLink.y) : [128, 112];
        var from_x = clamp(link[0] * 4 - part_w / 2, 0, 1024 - part_w);
        var from_y = clamp(link[1] * 4 - part_h / 2, 0, 896 - part_h);
        draw_surface_part_ext(frame, from_x, from_y, part_w, part_h, x, y, width / part_w, height / part_h, c_white, ui.alpha);
    }
    gpu_set_texfilter(filter);
}

// ---- The small room

// The whole picture in pixels of the small room. The room itself is as high as a playfield and lies in the middle
#macro NovaModelW 44
#macro NovaModelH 46
#macro NovaModelRoomH 33
#macro NovaModelPlan 16  // no floor: it has the last colours of NovaMapColors and a corner at the upper right

// `height` follows the HD-2D option, so one sees the room rise. `key` says what `room` shows, `scene` has the hero in it
global.NovaModel = {height: 1, full: 0, listed: 0, time: 0, key: "", detail: 0, room: -1, scene: -1};

// Shade and light for each quality. What the program chooses itself looks like "High" here
global.NovaModelLooks = [[1, 0.8], [0.25, 0], [0.7, 0.3], [1, 0.8], [1, 1.3]];

function NovaModel_Free() {
    var model = global.NovaModel;
    if (surface_exists(model.room)) surface_free(model.room);
    if (surface_exists(model.scene)) surface_free(model.scene);
    model.room = -1;
    model.scene = -1;
    model.key = "";
}

function NovaModel_MakeRoom(detail, extra) {
    var model = global.NovaModel;
    var look = global.NovaModelLooks[global.NovaHDQuality];
    var blur = global.NovaHDView ? global.NovaHDBlur : 0;
    var key = string(round(model.height * 50)) + "," + string(global.NovaHDQuality) + "," + string(blur) + "," + string(detail) + "," + string(extra);
    if (model.key == key && surface_exists(model.room)) return;
    NovaModel_Free();
    model.key = key;
    model.detail = detail;
    var plate = NovaMap_MakeRoom(NovaModelPlan, NovaModelW + 2 * extra, NovaModelRoomH, detail, [model.height, look[0], look[1]]);
    var width = NovaModelW * detail;
    var height = NovaModelH * detail;
    model.scene = surface_create(width, height);
    model.room = surface_create(width, height);
    surface_set_target(model.room);
    draw_clear_alpha(#15101D, 1);
    NovaUI_Begin(0, 0, detail);
    NovaSoft_Draw(NovaSoft.Pool, -6, 2, NovaModelW + 12, NovaModelH - 2, #B08058, 0.32 * look[1] * model.height);
    NovaUI_End();
    draw_surface(plate, -extra * detail, (NovaModelH - NovaModelRoomH) / 2 * detail);
    surface_reset_target();
    surface_free(plate);
    if (blur > 0) NovaModel_Blur(model.room, blur * detail * 0.03);
}

// Both ends get soft, more and more towards the edge
function NovaModel_Blur(picture, reach) {
    var width = surface_get_width(picture);
    var height = surface_get_height(picture);
    var one = surface_create(width, height);
    var two = surface_create(width, height);
    gpu_set_blendenable(false);
    NovaUI_BlurPass(picture, one, reach / width, 0);
    NovaUI_BlurPass(one, two, 0, reach / height);
    gpu_set_blendenable(true);
    surface_set_target(picture);
    var rows = height * 0.45;
    var step = 2;
    for (var i = 0; i < rows; i += step) {
        var part = NovaUI_Ease((1 - i / rows) * 1.4);
        draw_surface_part_ext(two, 0, i, width, step, 0, i, 1, 1, c_white, part);
        draw_surface_part_ext(two, 0, height - i - step, width, step, 0, height - i - step, 1, 1, c_white, part);
    }
    surface_reset_target();
    surface_free(one);
    surface_free(two);
}

// The room with the hero who walks in it, `rows` of the picture from its middle
function NovaModel_Draw(x, y, width, height, rows, extra = 0) {
    var world = matrix_get(matrix_world);
    matrix_set(matrix_world, matrix_build_identity());
    NovaModel_MakeRoom(clamp(ceil(global.NovaUI.pixels * width / NovaModelW), 3, 9), extra);
    var model = global.NovaModel;
    var raised = model.height;
    surface_set_target(model.scene);
    draw_surface(model.room, 0, 0);
    NovaUI_Begin(0, 0, model.detail);
    var shade = global.NovaHDQuality == 1 ? 0 : raised;
    NovaModel_DrawThing(sPot, 0, 12.5, 22, shade, 2);
    NovaModel_DrawThing(sTorch_Lit, (current_time div 130) mod 4, 32, 25, shade, 0.6);
    // Its light, which flickers a little
    var light = global.NovaModelLooks[global.NovaHDQuality][1] * raised * (0.92 + 0.05 * sin(current_time / 170) + 0.03 * sin(current_time / 61));
    if (light > 0) {
        gpu_set_blendmode(bm_add);
        NovaSoft_Draw(NovaSoft.Pool, 14, 10, 27, 20, #C86828, 0.6 * light);
        NovaSoft_Draw(NovaSoft.Pool, 32 - 5, 18.5 - 5, 10, 10, #FFB050, 0.5 * light);
        gpu_set_blendmode(bm_normal);
    }
    if (shade > 0.3) NovaStage_Shade(22, 28.6, 17, 0.9 * shade, 0.32);
    NovaFigure_Draw(global.LinkCharacterIndex, NovaFigure_Walking(), 22, 29, 0.68, 1, c_white, 0.4 * raised);
    NovaUI_End();
    surface_reset_target();
    matrix_set(matrix_world, world);
    var part_h = rows * model.detail;
    draw_surface_part_ext(model.scene, 0, (NovaModelH - rows) / 2 * model.detail, NovaModelW * model.detail, part_h, x, y,
        width / (NovaModelW * model.detail), height / part_h, c_white, global.NovaUI.alpha);
}

// `foot` is how far its foot lies above the lower edge of its picture
function NovaModel_DrawThing(sprite, frame, px, py, shade, foot) {
    var scale = 0.55;
    var width = sprite_get_width(sprite) * scale;
    var height = sprite_get_height(sprite) * scale;
    if (shade > 0) NovaStage_Shade(px, py - foot, width * 1.5, 0.8 * shade, 0.4);
    NovaUI_Sprite(sprite, frame, px - width / 2 + sprite_get_xoffset(sprite) * scale, py - height + sprite_get_yoffset(sprite) * scale, scale, 1, c_white, 0.4 * shade, shade);
}

function NovaOptions_DrawModel(row, x, y, width, height) {
    var model = global.NovaModel;
    var passed = current_time - model.time;
    model.time = current_time;
    var quick = passed > 250 ? 1 : 1 - power(0.82, passed * 0.06);
    var raised = NovaOption_Get("hd2d");
    model.height = lerp(model.height, raised, quick);
    if (abs(model.height - raised) < 0.01) model.height = raised;
    if (row == "stream" || row == "square_pixels" || row == "integer_scale" || row == "extended_view" || row == "full_screen" || row == "app_list") {
        NovaUI_Fill(x, y, width, height, #15101D, 1, 2, 0.05);
        NovaOptions_DrawScreen(row, x, y, width, height, quick);
        return;
    }
    NovaModel_Draw(x, y, width, height, NovaModelH);
    if (row == "crt" && NovaOption_Get("crt")) {
        for (var i = 0; i < height; i += 2) NovaUI_Fill(x, y + i, width, 0.9, c_black, 0.34);
        NovaUI_Fill(x, y, width, height, #60C0FF, 0.05);
    }
}

// The screen of this device in small, with the borders that the game has on it
function NovaOptions_DrawScreen(row, x, y, width, height, quick) {
    var desk = row == "stream" || row == "full_screen" || row == "app_list" || row == "extended_view";
    var game = NovaTouch_Part(); // it does not go on behind the buttons of a phone
    var screen_w = row == "extended_view" ? 21 : (desk ? 16 : max(1, game[2]));
    var screen_h = row == "extended_view" || row == "stream" ? 9 : (desk ? 10 : max(1, game[3]));
    var fit = min((width - 14) / screen_w, (height - 34) / screen_h);
    var wide = screen_w * fit;
    var high = screen_h * fit;
    var left = x + (width - wide) / 2;
    var top = y + (height - high) / 2 - 5;
    // Its case and foot
    NovaUI_Fill(x + width / 2 - 9, top + high + 2, 18, 9, #2C2438, 1, 0);
    NovaUI_Fill(x + width / 2 - 22, top + high + 9, 44, 4, #4A3E5C, 1, 1.4, 0.1);
    NovaUI_Fill(left - 3.5, top - 3.5, wide + 7, high + 7, #4A3E5C, 1, 2, 0.12);
    NovaUI_Fill(left, top, wide, high, c_black);
    if (row == "stream") {
        NovaStream_Sample(left, top, wide, high);
        return;
    }
    if (row == "extended_view") {
        NovaOptions_DrawExtended(left, top, wide, high);
        return;
    }
    if (!desk) {
        var world = NovaWorldRect(screen_w, screen_h);
        NovaModel_Draw(left + world.x * fit, top + world.y * fit, world.w * fit, world.h * fit, NovaModelRoomH);
        return;
    }
    var model = global.NovaModel;
    if (row == "app_list") {
        model.listed = lerp(model.listed, NovaOption_Get(row), quick);
        NovaOptions_DrawApps(left, top, wide, high, model.listed);
        return;
    }
    // A window on the desk, or all of the screen
    model.full = lerp(model.full, NovaOption_Get(row), quick);
    var part = lerp(0.58, 1, model.full);
    var window_w = wide * part;
    var window_h = high * part;
    var window_x = left + (wide - window_w) / 2;
    var window_y = top + (high - window_h) / 2;
    NovaUI_Fill(left, top, wide, high, #34415C, 1 - model.full, 0, 0.14);
    if (model.full < 0.98) {
        NovaUI_Fill(window_x - 0.6, window_y - 5.5, window_w + 1.2, window_h + 6.1, #8C7CA8, 1 - model.full, 0.6);
        NovaUI_Fill(window_x + window_w - 4, window_y - 4, 2.5, 2.5, #2C2438, 1 - model.full);
    }
    NovaUI_Fill(window_x, window_y, window_w, window_h, c_black);
    var world_w = min(window_w, window_h * 4 / 3);
    NovaModel_Draw(window_x + (window_w - world_w) / 2, window_y, world_w, window_h, NovaModelRoomH);
}

// A wide screen in small: full bright view with panels at the edges, framed sides with panels near the middle, or 4:3 alone
function NovaOptions_DrawExtended(left, top, wide, high) {
    var mode = global.NovaExtendedView, stage_w = high * 4 / 3, stage_x = left + (wide - stage_w) / 2;
    // The usual model has a margin and walls on either side. Build those outside the screen so the floor reaches both edges.
    NovaModel_Draw(left, top, wide, high, NovaModelW * high / wide, 10);
    if (mode != 0) {
        var shade = mode == 1 ? 0.5 : 1;
        NovaUI_Fill(left, top, stage_x - left, high, c_black, shade);
        NovaUI_Fill(stage_x + stage_w, top, stage_x - left, high, c_black, shade);
    }
    var panel_w = 7.5, panel_h = high * 0.56;
    var px = mode == 0 ? left + 2.5 : stage_x - panel_w - 2.5;
    var rx = mode == 0 ? left + wide - 2.5 - panel_w : stage_x + stage_w + 2.5;
    var py = mode == 0 ? top + high * 0.30 : top + (high - panel_h) / 2;
    NovaUI_Fill(px, py, panel_w, panel_h, #1A1426, 0.92, 1);
    NovaUI_Fill(rx, py, panel_w, panel_h, #1A1426, 0.92, 1);
    // A few equipment slots on the left and the map and floors on the right, so the panels cannot be mistaken for borders.
    for (var i = 0; i < 6; i++) NovaUI_Fill(px + 1.1 + (i mod 2) * 3, py + 1.5 + (i div 2) * 3, 2.2, 2.2, i < 2 ? NovaWhite : NovaQuiet, i < 2 ? 0.85 : 0.35, 0.4);
    NovaUI_Fill(rx + 1, py + 1.5, panel_w - 2, 5, #D2B278, 1, 0.5);
    NovaUI_LineDown(rx + panel_w / 2, py + 8, panel_h - 10, 0.8, NovaGold);
    var lx = mode == 0 ? left + 2.5 : stage_x + 2.5;
    NovaUI_Fill(lx, top + 2.6, 2.2, 6.2, NovaMagicGreen, 1, 0.6);
    NovaUI_Fill(lx + 3.4, top + 2.6, 5.2, 5.2, #1A1426, 0.92, 0.8);
    var hx = mode == 0 ? left + wide - 13 : stage_x + stage_w - 13;
    NovaUI_Hearts(hx, top + 2.6, 3, 3, 3.8, 3.4);
}

// The apps of a computer as plain tiles, and in their middle the game. `listed` goes from 0 to 1 when it comes
function NovaOptions_DrawApps(left, top, width, height, listed) {
    static colours = [#4E6E90, #7A5C8A, #50806C, #90704C, #5C6494, #8A5866, #648050, #4A8088];
    var size = 13, gap = 7, across = 5, down = 3;
    NovaUI_Fill(left, top, width, height, #28304A, 1, 0, 0.12);
    left += (width - across * size - (across - 1) * gap) / 2;
    top += (height - down * size - (down - 1) * gap) / 2;
    for (var i = 0; i < across * down; i++) {
        if (i != across * down div 2) NovaUI_Fill(left + (i mod across) * (size + gap), top + (i div across) * (size + gap), size, size, colours[(i * 5) mod 8], 0.75, 3, 0.14);
    }
    if (listed < 0.02) return;
    var big = 19 * listed;
    var middle_x = left + 2 * (size + gap) + size / 2;
    var middle_y = top + size + gap + size / 2;
    NovaSoft_Draw(NovaSoft.Pool, middle_x - big, middle_y - big, 2 * big, 2 * big, #FFC060, 0.35 * listed);
    NovaOptions_DrawGate(middle_x - big / 2, middle_y - big / 2, big);
}

// The gate of a castle, the sign of the game: a wall with four teeth, an arch, the way through it and the light at its end
function NovaOptions_DrawGate(left, top, size) {
    static arches = [[11.2, 11, #FFD47A], [8.6, 9.6, #4A2634], [4.4, 5.6, #FFF0B8]];
    var part = size / 16;
    for (var i = 0; i < 4; i++) NovaUI_Fill(left + i * 4.4 * part, top, 2.8 * part, 4 * part, #E8B060);
    NovaUI_Fill(left, top + 2.4 * part, size, size - 2.4 * part, #B87038, 1, 0, 0.2);
    for (var i = 0; i < 3; i++) {
        var width = arches[i][0] * part;
        var height = arches[i][1] * part;
        NovaUI_Fill(left + (size - width) / 2, top + size - height, width, height, arches[i][2], 1, width * 0.32);
        NovaUI_Fill(left + (size - width) / 2, top + size - height / 2, width, height / 2, arches[i][2]);
    }
}

// ---- The stage

// A small round stage in a dark niche. Answers where things stand on it
function NovaOptions_DrawStage(x, y, width, height) {
    NovaUI_Fill(x, y, width, height, #140F1C, 1, 2, 0.05);
    var middle = x + width / 2;
    var ground = y + height * 0.72;
    var wide = min(width - 16, height * 1.1);
    NovaStage_Draw(middle, ground, wide, wide * 0.30, 4, 0, 0, wide * 0.5);
    NovaStage_Beam(middle, y + 1, ground + 3, wide * 0.8, 1, 6);
    return {x: middle, y: ground};
}

// The adventure above and the second screen as it would be with this choice.
function NovaOptions_DrawCompanion(x, y, width, height) {
    var high = min((height - 24) / 2, (width - 14) * 0.68), wide = high / 0.68;
    var left = x + (width - wide) / 2, top = y + height / 2 - high - 5, lower = top + high + 10;
    for (var i = 0; i < 2; i++) {
        var py = i ? lower : top;
        NovaUI_Fill(left - 3, py - 3, wide + 6, high + 6, #4A3E5C, 1, 2, 0.12);
        NovaUI_Fill(left, py, wide, high, #100E18);
    }
    NovaModel_Draw(left, top, wide, high, NovaModelRoomH);
    if (global.NovaCompanionWanted) {
        var size = high * 0.66;
        NovaUI_Icon(sItem_Map, 0, left + wide * 0.28 - size / 2, lower + (high - size) / 2, size);
        NovaUI_Icon(sItem_BombBag, 0, left + wide * 0.72 - size / 2, lower + (high - size) / 2, size);
    } else if (NovaWindow_CompactHD()) {
        var side = high * 0.66;
        NovaUI_Icon(sItem_Map, 0, x + (width - side) / 2, lower + (high - side) / 2, side);
    }
}

// The same two heroes up close, with one view or a view each.
function NovaOptions_DrawSplit(x, y, width, height) {
    var count = global.NovaAlwaysSplit ? 2 : 1, wide = width / count, scale = min(1.8, (wide - 16) / 44, height / 54);
    for (var i = 0; i < count; i++) {
        var stage = NovaOptions_DrawStage(x + i * wide, y, wide, height);
        for (var who = 0; who < 2; who++) {
            var px = stage.x + (who == 0 ? -11 : 11) * scale;
            NovaOptions_DrawHero(who == 0 ? LinkCharacter.Link : LinkCharacter.Fox, NovaFigure_Walking(), px, stage.y, scale);
            if (count == 1 || who == i) NovaPartyStatus_Stones(px, stage.y - 30 * scale, who, 1);
        }
    }
    if (count == 2) NovaUI_LineDown(x + wide, y, height, 1, NovaGold);
}

// Moving bars: waves for music, beats for sounds. `value` from 0 to 10
function NovaOptions_DrawBars(px, py, value, beats) {
    var count = 11;
    for (var i = 0; i < count; i++) {
        var far = abs(i - count div 2) / (count div 2);
        var wave = 0.55 + 0.45 * sin(current_time / 230 + i * 1.3) * sin(current_time / 410 - i * 0.7);
        if (beats) wave = (1 - far * 0.8) * power(1 - frac(current_time / 900), 2) * (0.7 + 0.3 * sin(i * 2.3));
        var high = 2 + 34 * wave * value / 10;
        NovaUI_Fill(px - count * 3.6 + i * 7.2 + 1, py - high / 2, 5, high, value > 0 ? NovaGold : #4A4060, 1, 1, 0.25);
    }
}

// A phone as it lies in the hand, with a turning arrow or the lock.
function NovaOptions_DrawRotation(px, py, locked) {
    static wide = NovaPen_Block(0, 0, 62, 34, 5), high = NovaPen_Block(0, 0, 34, 62, 5);
    static turn = NovaPen_Round([9, 0, 9, 9, 0, 9, -9, 9, -9, 0, -9, -9, 0, -9, 6, -7], false);
    static bow = NovaPen_Round([-5, 0, -5, -10, 5, -10, 5, 0], false);
    var across = display_get_width() > display_get_height();
    NovaPen_Stroke(across ? wide : high, px, py, 1, 1, 1.6, NovaPadInk, 1);
    NovaPen_Dot(px, py - (across ? 14 : 28), 1, NovaPadInk);
    if (locked) {
        NovaPen_Stroke(bow, px, py, 1, 1, 2, NovaGold, 1);
        NovaUI_Fill(px - 8, py - 1, 16, 11, NovaGold, 1, 1, 0.3);
        NovaPen_Dot(px, py + 4, 1.6, #382334);
    } else {
        NovaPen_Stroke(turn, px, py, 1, 1, 2, NovaGold, 1);
        NovaPen_Stroke([4, -12, 7, -6, 1, -4], px, py, 1, 1, 2, NovaGold, 1);
    }
}

// Things hover a little over the stage
function NovaOptions_DrawThing(sprite, frame, px, py, scale, colour = c_white, hover = true) {
    var lift = hover ? 5 + 1.5 * sin(current_time / 600) : 5;
    var wide = sprite_get_width(sprite) * scale;
    var high = sprite_get_height(sprite) * scale;
    NovaStage_Shade(px, py, wide * 0.9, 0.7);
    NovaUI_Sprite(sprite, frame, px - wide / 2 + sprite_get_xoffset(sprite) * scale, py - lift - high + sprite_get_yoffset(sprite) * scale, scale, 1, colour, 0.3);
}

function NovaOptions_DrawHero(character, pose, px, py, scale, colour = c_white) {
    NovaFigure_Mirror(character, pose, px, py, scale, 11, 0.28, colour);
    NovaStage_Shade(px, py - 0.5, 21 * scale, 0.7, 0.3);
    NovaFigure_Draw(character, pose, px, py, scale, 1, colour, 0.35);
}

// Everything on it has room above a stage of 96 units. On a phone, where the help stands below it, there are fewer
function NovaOptions_DrawScene(row, x, y, width, height) {
    var stage = NovaOptions_DrawStage(x, y, width, height), part = min(1, height / 96);
    NovaUI_Keep();
    NovaUI_Shrink(stage.x * (1 - part), stage.y * (1 - part), part);
    NovaOptions_DrawOnStage(row, stage.x, stage.y, height / part);
    NovaUI_End();
}

// `py` is the ground of the stage, `height` that of the picture
function NovaOptions_DrawOnStage(row, px, py, height) {
    var value = NovaOption_Get(row), y = py - height * 0.72;
    switch (row) {
        case "item_messages":
            NovaOptions_DrawThing(sItem_Hookshot, 0, px, py, 2.2);
            if (value) {
                var sample = Say("options.item_messages.sample");
                if (beyond_line_words(sample) != undefined) {
                    var lines = NovaUI_Lines(sample, 86, 0.8);
                    var top = y + 8 - (array_length(lines) - 1) * 8;
                    NovaUI_Glass(NovaGlass.Tag, px - 47, top, 94, 8 + array_length(lines) * 12);
                    for (var i = 0; i < array_length(lines); i++) NovaUI_Text(px, top + 2 + i * 12, lines[i], 0.8, NovaCream, 0.5);
                } else {
                    NovaUI_Glass(NovaGlass.Tag, px - 47, y + 8, 94, 20);
                    NovaUI_Text(px, y + 10, sample, 0.8, NovaCream, 0.5);
                }
            }
            break;
        case "skip_title":
            NovaUI_Glyph(NovaConfirmBinding(), px - 32, py - 28, 28);
            for (var i = 0; i < 2; i++) NovaOptions_DrawForward(px + 14 + i * 15, py - 28, value);
            break;
        case "stream_privacy": NovaOptions_DrawThing(sItem_Shield, 1, px, py, 2.5, value ? c_white : #695C74); break;
        case "statistics": NovaStatistics_DrawChart(px, py, 22, 52, global.NovaStatistics == true ? NovaGold : #50465E, 0.6); break;
        case "seasons":
            NovaOptions_DrawThing(value ? sItem_Treasure_Xmas1 : sItem_Treasure, 0, px + 20, py - 5, 1.9);
            NovaOptions_DrawThing(sPot, value ? 2 : 0, px - 20, py + 3, 1.9);
            break;
        case "lantern": NovaLantern_DrawSample(px, py + 3, 2.6); break;
        case "gore": NovaOptions_DrawThing(sBone, 0, px, py, 2.4, value ? c_white : #50465E); break;
        case "music": case "mute_music":
            NovaOptions_DrawBars(px, py - 30, global.NovaMuteMusic ? 0 : NovaOption_Get("music"), false);
            break;
        case "sfx":
            NovaOptions_DrawThing(sItem_Sword, 0, px, py, 2.2);
            NovaOptions_DrawBars(px, y + 20, value, true);
            break;
        case "vibration":
            var shake = frac(current_time / 1400) < 0.3 ? sin(current_time / 14) * value * 0.16 : 0;
            NovaPad_DrawGamepad(px + shake, py - 35, 0.6);
            break;
        case "rotation": NovaOptions_DrawRotation(px, py - 34, value); break;
        case "touch_way": case "touch_size": NovaPadGlass_DrawWish(row, px, py - 34); break;
        case "touch_clear":
            NovaOptions_DrawHero(global.LinkCharacterIndex, NovaFigure_Walking(), px, py + 3, 2.6);
            NovaPadGlass_DrawWish(row, px, py - 34);
            break;
        case "shoulder": NovaOptions_DrawHero(global.LinkCharacterIndex, NovaPose.Up, px + (value == 0 ? 14 : -14), py + 5, 3); break;
        case "camera": NovaOptions_DrawHero(global.LinkCharacterIndex, NovaPose.Up, px, py + 5, 3); break;
        case "look_speed":
            // He is seen from all sides, as quickly as the eye goes around him.
            NovaOptions_DrawHero(global.LinkCharacterIndex, floor(current_time * power(2, (value - 5) / 3) / 420) mod 4, px, py + 3, 2.6);
            break;
        case "look_invert":
            NovaOptions_DrawHero(global.LinkCharacterIndex, NovaPose.Up, px, py + 3, 2.6);
            for (var side = -1; side <= 1; side += 2) {
                var lift = 4 * sin(current_time / 420) * (value ? -1 : 1);
                NovaUI_Glyph({__type: "gamepad axis", __value: gp_axisrv, __axis_negative: side < 0}, px + side * 44 - 12, py - 42 + (side < 0 ? lift : -lift), 24);
            }
            break;
        case "touch_layout": NovaPadGlass_Draw(undefined, undefined, px, py - 36, 112, 66); break; // where each lies now
        case "gamepad": NovaPad_DrawGamepad(px, py - 35, 0.62); break;
        case "keyboard": NovaPad_DrawKeyboard(px, py - 24, 0.62); break;
        case "button_layout": NovaOptions_DrawLetters(px, y + height / 2); break;
        case "button_pictures": NovaPad_DrawGamepad(px, py - 35, 0.62); break;
        case "right_stick":
            NovaPad_DrawGamepad(px, py - 44, 0.56, value == 0 ? {__type: "gamepad axis", __value: gp_axisrh} : undefined);
            if (value == 0) NovaOptions_DrawThing(sItem_Sword, 0, px, py + 4, 1.6);
            break;
        case "between":
            for (var side = -1; side <= 1; side += 2) {
                NovaStage_Shade(px + side * 31, py, 32, 0.7);
                NovaOptions_DrawGate(px + side * 31 - 14, py - 30, 28);
            }
            if (value == 2) {
                static arch = NovaPen_Round([-30, -36, 0, -65, 30, -36], false);
                NovaPen_Stroke(arch, px, py, 1, 1, 1.6, NovaGold, 1);
                NovaUI_Arrow(px + 30, py - 37, 7);
            } else if (value == 1) {
                for (var i = -2; i <= 2; i++) NovaUI_Fill(px + 5 * i - 2, py - 25, 4, 19, c_black, 1 - abs(i) * 0.35);
            } else {
                NovaUI_Fill(px - 10, py - 17, 18, 2, NovaGold);
                NovaUI_Arrow(px + 9, py - 16, 9, 3);
            }
            break;
        case "shaking":
            // Show the travel beside a still pot. Choosing a calmer picture should never shake the page.
            NovaOptions_DrawThing(sPot, 0, px, py, 2.4, c_white, false);
            for (var side = -1; side <= 1; side += 2) {
                for (var i = 0; i < ceil(value / 3); i++) {
                    NovaPen_Stroke([0, -10, 4, -4, 0, 3, 4, 10], px + side * (21 + i * 5), py - 23, 1, side, 1.5, NovaGold, 0.9 - i * 0.15);
                }
            }
            break;
        case "flashes":
            // A steady pool of light, never a flashing sample.
            NovaSoft_Draw(NovaSoft.Pool, px - 46, py - 69, 92, 80, #9ACBFF, 0.12 + value * 0.065);
            NovaStage_Shade(px, py, 36, 0.7);
            NovaPen_Stroke([8, -54, -10, -29, 9, -32, -8, -8], px, py, 1, 1, 5, merge_color(#675C78, #FFFADE, value / 10), 1);
            break;
        case "fire":
            // Keep the flame burning without pulsing the sample itself.
            NovaSoft_Draw(NovaSoft.Pool, px - 41, py - 67, 82, 77, #FF9A42, 0.6);
            NovaOptions_DrawThing(sTorch_Lit, (current_time div 130) mod 4, px, py, 1.9, c_white, false);
            if (value) {
                for (var side = -1; side <= 1; side += 2)
                    NovaPen_Stroke([0, -13, 5, -4, 1, 3, 5, 11], px + side * 24, py - 27, 1, side, 1.4, NovaGold, 0.9);
            }
            break;
        case "dark":
            var lift = value / 10;
            NovaSoft_Draw(NovaSoft.Pool, px - 49, py - 72, 98, 84, #ACC1F4, 0.08 + 0.55 * lift);
            NovaOptions_DrawThing(sPot, 0, px, py, 2.4, merge_color(#514967, c_white, lift), false);
            break;
        case "door_light":
            NovaStage_Shade(px, py, 50, 0.7);
            NovaOptions_DrawGate(px - 22, py - 44, 44);
            if (value) {
                NovaSoft_Draw(NovaSoft.Pool, px - 26, py - 12, 52, 32, #FFBE62, 0.55);
                for (var i = 0; i < 13; i++) NovaUI_Fill(px - 6 - i / 2, py + i, 12 + i, 1, #FFF0B8, sqr(1 - i / 13));
            }
            break;
        case "assist_hearts":
            var beat = value ? 1 + 0.05 * power(0.5 + 0.5 * sin(current_time / 260), 4) : 1;
            NovaStage_Shade(px, py, 34, 0.7);
            NovaUI_Heart(px - 21 * beat, py - 27 - 21 * beat, 42 * beat, value, 1, 0, value * 0.5);
            break;
        case "assist_rupees":
            for (var i = 0; i < 3; i++) NovaOptions_DrawThing(sItem_Rupee, i, px - 26 + i * 26, py + (i == 1 ? 5 : -2), 2, value ? c_white : #70667E);
            break;
        case "custom_online":
            NovaOptions_DrawHero(LinkCharacter.Link, NovaFigure_Walking(), px - 18, py + 1, 1.65);
            NovaOptions_DrawHero(LinkCharacter.Monkey, NovaFigure_Walking(), px + 18, py + 1, 1.65, value ? c_white : #70667E);
            break;
        case "custom_outfit":
            if (global.NovaCustom.outfit >= 0) NovaOptions_DrawHero(global.NovaCustom.outfit, NovaFigure_Walking(), px, py + 4, 2.3);
            else NovaStage_Shade(px, py, 38, 0.6);
            break;
        case "custom_music": NovaOptions_DrawBars(px, py - 30, value * 10, false); break;
        case "custom_files":
        case "custom_reload":
        case "custom_open":
        case "custom_heroes":
            if (row != "custom_heroes" && global.NovaCustom.music) NovaOptions_DrawBars(px, py - 36, 7, false);
            var hero = NovaCustom_Count() > LinkCharacters ? LinkCharacters : LinkCharacter.Monkey;
            NovaOptions_DrawHero(hero, NovaFigure_Walking(), px, py + 4, 2.3);
            break;
        case "check_updates":
        case "updates": NovaOptions_DrawThing(sItem_Treasure, 0, px, py, 2.4); break;
        case "credits":
            NovaOptions_DrawHero(LinkCharacter.Girl, NovaPose.Down, px - 27, py - 6, 1.7, #A89CB8);
            NovaOptions_DrawHero(LinkCharacter.Fox, NovaPose.Down, px + 27, py - 6, 1.7, #A89CB8);
            NovaOptions_DrawHero(LinkCharacter.Link, NovaPose.Down, px, py + 6, 2.2);
            break;
        default: NovaOptions_DrawHero(global.LinkCharacterIndex, NovaFigure_Walking(), px, py + 3, 2.6); break;
    }
}

// What the four buttons do now
function NovaOptions_DrawLetters(px, py) {
    var words = SayAll("options.button_layout.does");
    for (var i = 0; i < 4; i++) {
        var place = NovaPad_Place(gp_face1 + i);
        var button_x = px + NovaPad_PlaceX(place) * 32;
        var button_y = py - 5 + NovaPad_PlaceY(place) * 27;
        NovaUI_Glyph({__type: "gamepad button", __value: gp_face1 + i}, button_x - 13, button_y, 26);
        NovaUI_Text(button_x, button_y + 11, words[i], 0.85, NovaCream, 0.5);
    }
}

function NovaOptions_DrawForward(px, py, value) {
    draw_set_color(value ? NovaGold : #50465E);
    draw_set_alpha(global.NovaUI.alpha);
    draw_triangle(px - 6, py - 10, px - 6, py + 10, px + 7, py, false);
    draw_set_alpha(1);
    draw_set_color(c_white);
}
