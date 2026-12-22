global.NovaHDStale = false;

// HD-2D view: the room becomes a raised model under a tilted camera and its sprites stand upright.
// The game still draws every tile layer as before. Between the layers this takes the finished
// picture, drapes it over a height map and stands the objects on it. Nothing here changes gameplay.

function NovaHD_Init() {
    global.NovaHD = {
        on: false, frame: 0, ready: false,
        surfaces: array_create(6, -1),
        rooms: [], queue: ds_grid_create(5, 1), count: 0,
        cam_x: 0, cam_y: 0, focus: 0.6, proj: 0
    };
    var hd = global.NovaHD;
    hd.ready = shader_is_compiled(shd_NovaRelief) && shader_is_compiled(shd_NovaBlur) && shader_is_compiled(shd_NovaLens);
    if (!hd.ready) return;
    hd.u_window = shader_get_uniform(shd_NovaRelief, "Window");
    hd.u_sky = shader_get_uniform(shd_NovaRelief, "Sky");
    hd.u_step = shader_get_uniform(shd_NovaBlur, "Step");
    hd.u_focus = shader_get_uniform(shd_NovaLens, "Focus");
    hd.u_look = shader_get_uniform(shd_NovaLens, "Look");
    hd.s_soft = shader_get_sampler_index(shd_NovaLens, "Soft");
    hd.s_wide = shader_get_sampler_index(shd_NovaLens, "Wide");
    vertex_format_begin();
    vertex_format_add_position_3d();
    vertex_format_add_colour();
    vertex_format_add_texcoord();
    hd.format = vertex_format_end();
    hd.tilt_c = dcos(34);
    hd.tilt_s = dsin(34);
    hd.away = 460;
    hd.high = 34;
    hd.low = -22;
    NovaHD_Camera(1);
    hd.layers = [layer_get_id("Objs_Lower"), layer_get_id("ObjsHigher_Lower"), layer_get_id("Objs_Upper"), layer_get_id("ObjsHigher_Upper"), layer_get_id("ObjsHighest")];
    hd.depths = [1600, 1500, 600, 400, 100];
    // 1: sorted by the game, 2: drawn by its layer, 3: spread over the floor, 4: painted on the room, 5: covers the picture
    hd.kinds = [];
    hd.plain = [];
    var sorted = [oLink, oEnemy, oSword, oItem, oBomb, oShopKeeper, oHeartGuy, oArcades, oNPC, oEffects, oZora];
    for (var i = 0; object_exists(i); i++) {
        hd.kinds[i] = 2;
        hd.plain[i] = false;
        for (var k = 0; k < array_length(sorted); k++) if (i == sorted[k] || object_is_ancestor(i, sorted[k])) hd.kinds[i] = 1;
    }
    var plain = NOVA_PLAIN_OBJECTS;
    for (var i = 0; i < array_length(plain); i++) hd.plain[plain[i]] = true;
    hd.kinds[oRainDrop] = 3;
    hd.kinds[oRainSplash] = 3;
    hd.kinds[oLeaf_Outside] = 3;
    hd.kinds[oCrystalEnd] = 3;
    hd.kinds[oChessBoard] = 5;
    var flat = [oHookshot, oEnemy_Pikit_Tongue, oPushBlock, oWallLight, oMovingFloor, oWarp, oFloorSwitch, oStoreSign, oCurtain, oBoss_Lanmola_Dirt1, oBoss_Lanmola_Dirt2, oDelavantDirt];
    for (var i = 0; i < array_length(flat); i++) hd.kinds[flat[i]] = 4;
    hd.kinds[oDepthDrawObjs] = 0;
    // These throw a shadow on the floor. Lights, projectiles and effects do not.
    var bodies = [oLink, oEnemy, oNPC, oShopKeeper, oHeartGuy, oDeadHungryGuy, oPickupObj, oItem, oArcades, oSign, oTorch, oGemRock, oPrisoner, oFairy_Queen, oTreasureLarge, oSaveTent, oPopMachine];
    hd.casts = [];
    for (var i = 0; object_exists(i); i++) {
        hd.casts[i] = false;
        for (var k = 0; k < array_length(bodies); k++) if (i == bodies[k] || object_is_ancestor(i, bodies[k])) hd.casts[i] = true;
    }
}

// Tilted from the south. The floor meets the bottom edge of the picture. The top edge meets the raised
// rim at the end of a room and the floor where the room goes on.
function NovaHD_Camera(rim) {
    var hd = global.NovaHD;
    var high = hd.high * rim;
    var top = -112 * hd.tilt_c - high * hd.tilt_s;
    var bottom = 112 * hd.tilt_c;
    var far = hd.away + 112 * hd.tilt_s - high * hd.tilt_c;
    var near = hd.away - 112 * hd.tilt_s;
    hd.rim = rim;
    hd.fy = (far + near) / (bottom - top);
    hd.shift = top + far / hd.fy;
    hd.fx = lerp(far, near, 0.3) / 128;
    // Sprites keep their proportions wherever they stand.
    hd.upright = hd.fx * 128 / (hd.fy * 112);
}

function NovaHD_Forget() {
    while (array_length(global.NovaHD.rooms) > 0) NovaHD_Drop(0);
}

