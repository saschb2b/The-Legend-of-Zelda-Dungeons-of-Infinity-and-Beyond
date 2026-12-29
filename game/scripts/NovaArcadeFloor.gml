// The floor of the arcade's hall: its carpet, what lies on it and all light that stands still. oNovaArcadeFloor and oNovaArcadeWalls call this

#macro NovaArcadeCells 54  // of eight pixels, from one wall to the other. The first one begins 40 pixels from the edge of the room
#macro NovaArcadeSquare 128  // pixels: after so many the pattern of the carpet begins again
#macro NovaArcadeSheet 156  // tiles in a row of the game's sheet

// The place around the stage where no carpet lies, in cells: from here to before there
#macro NovaArcadeHoleLeft 20
#macro NovaArcadeHoleRight 34
#macro NovaArcadeHoleTop 33
#macro NovaArcadeHoleEnd 48
// and the cells below the glass plates in front of it
#macro NovaArcadeBedLeft 22
#macro NovaArcadeBedRight 32
#macro NovaArcadeBedTop 40
#macro NovaArcadeBedEnd 46

// The tiles that engine/tools/arcade_carpet.py has painted on empty places of the sheet: the square of the carpet, tile by tile,
function NovaArcade_CarpetTile(number) {
    return number < 180 ? (96 + number div 60) * NovaArcadeSheet + 24 + number mod 60 : 99 * NovaArcadeSheet + number - 180;
}
// and what is around it: the hem along the upper, right, lower and left edge (two each), its corners from the upper left one on, those of a hole
// in the carpet from the lower right one on. Four of polished stone lie beside them, as they do on a floor
function NovaArcade_EdgeTile(number) { return 95 * NovaArcadeSheet + 24 + number; }
function NovaArcade_StoneTile(right, down) { return (94 + down) * NovaArcadeSheet + 44 + right; }
#macro NovaArcadeBedTile 14710  // without any joint

function NovaArcade_FloorTile(column, row) {
    var last = NovaArcadeCells - 1;
    var odd = column mod 2, even_row = row mod 2;
    var left = NovaArcadeHoleLeft - 1, right = NovaArcadeHoleRight, top = NovaArcadeHoleTop - 1, low = NovaArcadeHoleEnd;
    if (column >= NovaArcadeBedLeft && column < NovaArcadeBedRight && row >= NovaArcadeBedTop && row < NovaArcadeBedEnd) return NovaArcadeBedTile;
    var in_hole = column > left && column < right && row > top && row < low;
    if (in_hole || column == 0 || row == 0 || column == last || row == last) return NovaArcade_StoneTile(odd, even_row);
    if (row == 1) return NovaArcade_EdgeTile(column == 1 ? 8 : column == last - 1 ? 9 : odd);
    if (row == last - 1) return NovaArcade_EdgeTile(column == 1 ? 11 : column == last - 1 ? 10 : 4 + odd);
    if (column == 1) return NovaArcade_EdgeTile(6 + even_row);
    if (column == last - 1) return NovaArcade_EdgeTile(2 + even_row);
    if (column >= left && column <= right && row >= top && row <= low) {
        if (row == top) return NovaArcade_EdgeTile(column == left ? 14 : column == right ? 15 : 4 + odd);
        if (row == low) return NovaArcade_EdgeTile(column == left ? 13 : column == right ? 12 : odd);
        return NovaArcade_EdgeTile((column == left ? 2 : 6) + even_row);
    }
    return NovaArcade_CarpetTile((row mod 16) * 16 + column mod 16);
}

function NovaArcade_LayCarpet(_RoomIndex) {
    for (var row = 0; row < NovaArcadeCells; row++) {
        for (var column = 0; column < NovaArcadeCells; column++) {
            tilemap_set_at_pixel(global.TMID_Floor_Upper, NovaArcade_FloorTile(column, row), Room.x + 40 + 8 * column, Room.y + 40 + 8 * row);
        }
    }
}

// ---- What is drawn on it, one after the other

