// The panels at the sides of the HD-2D picture: what the hero wears and has found on the left, the small map and the floors on the right.
// Where they fit beside the picture they stand there, everywhere else the status button lets them come in over it. They show what the
// panels of the flat picture show (oHUD's own drawing). Each is a surface that is drawn again when something on it changes.
// Functions of oRender, which has them in `Sides`.

#macro NovaSidesWidth 58
#macro NovaSidesHeight 187
#macro NovaSidesMargin 7   // around them, for their shade
#macro NovaSidesMapX 5
#macro NovaSidesMapSize 48

function NovaSides_New() {
    return {motion: NovaUI_NewMotion(), left: -1, right: -1, seen: "", things: [], news: [], map: -1, light: -1, look: 0};
}

function NovaSides_Free() {
    if (surface_exists(Sides.left)) surface_free(Sides.left);
    if (surface_exists(Sides.right)) surface_free(Sides.right);
    if (surface_exists(Sides.map)) surface_free(Sides.map);
    if (surface_exists(Sides.light)) surface_free(Sides.light);
}

// The picture throws a little light on the black beside it, or above and below it. What it throws follows slowly, so that rain and
// sparks at the edge don't flicker there
function NovaSides_Light(layout) {
    var beside = layout.world_left;
    var above = layout.world_top;
    var upright = beside >= above;
    if (max(beside, above) < 8) return;
    var sides = Sides;
    var width = upright ? 4 : 16;
    var height = upright ? 14 : 4;
    if (surface_exists(sides.light) && surface_get_width(sides.light) != width) surface_free(sides.light);
    var part = surface_exists(sides.light) ? 0.1 : 1;
    if (!surface_exists(sides.light)) sides.light = surface_create(width, height);
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    surface_set_target(sides.light);
    if (part == 1) draw_clear_alpha(c_black, 1);
    gpu_set_colorwriteenable(true, true, true, false); // it stays opaque
    // Every picture looks at other places, so that all of them count in the end
    sides.look = (sides.look + 5) mod 8;
    var along = sides.look * 8 - 28;
    var across = (sides.look * 3 mod 8) * 8;
    if (upright) {
        draw_surface_part_ext(NovaFrame, across, 0, 64, 896, 0, along / 64, 2 / 64, 14 / 896, c_white, part);
        draw_surface_part_ext(NovaFrame, 960 - across, 0, 64, 896, 2, along / 64, 2 / 64, 14 / 896, c_white, part);
    } else {
        draw_surface_part_ext(NovaFrame, 0, across, 1024, 64, along / 64, 0, 16 / 1024, 2 / 64, c_white, part);
        draw_surface_part_ext(NovaFrame, 0, 832 - across, 1024, 64, along / 64, 2, 16 / 1024, 2 / 64, c_white, part);
    }
    gpu_set_colorwriteenable(true, true, true, true);
    surface_reset_target();

    var right = layout.world_left + layout.world_width;
    var bottom = layout.world_top + layout.world_height;
    var full_w = layout.screen_width;
    var full_h = layout.screen_height;
    var grey = #7C7C7C;
    if (upright) {
        draw_surface_part_ext(sides.light, 0.5, 0.5, 1, 13, 0, 0, beside, full_h / 13, grey, 1);
        draw_surface_part_ext(sides.light, 2.5, 0.5, 1, 13, right, 0, full_w - right, full_h / 13, grey, 1);
    } else {
        draw_surface_part_ext(sides.light, 0.5, 0.5, 15, 1, 0, 0, full_w / 15, above, grey, 1);
        draw_surface_part_ext(sides.light, 0.5, 2.5, 15, 1, 0, bottom, full_w / 15, full_h - bottom, grey, 1);
    }
    // Away from the picture it gets dark
    NovaUI_Begin(0, 0, 1);
    var reach = max(beside, above) * 1.25;
    if (upright) {
        NovaUI_Shade(-reach, -reach, reach, full_h + 2 * reach, reach, 1, c_black);
        NovaUI_Shade(full_w, -reach, reach, full_h + 2 * reach, reach, 1, c_black);
    } else {
        NovaUI_Shade(-reach, -reach, full_w + 2 * reach, reach, reach, 1, c_black);
        NovaUI_Shade(-reach, full_h, full_w + 2 * reach, reach, reach, 1, c_black);
    }
    NovaUI_End();
    gpu_set_texfilter(filter);
}