function NovaHD_Free() {
    var hd = global.NovaHD;
    for (var i = 0; i < 6; i++) if (surface_exists(hd.surfaces[i])) surface_free(hd.surfaces[i]);
    NovaHD_Forget();
    ds_grid_destroy(hd.queue);
    if (hd.ready) vertex_format_delete(hd.format);
    hd.ready = false;
}

// Effects placed by a raw depth sit between the layers and would be painted on the floor. They join the
// object layer beside them, still in front of or behind everything there. A chest's item and the Fairy
// Queen come from above all layers.
function NovaHD_Adopt() {
    var hd = global.NovaHD;
    with (all) {
        var level = -1;
        var place = depth;
        if (place % 100 != 0) {
            for (var i = 0; i < 5; i++) if (abs(hd.depths[i] - place) <= 30) level = i;
        } else if (place == 0 && (hd.kinds[object_index] == 1 || object_index == oFairy_Queen)) level = 4;
        if (level == -1) continue;
        nova_depth = place;
        nova_lift = hd.depths[level] - place;
        nova_layer = hd.layers[level];
        layer = nova_layer;
    }
}

function NovaHD_Release() {
    with (all) if (variable_instance_exists(id, "nova_lift") && layer == nova_layer) depth = nova_depth;
}

// Runs before the frame is drawn. The five object layers are drawn by the passes below instead.
function NovaHD_Begin() {
    var hd = global.NovaHD;
    var on = hd.ready && global.NovaHDView && !global.ArcadeVP_Show && instance_exists(oCamera) && global.CurrentRoomIndex != -1;
    if (on != hd.on) {
        for (var i = 0; i < 5; i++) layer_set_visible(hd.layers[i], !on);
        hd.on = on;
        if (!on) {
            NovaHD_Forget();
            NovaHD_Release();
        }
    }
    hd.frame++;
    if (!on) return;
    NovaHD_Adopt();
    with (oSoldierWeapon_Mace) event_perform(ev_draw, ev_draw_pre);
}

// 0 is the scene, 1 and 2 blur it at a quarter of its size, 3 and 4 at an eighth. 5 holds the shadows.
function NovaHD_Surface(slot) {
    var hd = global.NovaHD;
    if (!surface_exists(hd.surfaces[slot])) {
        var part = slot == 0 ? 1 : (slot == 5 ? 2 : (slot < 3 ? 4 : 8));
        hd.surfaces[slot] = surface_create(1024 / part, 896 / part);
    }
    return hd.surfaces[slot];
}

// Distance to the nearest open floor becomes height: walls lean out from the floor to the ceiling.
function NovaHD_Heights(solid_cells, w, h) {
    var stride = w + 1;
    var z = array_create(stride * (h + 1), 3);
    for (var ty = 0; ty < h; ty++) {
        for (var tx = 0; tx < w; tx++) {
            if (solid_cells[ty * w + tx]) continue;
            var v = ty * stride + tx;
            z[v] = 0; z[v + 1] = 0; z[v + stride] = 0; z[v + stride + 1] = 0;
        }
    }
    for (var step = 0; step < 2; step++) {
        for (var ty = 0; ty <= h; ty++) {
            for (var tx = 0; tx <= w; tx++) {
                var v = ty * stride + tx;
                if (z[v] == 3 && NovaHD_Near(z, tx, ty, w, h, step)) z[v] = step + 1;
            }
        }
    }
    // Narrow pieces would only grow a small bump.
    for (var ty = 0; ty <= h; ty++) {
        for (var tx = 0; tx <= w; tx++) {
            var v = ty * stride + tx;
            if (z[v] == 1 && !NovaHD_Near(z, tx, ty, w, h, 2) && !NovaHD_Near(z, tx, ty, w, h, 3)) z[v] = 0;
        }
    }
    for (var v = 0; v < array_length(z); v++) z[v] /= 3;
    return z;
}

function NovaHD_Near(z, tx, ty, w, h, value) {
    var v = ty * (w + 1) + tx;
    var up = ty > 0 ? v - w - 1 : v;
    var down = ty < h ? v + w + 1 : v;
    var left = tx > 0 ? -1 : 0;
    var right = tx < w ? 1 : 0;
    return z[v + left] == value || z[v + right] == value || z[up] == value || z[down] == value
        || z[up + left] == value || z[up + right] == value || z[down + left] == value || z[down + right] == value;
}

// The lower floor rises to the upper one below every edge and along the stairs, so no gap opens between them.
function NovaHD_Depths(model, place, under, cover) {
    var hd = global.NovaHD;
    var w = model.w;
    var h = model.h;
    var stride = w + 1;
    var z = NovaHD_Heights(under, w, h);
    for (var ty = 0; ty < h; ty++) {
        for (var tx = 0; tx < w; tx++) {
            if (!cover[ty * w + tx]) continue;
            var v = ty * stride + tx;
            z[v] = 1; z[v + 1] = 1; z[v + stride] = 1; z[v + stride + 1] = 1;
        }
    }
    model.stairs = [];
    if (variable_struct_exists(place.Template, "Stairs")) {
        for (var i = 0; i < array_length(place.Template.Stairs); i++) {
            var stairs = place.Template.Stairs[i];
            var left = (place.x + stairs.x - model.x) div 8;
            var top = (place.y + stairs.y - model.y) div 8;
            var steps = stairs.height div 8;
            for (var ty = 0; ty <= steps; ty++) {
                var rise = stairs.gid == 8 ? 1 - ty / steps : ty / steps;
                for (var tx = 0; tx <= 4; tx++) z[(top + ty) * stride + left + tx] = rise;
            }
            array_push(model.stairs, {x: place.x + stairs.x, y: place.y + stairs.y, right: place.x + stairs.x + 32, bottom: place.y + stairs.y + stairs.height});
        }
    }
    for (var v = 0; v < array_length(z); v++) z[v] = hd.low * (1 - z[v]);
    return z;
}