// The light on something that never moves, from the lamps of the HD-2D view: found out once, when it is put there
function NovaArcade_LightAt(x, y) {
    var lamps = NovaArcade_Lamps();
    var light = [0.52, 0.48, 0.66];
    for (var i = 0; i < array_length(lamps); i++) {
        var lamp = lamps[i];
        var part = max(0, 1 - point_distance(x, y, lamp[0], lamp[1]) / (64 * lamp[2]));
        for (var k = 0; k < 3; k++) light[k] += 0.45 * part * part * lamp[3 + k];
    }
    return light;
}

// The part of the room that is in the picture: whatever is not in it need not be drawn. The HD-2D view sees a little more of it than the flat
// picture, to the sides at its far end, and further up
function NovaArcade_LookAround() {
    IsFlat = !NovaHD_On();
    var across = IsFlat ? 130 : 160;
    NearLeft = oCamera.X + 128 - across;
    NearRight = oCamera.X + 128 + across;
    NearTop = oCamera.Y - (IsFlat ? 4 : 46);
    NearEnd = oCamera.Y + (IsFlat ? 226 : 234);
}

// What a light makes of a colour, as the colour that a picture is drawn with
function NovaArcade_Shade(light) { return make_color_rgb(255 * min(light[0], 1), 255 * min(light[1], 1), 255 * min(light[2], 1)); }

// Something in such a light (NovaLight, and NovaLit for the same as a colour). Only the HD-2D view has to know that it is lit. The flat picture
// is the same without the game's shader, which takes longer than all the rest of such a thing
function NovaArcade_DrawLit(sprite, image, left, top) {
    if (Floor.IsFlat) {
        draw_sprite_ext(sprite, image, left, top, 1, 1, 0, NovaLit, 1);
        return;
    }
    PixelRender(true, false, false, noone, 0, false, [], NovaLight);
    draw_sprite(sprite, image, left, top);
    shader_reset();
}