// Whether they fit beside the picture. NovaHUDLayout asks this before it is a layout
function NovaSides_Fit(world) {
    var scale = NovaStatus_Scale({world_x: world.w / 256, world_y: world.h / 224});
    return world.x >= (NovaSidesWidth + 6) * scale;
}

function NovaSides_Draw(layout, there) {
    var sides = Sides;
    var part = NovaUI_Move(sides.motion, there && instance_exists(oHUD), 10);
    if (part <= 0 || !instance_exists(oHUD)) {
        array_resize(sides.things, 0);
        return;
    }
    var scale = NovaStatus_Scale(layout);
    var bar = layout.world_left / scale;
    var width = layout.screen_width / scale;
    var height = layout.screen_height / scale;
    var x = 0;
    var y = (height - NovaSidesHeight) / 2;
    if (layout.docked) x = max(bar - NovaSidesWidth - 12, (bar - NovaSidesWidth) / 2);
    else {
        // Below the magic and the hearts
        var top = layout.world_top / scale + 58;
        var fits = min(1, (height - layout.world_top / scale - 4 - top) / NovaSidesHeight);
        scale *= fits;
        width /= fits;
        height /= fits;
        x = max(5, bar / fits - NovaSidesWidth + 34) - 24 * (1 - part);
        y = max(top / fits, (height - NovaSidesHeight) / 2);
    }

    var seen = NovaSides_Seen(scale);
    if (seen != sides.seen || !surface_exists(sides.left) || !surface_exists(sides.right)) {
        sides.seen = seen;
        NovaSides_MakeMap(scale);
        sides.left = NovaSides_Paint(sides.left, scale, NovaSides_PaintThings);
        sides.right = NovaSides_Paint(sides.right, scale, NovaSides_PaintWay);
    }
    NovaUI_Begin(0, 0, scale);
    var alpha = part * oHUD.MainAlpha;
    NovaSides_Show(sides.left, x, y, alpha);
    NovaSides_Show(sides.right, width - x - NovaSidesWidth, y, alpha);
    global.NovaUI.alpha = alpha;
    NovaSides_News(sides, x, y);
    NovaSides_Hero(width - x - NovaSidesWidth, y);
    NovaUI_End();
}

// The surfaces have their colours multiplied by their opacity already
function NovaSides_Paint(surface, scale, paint) {
    var margin = ceil(NovaSidesMargin * scale);
    var width = ceil(NovaSidesWidth * scale) + 2 * margin;
    var height = ceil(NovaSidesHeight * scale) + 2 * margin;
    if (surface_exists(surface) && (surface_get_width(surface) != width || surface_get_height(surface) != height)) surface_free(surface);
    if (!surface_exists(surface)) surface = surface_create(width, height);
    surface_set_target(surface);
    draw_clear_alpha(c_black, 0);
    gpu_set_blendmode_ext_sepalpha(bm_src_alpha, bm_inv_src_alpha, bm_one, bm_inv_src_alpha);
    NovaUI_Begin(margin, margin, scale);
    paint();
    NovaUI_End();
    gpu_set_blendmode(bm_normal);
    surface_reset_target();
    return surface;
}

function NovaSides_Show(surface, x, y, alpha) {
    var ui = global.NovaUI;
    var margin = ceil(NovaSidesMargin * ui.scale) / ui.scale;
    var light = 255 * alpha;
    gpu_set_blendmode_ext(bm_one, bm_inv_src_alpha);
    draw_surface_ext(surface, NovaUI_SnapX(x) - margin, NovaUI_SnapY(y) - margin, 1 / ui.scale, 1 / ui.scale, 0, make_color_rgb(light, light, light), alpha);
    gpu_set_blendmode(bm_normal);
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
    if (index < 9) return [3 + (index mod 3) * 17.5, 24 + (index div 3) * 17.5, 17];
    if (index < 17) return [5 + ((index - 9) mod 2) * 25, 84 + ((index - 9) div 2) * 17.5, 23, 16];
    return [6 + (index - 17) * 16, 163, 14];
}