// The camera looks over the walls south of a floor from behind. They stay low so that their doors,
// cracks and lights remain visible, and the walls beside them slope down to meet them.
function NovaHD_Cutaway(z, walls, w, h) {
    var stride = w + 1;
    var part = array_create(array_length(z), 1);
    for (var tx = 0; tx < w; tx++) {
        var behind = 0;
        for (var ty = 1; ty < h; ty++) {
            if (!walls[ty * w + tx]) behind = 4;
            else if (behind > 0) {
                behind--;
                var v = ty * stride + tx;
                part[v] = 0.35; part[v + 1] = 0.35;
            }
        }
    }
    // Two sweeps spread a gentle slope away from the low walls.
    for (var ty = 0; ty <= h; ty++) {
        for (var tx = 0; tx <= w; tx++) {
            var v = ty * stride + tx;
            var near = part[v];
            if (tx > 0) near = min(near, part[v - 1] + 0.13);
            if (ty > 0) near = min(near, part[v - stride] + 0.13);
            part[v] = near;
        }
    }
    for (var ty = h; ty >= 0; ty--) {
        for (var tx = w; tx >= 0; tx--) {
            var v = ty * stride + tx;
            var near = part[v];
            if (tx < w) near = min(near, part[v + 1] + 0.13);
            if (ty < h) near = min(near, part[v + stride] + 0.13);
            part[v] = near;
            z[v] *= near;
        }
    }
    return z;
}

function NovaHD_Scale(z, high) {
    for (var v = 0; v < array_length(z); v++) z[v] *= high;
    return z;
}

// Trees have no straight edges: round their slopes off.
function NovaHD_Smooth(z, w, h) {
    var stride = w + 1;
    for (var turn = 0; turn < 2; turn++) {
        var soft = array_create(array_length(z), 0);
        for (var ty = 0; ty <= h; ty++) {
            for (var tx = 0; tx <= w; tx++) {
                var v = ty * stride + tx;
                var left = tx > 0 ? -1 : 0;
                var right = tx < w ? 1 : 0;
                var up = ty > 0 ? -stride : 0;
                var down = ty < h ? stride : 0;
                soft[v] = (z[v] * 4 + (z[v + left] + z[v + right] + z[v + up] + z[v + down]) * 2
                    + z[v + left + up] + z[v + right + up] + z[v + left + down] + z[v + right + down]) / 16;
            }
        }
        z = soft;
    }
    return z;
}

function NovaHD_Plain(z, tone, v, stride) {
    var a = z[v];
    return a == z[v + 1] && a == z[v + stride] && a == z[v + stride + 1]
        && tone[v] == 255 && tone[v + 1] == 255 && tone[v + stride] == 255 && tone[v + stride + 1] == 255;
}

function NovaHD_Quad(buffer, model, z, tone, x0, x1, ty, stride) {
    var corners = [[x0, ty], [x1, ty], [x0, ty + 1], [x0, ty + 1], [x1, ty], [x1, ty + 1]];
    for (var i = 0; i < 6; i++) {
        var cx = corners[i][0];
        var cy = corners[i][1];
        var v = cy * stride + cx;
        vertex_position_3d(buffer, model.x + cx * 8, model.y + cy * 8, z[v]);
        vertex_colour(buffer, make_colour_rgb(tone[v], tone[v], tone[v]), 1);
        vertex_texcoord(buffer, 0, 0);
    }
}

function NovaHD_Mesh(model, pass, z, only) {
    var hd = global.NovaHD;
    var w = model.w;
    var h = model.h;
    var stride = w + 1;
    // Soft shade from the slope: faces turned to the camera are lit, those turned away are dark.
    var tone = array_create(array_length(z), 255);
    for (var ty = 0; ty <= h; ty++) {
        for (var tx = 0; tx <= w; tx++) {
            var v = ty * stride + tx;
            var up = z[max(0, ty - 1) * stride + tx];
            var down = z[min(h, ty + 1) * stride + tx];
            var left = z[ty * stride + max(0, tx - 1)];
            var right = z[ty * stride + min(w, tx + 1)];
            var away = clamp((down - up) / hd.high, -1, 1);
            var side = clamp(abs(right - left) / hd.high, 0, 1);
            var dark = max(0, away) * 0.42 + side * 0.16;
            if (z[v] <= min(up, down, left, right) && max(up, down, left, right) > z[v] + 4) dark += 0.16;
            tone[v] = round(255 * clamp(1 - dark, 0.35, 1));
        }
    }
    for (var row = 0; row < h; row += 16) {
        var buffer = vertex_create_buffer();
        var used = false;
        vertex_begin(buffer, hd.format);
        for (var ty = row; ty < min(h, row + 16); ty++) {
            for (var tx = 0; tx < w; tx++) {
                if (!only[ty * w + tx]) continue;
                var v = ty * stride + tx;
                var end_x = tx + 1;
                // Join plain floor into long strips.
                if (NovaHD_Plain(z, tone, v, stride)) {
                    while (end_x < w && only[ty * w + end_x] && NovaHD_Plain(z, tone, ty * stride + end_x, stride)) end_x++;
                }
                NovaHD_Quad(buffer, model, z, tone, tx, end_x, ty, stride);
                used = true;
                tx = end_x - 1;
            }
        }
        vertex_end(buffer);
        if (used) {
            vertex_freeze(buffer);
            array_push(model.parts, {pass: pass, buffer: buffer, top: model.y + row * 8, bottom: model.y + min(h, row + 16) * 8});
        } else vertex_delete_buffer(buffer);
    }
}