// What lies there, in the dusk of the hall
function NovaArcade_DrawPieces(pieces) {
    if (!IsFlat) PixelRender(true, false, false, noone, 0, false, [], [0.77, 0.71, 0.90]);
    for (var i = 0; i < array_length(pieces); i++) {
        var piece = pieces[i];
        draw_sprite_ext(piece[0], piece[1], x + piece[5], y + piece[6], 1, 1, 0, !IsFlat ? c_white : piece[0] == sNovaArcade_Mat ? #94889E : #C4B5E6, 1); // the sun lies on the mat
    }
    if (!IsFlat) shader_reset();
}

// A part of the picture of the light. A pixel of it lies over four of the room, and it is half as bright as the light: so it also makes brighter
function NovaArcade_DrawStillLight(left, top, wide, high) {
    draw_sprite_part_ext(sNovaArcade_Light, 0, left / 4, top / 4, wide / 4, high / 4, x + left, y + top, 4, 4, c_white, 1);
}

function NovaArcade_BeginStillLight() {
    gpu_set_blendmode_ext_sepalpha(bm_dest_color, bm_src_color, bm_zero, bm_one);
    gpu_set_texfilter(true);
}

function NovaArcade_EndStillLight() {
    gpu_set_texfilter(false);
    gpu_set_blendmode(bm_normal);
}

// Light that is not the same in every hall, or outside: it makes brighter what lies there, at most twice as bright. The HD-2D view has lamps there
// too, so it needs less of it
function NovaArcade_DrawGlows() {
    gpu_set_blendmode_ext_sepalpha(bm_dest_color, bm_one, bm_zero, bm_one);
    gpu_set_texfilter(true);
    for (var i = 0; i < array_length(Glows); i++) {
        var glow = Glows[i];
        if (glow[1] > NearLeft - 30 && glow[1] < NearRight + 30 && glow[2] > NearTop - 20 && glow[2] < NearEnd + 20) draw_sprite_ext(glow[0], 0, glow[1], glow[2], glow[3], 1, 0, merge_color(c_black, glow[4], IsFlat ? 1 : 0.8), 1);
    }
    if (InHall && NearEnd > y + 370) {
        // The last sun comes in with whoever opens the door. It is so strong that dust and fibres show its own colour, whatever lies there
        draw_sprite_ext(sNovaArcade_Evening, 0, x + 256, y + 486, 1, 1, 0, IsFlat ? #A87850 : #FFC070, 1);
        gpu_set_blendmode(bm_add);
        draw_sprite_ext(sNovaArcade_Evening, 0, x + 256, y + 486, 1, 1, 0, IsFlat ? #60380E : #94541A, 1);
    }
    gpu_set_texfilter(false);
    gpu_set_blendmode(bm_normal);
}

// The threads that shine, in these cells of the floor
function NovaArcade_DrawThreads(left, top, right, low) {
    left = max(left, floor((NearLeft - x - 40) / 8));
    top = max(top, floor((NearTop - y - 40) / 8));
    right = min(right, ceil((NearRight - x - 40) / 8));
    low = min(low, ceil((NearEnd - y - 40) / 8));
    for (var row = top; row < low; row = min(low, (row div 16 + 1) * 16)) {
        for (var column = left; column < right; column = min(right, (column div 16 + 1) * 16)) {
            draw_sprite_part(sNovaArcade_Carpet_Light, 0, 8 * (column mod 16), 8 * (row mod 16), 8 * (min(right, (column div 16 + 1) * 16) - column),
                8 * (min(low, (row div 16 + 1) * 16) - row), x + 40 + 8 * column, y + 40 + 8 * row);
        }
    }
}

// The carpet and what lies on it. In the best qualities of the HD-2D view its threads shine by themselves, and it has woven the mats (arcade_carpet.h).
// Its lamps give the light, and its tubes are the line along the walls
function NovaArcade_DrawFloor() {
    var long = NovaArcadeWide - 80;
    NovaArcade_DrawPieces(Pieces);
    if (IsFlat) {
        NovaArcade_BeginStillLight();
        NovaArcade_DrawStillLight(40, 40, long, long + 40);
        NovaArcade_EndStillLight();
    }
    if (!NovaHD_Shines()) {
        var last = NovaArcadeCells - 2, left = NovaArcadeHoleLeft - 1, right = NovaArcadeHoleRight + 1, top = NovaArcadeHoleTop - 1, low = NovaArcadeHoleEnd + 1;
        NovaArcade_DrawThreads(2, 2, last, top);
        NovaArcade_DrawThreads(2, top, left, low);
        NovaArcade_DrawThreads(right, top, last, low);
        NovaArcade_DrawThreads(2, low, last, last);
        NovaArcade_DrawMats();
    }
    if (IsFlat) {
        draw_sprite(sNovaArcade_Line_Side, 0, x + 40, y + 40);
        draw_sprite_ext(sNovaArcade_Line_Side, 0, x + 40 + long, y + 40, -1, 1, 0, c_white, 1);
        draw_sprite(sNovaArcade_Line_End, 0, x + 40, y + 28 + long);
    }
    for (var i = 0; i < array_length(Pieces); i++) {
        if (Pieces[i][2] == -1) continue;
        var step = (Timer div Pieces[i][4]) mod Pieces[i][3];
        if (Pieces[i][2] == sNovaArcade_Plates_Light && instance_exists(oNovaDance) && global.NovaFlashes < 5) step = 0;
        draw_sprite(Pieces[i][2], step, x + Pieces[i][5], y + Pieces[i][6]);
    }
    NovaArcade_DrawPlates();
}

// They lie over the threads, and have their light for themselves
function NovaArcade_DrawMats() {
    var seen = [];
    for (var i = 0; i < array_length(Mats); i++) {
        var left = x + Mats[i][5], foot = y + Mats[i][6];
        if (left > NearLeft - 24 && left < NearRight + 24 && foot > NearTop && foot < NearEnd + 24) array_push(seen, Mats[i]);
    }
    if (array_length(seen) == 0) return;
    NovaArcade_DrawPieces(seen);
    if (!IsFlat) return;
    NovaArcade_BeginStillLight();
    for (var i = 0; i < array_length(seen); i++) {
        var wide = sprite_get_width(seen[i][0]), high = sprite_get_height(seen[i][0]);
        NovaArcade_DrawStillLight(seen[i][5] - wide / 2, seen[i][6] - high, wide, high);
    }
    NovaArcade_EndStillLight();
}

// How bright a tube is that does not hold: for a moment, after a while, it lets go and comes back
function NovaArcade_Flicker(time) {
    static falls = [0.35, 0.8, 0.5, 1, 1, 0.3, 0.45, 0.9, 1, 1, 1, 0.6, 1];
    var at = (time mod 437) div 3;
    return at < array_length(falls) ? falls[at] : 1;
}