// Everything that the surfaces depend on
function NovaSides_Seen(scale) {
    var level = global.Level;
    var seen = string(scale) + string(oHUD.DrawMap) + string(oHUD.DrawCompass) + string(global.MapHidden) + "," + string(oLink.AttackPoints) + "," + string(oLink.DefensePoints)
        + "," + string(level.Index) + string(global.SaveLevel) + "," + string(level.RoomsVisted) + "," + string(level.RoomCount) + "," + string(oHUD.BossesDefeated) + "," + string(global.LinkSpr_DungeonIcon) + ",";
    var things = NovaSides_Things();
    for (var i = 0; i < array_length(things); i++) seen += string(things[i][1]) + (NovaSides_Owns(things[i]) ? "+" : "-");
    return seen;
}

// ---- Left

function NovaSides_PaintThings() {
    NovaUI_Panel(0, 0, NovaSidesWidth, NovaSidesHeight);
    NovaUI_Sprite(sHUD_Icon_Attack, 0, 6, 6);
    NovaUI_Text(17, 3.6, string(oLink.AttackPoints), 1, oHUD.AttackColor);
    NovaUI_Sprite(sHUD_Icon_Defense, 0, 32, 6);
    NovaUI_Text(43.5, 3.6, string(oLink.DefensePoints), 1, oHUD.DefenseColor);
    NovaUI_Line(5, 20.5, 48, 0.55, NovaGold);
    NovaUI_Line(5, 80.5, 48, 0.55, NovaGold);
    NovaUI_Line(5, 157.5, 48, 0.55, NovaGold);
    var things = NovaSides_Things();
    for (var i = 0; i < array_length(things); i++) {
        var place = NovaSides_Place(i);
        var owned = NovaSides_Owns(things[i]);
        var tall = array_length(place) > 3 ? place[3] : place[2];
        if (i < 9) NovaUI_Glass(NovaGlass.Slot, place[0], place[1], 17, 17, owned ? 1 : 0.55);
        NovaUI_Sprite(things[i][0], things[i][1], place[0] + (place[2] - sprite_get_width(things[i][0])) / 2 + sprite_get_xoffset(things[i][0]),
            place[1] + (tall - sprite_get_height(things[i][0])) / 2 + sprite_get_yoffset(things[i][0]), 1, owned ? 1 : 0.38, c_white, owned ? 0.5 : 0, owned ? 1 : 0);
    }
}

// Something new gets the light of the cursor for a while
function NovaSides_News(sides, x, y) {
    var things = NovaSides_Things();
    var known = array_length(sides.things) == array_length(things);
    for (var i = 0; i < array_length(things); i++) {
        if (known && NovaSides_Owns(things[i]) && (things[i][0] != sides.things[i][0] || things[i][1] != sides.things[i][1])) array_push(sides.news, {index: i, time: current_time});
    }
    sides.things = things;
    for (var i = array_length(sides.news) - 1; i >= 0; i--) {
        var age = (current_time - sides.news[i].time) / 2400;
        if (age >= 1) {
            array_delete(sides.news, i, 1);
            continue;
        }
        var place = NovaSides_Place(sides.news[i].index);
        NovaUI_Cursor(undefined, x + place[0], y + place[1], place[2], array_length(place) > 3 ? place[3] : place[2], 1 - NovaUI_Ease(age * 2 - 1));
    }
}

// ---- Right

function NovaSides_PaintWay() {
    NovaUI_Panel(0, 0, NovaSidesWidth, NovaSidesHeight);
    NovaSides_PaintMap(NovaSidesMapX, 4);
    NovaUI_Line(5, 55.5, 48, 0.55, NovaGold);
    NovaSides_PaintFloors(59.5);
}