// The wall layers also hold tables, statues, stairs and rails. Those are drawn with their own depth
// and stay flat. Outside the castle everything on the wall layer is a tree or a wall.
function NovaHD_IsWall(tile) {
    if (tile <= 0) return false;
    if (global.Level.Index == 0) return true;
    var column = tile_get_index(tile) mod 156;
    var row = tile_get_index(tile) div 156;
    if (row < 4) return false;
    if (row < 76) return column < 34;
    return column >= 101 || (row >= 94 && column >= 84);
}

// Reads which tiles of a room are walls, roofs and floors. The sum changes with any of them.
function NovaHD_Read(index) {
    var place = global.Level.Rooms[index];
    // The model reaches past the room so that a raised rim never shows a gap behind it.
    var rim = 5;
    var w = place.TileW + rim * 2;
    var h = place.TileH + rim * 2;
    var cells = {w: w, h: h, rim: rim, sum: 0, deep: false, indoors: false, sky: global.Level.Index != 0,
        walls: array_create(w * h, false), above: array_create(w * h, false), under: array_create(w * h, false),
        cover: array_create(w * h, false), inner: array_create(w * h, false)};
    var walls = cells.walls;
    var above = cells.above;
    var under = cells.under;
    var cover = cells.cover;
    var inner = cells.inner;
    var sum = 0;
    for (var ty = 0; ty < h; ty++) {
        for (var tx = 0; tx < w; tx++) {
            var c = ty * w + tx;
            var rx = clamp(tx - rim, 0, place.TileW - 1);
            var ry = clamp(ty - rim, 0, place.TileH - 1);
            var gx = place.TileX + rx;
            var gy = place.TileY + ry;
            var roof = tilemap_get(global.TMID_Tiles_Ceiling, gx, gy) > 0;
            var upper = tilemap_get(global.TMID_Walls_Upper, gx, gy);
            walls[c] = roof || NovaHD_IsWall(upper);
            above[c] = roof || tilemap_get(global.TMID_Tiles_Highest, gx, gy) > 0 || tilemap_get(global.TMID_Tiles_Higher, gx, gy) > 0;
            cover[c] = roof || upper > 0 || tilemap_get(global.TMID_Floor_Upper, gx, gy) > 0;
            under[c] = walls[c] || NovaHD_IsWall(tilemap_get(global.TMID_Walls_Lower, gx, gy));
            inner[c] = rx == tx - rim && ry == ty - rim;
            if (roof) cells.indoors = true;
            if (ty == rim && walls[c]) cells.sky = false;
            if (!cover[c]) cells.deep = true;
            sum = (sum * 17 + walls[c] + above[c] * 2 + cover[c] * 4 + under[c] * 8) mod 1000003;
        }
    }
    cells.sum = sum;
    return cells;
}

// A doorway is painted on the wall around it, so it rises with that wall.
function NovaHD_Doorways(cells) {
    var w = cells.w;
    var h = cells.h;
    var walls = cells.walls;
    var band = cells.rim + 5;
    var gaps = [];
    for (var ty = 0; ty < h; ty++) {
        for (var tx = 0; tx < w; tx++) {
            var c = ty * w + tx;
            if (walls[c]) continue;
            var beside = tx < band || tx >= w - band;
            var ends = ty < band || ty >= h - band;
            var closed = false;
            if (ends) {
                var a = 0;
                var b = 0;
                while (a < 7 && tx - a > 0 && !walls[c - a]) a++;
                while (b < 7 && tx + b < w - 1 && !walls[c + b]) b++;
                closed = a + b <= 7;
            }
            if (beside && !closed) {
                var a = 0;
                var b = 0;
                while (a < 7 && ty - a > 0 && !walls[c - a * w]) a++;
                while (b < 7 && ty + b < h - 1 && !walls[c + b * w]) b++;
                closed = a + b <= 7;
            }
            if (closed) array_push(gaps, c);
        }
    }
    for (var i = 0; i < array_length(gaps); i++) walls[gaps[i]] = true;
}

function NovaHD_Build(index) {
    var hd = global.NovaHD;
    var place = global.Level.Rooms[index];
    var cells = NovaHD_Read(index);
    var w = cells.w;
    var h = cells.h;
    if (cells.indoors) NovaHD_Doorways(cells);
    var outer = array_create(w * h, false);
    var tops = array_create(w * h, false);
    var over = array_create(w * h, false);
    var band = cells.rim + 5;
    for (var ty = 0; ty < h; ty++) {
        for (var tx = 0; tx < w; tx++) {
            var c = ty * w + tx;
            // Beyond a roof under the open sky there is nothing to show.
            outer[c] = !cells.inner[c] && (cells.walls[c] || cells.cover[c]);
            tops[c] = cells.walls[c] || cells.above[c];
            // Door frames and curtains can appear above any part of the outer wall.
            over[c] = cells.inner[c] && (cells.above[c] || (cells.indoors && cells.walls[c] && (tx < band || ty < band || tx >= w - band || ty >= h - band)));
        }
    }
    var model = {index: index, level: global.Level.Index, sum: cells.sum, x: place.x - cells.rim * 8, y: place.y - cells.rim * 8,
        left: place.x, top: place.y, right: place.x + place.TileW * 8, bottom: place.y + place.TileH * 8,
        w: w, h: h, indoors: cells.indoors, sky: cells.sky, parts: [], heights: 0, depths: 0, stairs: []};
    var high = cells.indoors ? hd.high : 20;
    model.heights = NovaHD_Scale(NovaHD_Heights(cells.walls, w, h), high);
    if (cells.indoors) model.heights = NovaHD_Cutaway(model.heights, cells.walls, w, h);
    var roofs = model.heights;
    if (!cells.indoors) {
        // Treetops reach over the ground beside their trunks.
        model.heights = NovaHD_Smooth(model.heights, w, h);
        roofs = NovaHD_Smooth(NovaHD_Scale(NovaHD_Heights(tops, w, h), high), w, h);
    }
    if (cells.deep) {
        model.depths = NovaHD_Depths(model, place, cells.under, cells.cover);
        NovaHD_Mesh(model, 0, model.depths, cells.inner);
    }
    NovaHD_Mesh(model, -1, model.heights, outer);
    NovaHD_Mesh(model, 1, model.heights, cells.inner);
    NovaHD_Mesh(model, 2, roofs, over);
    return model;
}

// Called for every tile change. A curtain redraws its rail each frame, which changes nothing here.
function NovaHD_Touch(map) {
    if (event_type != ev_draw) global.NovaHDStale = true;
}

function NovaHD_Room(index) {
    var hd = global.NovaHD;
    for (var i = 0; i < array_length(hd.rooms); i++) if (hd.rooms[i].index == index && hd.rooms[i].level == global.Level.Index) return hd.rooms[i];
    var model = NovaHD_Build(index);
    for (var i = array_length(hd.rooms) - 1; i >= 0; i--) {
        // Keep the current room and the one being entered.
        if (hd.rooms[i].level == global.Level.Index && (hd.rooms[i].index == global.CurrentRoomIndex || hd.rooms[i].index == global.TransitionRoomIndex)) continue;
        NovaHD_Drop(i);
    }
    array_push(hd.rooms, model);
    return model;
}

function NovaHD_Drop(slot) {
    var hd = global.NovaHD;
    var parts = hd.rooms[slot].parts;
    for (var k = 0; k < array_length(parts); k++) vertex_delete_buffer(parts[k].buffer);
    array_delete(hd.rooms, slot, 1);
}

// Tiles changed since the last frame: rebuild only the rooms whose shape is different.
function NovaHD_Check() {
    var hd = global.NovaHD;
    if (!global.NovaHDStale) return;
    global.NovaHDStale = false;
    for (var i = array_length(hd.rooms) - 1; i >= 0; i--) {
        var model = hd.rooms[i];
        if (model.level != global.Level.Index || model.index >= array_length(global.Level.Rooms) || NovaHD_Read(model.index).sum != model.sum) NovaHD_Drop(i);
    }
}

function NovaHD_Height(px, py, deep = false) {
    var hd = global.NovaHD;
    for (var i = 0; i < array_length(hd.rooms); i++) {
        var m = hd.rooms[i];
        if (px < m.left || py < m.top || px >= m.right || py >= m.bottom) continue;
        for (var k = 0; k < array_length(m.stairs); k++) {
            var s = m.stairs[k];
            if (px >= s.x && px < s.right && py >= s.y && py < s.bottom) deep = true;
        }
        if (deep && !is_array(m.depths)) return hd.low;
        var z = deep ? m.depths : m.heights;
        var fx = (px - m.x) / 8;
        var fy = (py - m.y) / 8;
        var tx = floor(fx);
        var ty = floor(fy);
        var v = ty * (m.w + 1) + tx;
        fx -= tx;
        fy -= ty;
        return lerp(lerp(z[v], z[v + 1], fx), lerp(z[v + m.w + 1], z[v + m.w + 2], fx), fy);
    }
    return deep ? hd.low : 0;
}

// Screen position in game pixels of a room point at a height, for effects centred on the player.
function NovaHD_Point(px, py, pz = 0) {
    var hd = global.NovaHD;
    if (!hd.on) return [px - oCamera.X, py - oCamera.Y];
    var dy = py - oCamera.Y - 112;
    var far = hd.away - dy * hd.tilt_s - pz * hd.tilt_c;
    return [128 + (px - oCamera.X - 128) * hd.fx * 128 / far, 112 + (dy * hd.tilt_c - pz * hd.tilt_s - hd.shift) * hd.fy * 112 / far];
}