// The small map in the look of the large one (NovaMap.gml), 256x256 pixels of the game's own map with `detail` pixels for each
function NovaSides_MakeMap(scale) {
    if (surface_exists(Sides.map)) surface_free(Sides.map);
    Sides.map = -1;
    if (global.MapHidden) return;
    var detail = NovaSidesMapSize * scale > 200 ? 2 : 1;
    if (!surface_exists(global.MapSurface)) global.MapSurface = surface_create(256, 256);
    surface_set_target(global.MapSurface);
    draw_clear_alpha(c_black, 0);
    if (oHUD.DrawMap) draw_sprite(global.Level.Map_Sprite_All, 0, 0, 0);
    draw_sprite(global.Level.Map_Sprite_Explored, 0, 0, 0);
    if (oHUD.DrawCompass) {
        if (oHUD.DrawMap) draw_sprite_ext(global.Level.Map_Sprite_Doors_All, 0, 0, 0, 1, 1, 0, c_lime, 1);
        draw_sprite_ext(global.Level.Map_Sprite_Doors_Explored, 0, 0, 0, 1, 1, 0, c_red, 1);
    }
    surface_reset_target();
    Sides.map = surface_create(256 * detail, 256 * detail);
    surface_set_target(Sides.map);
    draw_clear_alpha(c_black, 0);
    NovaMap_SetShader(global.Level.Index, -1000, -1000, 1, 0.5, 1);
    draw_surface_ext(global.MapSurface, 0, 0, detail, detail, 0, c_white, 1);
    NovaMap_EndShader();
    surface_reset_target();
}

function NovaSides_PaintMap(x, y) {
    if (!surface_exists(Sides.map)) return;
    var size = NovaSidesMapSize / surface_get_width(Sides.map);
    draw_surface_ext(Sides.map, x, y, size, size, 0, c_white, 1);
}

// A thread with a diamond for each floor, down to Agahnim. The one he is on is lit
function NovaSides_PaintFloors(y) {
    var step = 8.9;
    var thread = 29;
    var here = max(global.Level.Index, 1);
    var last = y + 11 * step + step / 2;
    NovaUI_Fill(thread - 0.3, y + step / 2, 0.6, 11.5 * step, NovaGold, 0.32);
    var here_y = here >= 13 ? last + step / 2 + 9 : y + (here - 0.5) * step + (global.SaveLevel ? step / 2 : 0);
    var tall = here >= 13 ? 18 : 10;
    NovaUI_Glass(NovaGlass.Chosen, 3, here_y - tall / 2, 52, tall);
    for (var i = 1; i <= 12; i++) {
        var row = y + (i - 0.5) * step;
        var at = i == here && !global.SaveLevel;
        var size = at ? 5 : 3.6;
        NovaUI_Fill(thread - size / 2, row - size / 2, size, size, i <= here ? (at ? #FFF0B0 : NovaGold) : #7A6E8C, i < here ? 0.85 : 1, size / 2);
        NovaUI_Text(thread - 5, row - 4.9, string(i), 0.65, at ? c_white : NovaQuiet, 1, i <= here ? 1 : 0.75);
    }
    var bosses = [3, 7, 11];
    for (var i = oHUD.BossesDefeated; i < 3; i++) NovaUI_Sprite(sHUD_DungeonIcons, 0, thread + 6, y + (bosses[i] - 0.5) * step - 4);
    NovaUI_Sprite(sHUD_DungeonIcons, 1, thread + 6, y + 5.5 * step - 4);
    NovaUI_Sprite(sHUD_DungeonIcons, 2, thread + 6, y + 9.5 * step - 4);
    // Shelters between two floors
    for (var i = 3; i <= 11; i += 2) NovaUI_Sprite(sHUD_DungeonIcons, 3, thread + 16, y + i * step - 4);
    NovaSides_PaintAgahnim(thread - 17, last + step / 2 + 1.5);
    NovaUI_Sprite(global.LinkSpr_DungeonIcon, 0, 9.5, here_y + 7, 0.75);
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

// Where he is on the small map
function NovaSides_Hero(x, y) {
    if (global.MapHidden) return;
    var size = NovaSidesMapSize / 2048;
    var hero_x = x + NovaSidesMapX + (oLink.House_Inside ? oLink.House_OldX : oLink.x) * size;
    var hero_y = y + 4 + (oLink.House_Inside ? oLink.House_OldY : oLink.y) * size;
    var breath = 0.5 + 0.5 * sin(current_time / 260);
    NovaUI_Shade(hero_x - 0.4, hero_y - 0.4, 0.8, 0.8, 3 + breath, 0.55, #FFF0A0);
    NovaUI_Fill(hero_x - 1.2, hero_y - 1.2, 2.4, 2.4, #FFFFF0, 1, 1.2);
}