// Moves the player's flat picture in a screen effect to where the tilted camera shows it.
function NovaHD_Follow(px, py) {
    var hd = global.NovaHD;
    if (!hd.on) return matrix_build_identity();
    var rise = NovaHD_Height(px, py);
    var spot = NovaHD_Point(px, py, rise);
    var size = hd.fx * 128 / (hd.away - (py - oCamera.Y - 112) * hd.tilt_s - rise * hd.tilt_c);
    return [size, 0, 0, 0, 0, size, 0, 0, 0, 0, 1, 0,
        (spot[0] - (px - oCamera.X) * size) * 4, (spot[1] - (py - oCamera.Y) * size) * 4, 0, 1];
}

// The same for something the game draws over the finished picture, in room coordinates.
function NovaHD_Shift(px, py) {
    var hd = global.NovaHD;
    if (!hd.on) return;
    var m = NovaHD_Follow(px, py);
    var size = m[0];
    m[12] = m[12] / 4 + oCamera.X * (1 - size);
    m[13] = m[13] / 4 + oCamera.Y * (1 - size);
    matrix_set(matrix_world, m);
}

function NovaHD_Unshift() {
    if (global.NovaHD.on) matrix_set(matrix_world, matrix_build_identity());
}

// Where the player's shifted picture shows a point beside the player.
function NovaHD_Beside(px, py) {
    if (!global.NovaHD.on) return [px, py];
    var m = NovaHD_Follow(oLink.x, oLink.y);
    return [oCamera.X + (px - oCamera.X) * m[0] + m[12] / 4, oCamera.Y + (py - oCamera.Y) * m[0] + m[13] / 4];
}

function NovaHD_Ground(pz) {
    var hd = global.NovaHD;
    var cy = hd.cam_y + 112;
    return [1, 0, 0, 0, 0, hd.tilt_c, -hd.tilt_s, 0, 0, -hd.tilt_s, -hd.tilt_c, 0,
        -(hd.cam_x + 128), -cy * hd.tilt_c - hd.shift - pz * hd.tilt_s, hd.away + cy * hd.tilt_s - pz * hd.tilt_c, 1];
}

function NovaHD_Stand(foot, pz) {
    var hd = global.NovaHD;
    var dy = foot - hd.cam_y - 112;
    return [1, 0, 0, 0, 0, hd.upright, 0, 0, 0, 0, 0, 0,
        -(hd.cam_x + 128), dy * hd.tilt_c - pz * hd.tilt_s - hd.shift - foot * hd.upright, hd.away - dy * hd.tilt_s - pz * hd.tilt_c, 1];
}

// The flat view through the same lens, for menus and flashes that cover the picture.
function NovaHD_Flat() {
    var hd = global.NovaHD;
    return [1, 0, 0, 0, 0, hd.upright, 0, 0, 0, 0, 0, 0,
        -(hd.cam_x + 128), -(hd.cam_y + 112) * hd.upright, hd.fx * 128, 1];
}

function NovaHD_Drape(pass) {
    var hd = global.NovaHD;
    matrix_set(matrix_view, NovaHD_Ground(0));
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    gpu_set_blendmode_ext(bm_one, bm_inv_src_alpha);
    shader_set(shd_NovaRelief);
    shader_set_uniform_f(hd.u_window, hd.cam_x, hd.cam_y, 4 / 1600, 4 / 900);
    var picture = surface_get_texture(application_surface);
    // The rims come first: during a room change each lies under the other room.
    for (var layer_pass = pass == 1 ? -1 : pass; layer_pass <= pass; layer_pass += 2) {
        for (var i = 0; i < array_length(hd.rooms); i++) {
            var parts = hd.rooms[i].parts;
            shader_set_uniform_f(hd.u_sky, hd.rooms[i].sky ? 1 : 0);
            for (var k = 0; k < array_length(parts); k++) {
                if (parts[k].pass != layer_pass || parts[k].bottom < hd.cam_y - 40 || parts[k].top > hd.cam_y + 264) continue;
                vertex_submit(parts[k].buffer, pr_trianglelist, picture);
            }
        }
    }
    shader_reset();
    gpu_set_blendmode(bm_normal);
    gpu_set_texfilter(filter);
}

function NovaHD_Collect() {
    var hd = global.NovaHD;
    var rows = 0;
    var grid = hd.queue;
    // The game stops drawing what it sorts while the player dies.
    var alive = !instance_exists(oLink) || oLink.State != 4;
    ds_grid_resize(grid, 5, max(1, instance_number(all)));
    with (all) {
        var kind = hd.kinds[object_index];
        if (kind == 0 || (!visible && (kind != 1 || !alive || hd.plain[object_index]))) continue;
        var level = -1;
        if (layer == hd.layers[2]) level = 2;
        else if (layer == hd.layers[3]) level = 3;
        else if (layer == hd.layers[4]) level = 4;
        else if (layer == hd.layers[0]) level = 0;
        else if (layer == hd.layers[1]) level = 1;
        if (level == -1) continue;
        var foot = variable_instance_exists(id, "y_base") ? y_base : y;
        var middle = x;
        var order = foot;
        var below = 0;
        if (sprite_index != -1) {
            // What the flat view leaves outside its frame stays out of this one too.
            if (y - sprite_yoffset > hd.cam_y + 226) continue;
            // Blocks and signs are placed by their top left corner, a few creatures by their centre.
            below = sprite_height - sprite_yoffset;
            if (sprite_yoffset * 2 < sprite_height) {
                foot += below;
                below = 0;
                if (kind != 1) order = foot;
            }
            if (sprite_xoffset * 4 < sprite_width) middle = x - sprite_xoffset + sprite_width / 2;
        }
        var lift = variable_instance_exists(id, "nova_lift") && layer == nova_layer ? nova_lift : 0;
        ds_grid_set(grid, 0, rows, id);
        ds_grid_set(grid, 1, rows, level * 100000 + 20000 + order + lift * 100);
        ds_grid_set(grid, 2, rows, foot);
        ds_grid_set(grid, 3, rows, middle);
        ds_grid_set(grid, 4, rows, clamp(below, 0, 12));
        rows++;
    }
    ds_grid_resize(grid, 5, max(1, rows));
    if (rows > 1) ds_grid_sort(grid, 1, true);
    hd.count = rows;
}

function NovaHD_Draw(inst) {
    var plain = global.NovaHD.plain[inst.object_index];
    with (inst) {
        if (plain) draw_self();
        else event_perform(ev_draw, ev_draw_normal);
    }
}

// Wall lights and floor pieces belong to the picture that is draped over the room.
function NovaHD_Painted(level) {
    var hd = global.NovaHD;
    var grid = hd.queue;
    for (var i = 0; i < hd.count; i++) {
        if (floor(ds_grid_get(grid, 1, i) / 100000) != level) continue;
        var inst = ds_grid_get(grid, 0, i);
        if (hd.kinds[inst.object_index] == 4) NovaHD_Draw(inst);
    }
}

// Shadows fall to the lower right. They are gathered first so that they never darken each other.
function NovaHD_Shadows(level) {
    var hd = global.NovaHD;
    var grid = hd.queue;
    var cast = false;
    for (var i = 0; i < hd.count; i++) {
        if (floor(ds_grid_get(grid, 1, i) / 100000) != level) continue;
        var inst = ds_grid_get(grid, 0, i);
        if (!instance_exists(inst) || !hd.casts[inst.object_index]) continue;
        if (!cast) {
            cast = true;
            surface_set_target(NovaHD_Surface(5));
            draw_clear_alpha(c_black, 0);
            matrix_set(matrix_projection, hd.proj);
        }
        var foot = ds_grid_get(grid, 2, i);
        // Some sprites reach below their own position. The shadow starts at their lower end.
        var end_y = foot + ds_grid_get(grid, 4, i);
        var lean = [1, 0, 0, 0, -0.55, -0.4, 0, 0, 0, 0, 1, 0, end_y * 0.55, end_y * 1.4, 0, 1];
        matrix_set(matrix_view, matrix_multiply(lean, NovaHD_Ground(NovaHD_Height(ds_grid_get(grid, 3, i), foot, level < 2))));
        NovaHD_Draw(inst);
    }
    if (cast) surface_reset_target();
    return cast;
}

function NovaHD_Objects(level) {
    var hd = global.NovaHD;
    var grid = hd.queue;
    var ground = level < 2 ? hd.low : 0;
    var rain = false;
    for (var i = 0; i < hd.count; i++) {
        if (floor(ds_grid_get(grid, 1, i) / 100000) != level) continue;
        var inst = ds_grid_get(grid, 0, i);
        if (!instance_exists(inst)) continue;
        var kind = hd.kinds[inst.object_index];
        if (kind == 4 && level < 3) continue;
        if (kind == 3) {
            if (!rain) matrix_set(matrix_view, NovaHD_Ground(ground));
            rain = true;
        } else {
            var foot = ds_grid_get(grid, 2, i);
            var rise = NovaHD_Height(ds_grid_get(grid, 3, i), foot, level < 2);
            matrix_set(matrix_view, kind == 5 ? NovaHD_Flat() : (kind == 4 ? NovaHD_Ground(rise) : NovaHD_Stand(foot, rise)));
            rain = false;
        }
        NovaHD_Draw(inst);
    }
}

// Dust drifts through indoor light, close to the camera.
function NovaHD_Dust() {
    var hd = global.NovaHD;
    var model = NovaHD_Room(global.CurrentRoomIndex);
    if (!model.indoors) return;
    gpu_set_blendmode(bm_add);
    for (var i = 0; i < 16; i++) {
        var pace = 0.05 + (i % 5) * 0.022;
        var px = (i * 61.7 + hd.frame * pace - hd.cam_x * 0.25) % 272;
        var py = (i * 37.3 - hd.frame * pace * 0.6 - hd.cam_y * 0.25) % 240;
        if (px < 0) px += 272;
        if (py < 0) py += 240;
        px += dsin(hd.frame * 0.7 + i * 47) * 5 - 8;
        var size = 0.3 + (i % 3) * 0.2;
        draw_set_alpha(0.2 + 0.14 * dsin(hd.frame * 1.3 + i * 80));
        draw_set_colour(#FFE8B0);
        draw_rectangle(hd.cam_x + px - size, hd.cam_y + py - 8 - size, hd.cam_x + px + size, hd.cam_y + py - 8 + size, false);
    }
    draw_set_alpha(1);
    draw_set_colour(c_white);
    gpu_set_blendmode(bm_normal);
}

// Focus stays on the player. The far and near ends of the room fall out of focus and glow softly.
function NovaHD_Lens() {
    var hd = global.NovaHD;
    var filter = gpu_get_texfilter();
    gpu_set_texfilter(true);
    gpu_set_blendenable(false);
    shader_set(shd_NovaBlur);
    for (var i = 1; i < 5; i++) {
        var target = NovaHD_Surface(i);
        var w = surface_get_width(target);
        var h = surface_get_height(target);
        surface_set_target(target);
        shader_set_uniform_f(hd.u_step, i % 2 == 1 ? 1.2 / w : 0, i % 2 == 0 ? 1.2 / h : 0);
        draw_surface_stretched(hd.surfaces[i - 1], 0, 0, w, h);
        surface_reset_target();
    }
    shader_set(shd_NovaLens);
    if (instance_exists(oLink)) {
        var spot = NovaHD_Point(oLink.x, oLink.y - 8);
        hd.focus = lerp(hd.focus, clamp(spot[1] / 224, 0.25, 0.8), 0.12);
    }
    shader_set_uniform_f(hd.u_focus, hd.focus, 0.2, 0.5, global.NovaHDBlur / 10);
    shader_set_uniform_f(hd.u_look, 0.55, 0.3, 1.08, 0);
    texture_set_stage(hd.s_soft, surface_get_texture(hd.surfaces[2]));
    texture_set_stage(hd.s_wide, surface_get_texture(hd.surfaces[4]));
    draw_surface_stretched(hd.surfaces[0], hd.cam_x, hd.cam_y, 256, 224);
    shader_reset();
    gpu_set_blendenable(true);
    gpu_set_texfilter(filter);
}

// Called between tile layers with the picture drawn so far.
function NovaHD_Pass(pass) {
    var hd = global.NovaHD;
    if (!hd.on || view_current != 1 || event_type != ev_draw || event_number != 0) return;
    var old_view = matrix_get(matrix_view);
    var old_proj = matrix_get(matrix_projection);
    var first = [0, 2, 3, 4];
    var last = [1, 2, 3, 4];
    if (pass == 0) {
        hd.cam_x = camera_get_view_x(view_camera[1]);
        hd.cam_y = camera_get_view_y(view_camera[1]);
        NovaHD_Check();
        var place = NovaHD_Room(global.CurrentRoomIndex);
        if (global.TransitionRoomIndex != -1) NovaHD_Room(global.TransitionRoomIndex);
        NovaHD_Camera(lerp(hd.rim, clamp(1 - (hd.cam_y - place.top - 16) / 48, 0, 1), 0.15));
        // Players differ in which way a view points. Follow the one that drew the tiles.
        var flip = sign(old_proj[5] * old_view[5]);
        hd.proj = [hd.fx, 0, 0, 0, 0, hd.fy * flip, 0, 0, 0, 0, 0.5, 1, 0, 0, 0, 0];
        NovaHD_Collect();
    }
    if (pass < 2) for (var i = first[pass]; i <= last[pass]; i++) NovaHD_Painted(i);
    var scene = NovaHD_Surface(0);
    surface_set_target(scene);
    if (pass == 0) draw_clear_alpha(c_black, 1);
    matrix_set(matrix_projection, hd.proj);
    NovaHD_Drape(min(pass, 2));
    surface_reset_target();
    var shade = pass < 2 && NovaHD_Shadows(pass * 2);
    surface_set_target(scene);
    if (shade) {
        // The shadow picture already has the scene's shape, so it goes on without the camera.
        matrix_set(matrix_view, matrix_build_identity());
        matrix_set(matrix_projection, [2, 0, 0, 0, 0, 2 * sign(hd.proj[5]), 0, 0, 0, 0, 0.5, 0, 0, 0, 0.5, 1]);
        draw_surface_ext(hd.surfaces[5], -0.5, -0.5, 1 / 512, 1 / 448, 0, c_black, 0.42);
    }
    matrix_set(matrix_projection, hd.proj);
    for (var i = first[pass]; i <= last[pass]; i++) NovaHD_Objects(i);
    matrix_set(matrix_view, old_view);
    matrix_set(matrix_projection, old_proj);
    if (pass == 3) NovaHD_Dust();
    surface_reset_target();
    if (pass < 3) {
        // The next layers start on a clear picture and keep their own transparency.
        gpu_set_blendenable(false);
        draw_set_alpha(0);
        draw_set_colour(c_black);
        draw_rectangle(hd.cam_x - 1, hd.cam_y - 1, hd.cam_x + 257, hd.cam_y + 225, false);
        draw_set_alpha(1);
        draw_set_colour(c_white);
        gpu_set_blendenable(true);
        gpu_set_blendmode_ext_sepalpha(bm_src_alpha, bm_inv_src_alpha, bm_one, bm_inv_src_alpha);
    } else {
        gpu_set_blendmode(bm_normal);
        NovaHD_Lens();
    }
}
