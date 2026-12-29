// Cucco Hop. Pad 0 is the free one in the east, pad 1 the girl's in the west. Players wait in order of arrival.
// Only the hall clock and the buttons decide what happens, including for a friend on another device.
#macro NovaDanceBeat 24
#macro NovaDanceHop 8

function NovaDance_Before() {
    if (!instance_exists(oNovaArcadeFloor) || abs(y - global.CurrentRoomY - NovaArcadePadsFoot) > 23) return noone;
    with (oNovaArcade) if (object_index == oNovaArcade && Kind.body == sNovaArcade_Stage) {
        if (RoomIndex == global.CurrentRoomIndex && abs(other.x - Floor.x - 255.5) <= 42) return id;
    }
    return noone;
}

function NovaDance_Join(stage) {
    var player = NovaPlay_Join(stage, oNovaDance);
    NovaUp = 0;
    with (oNovaDance) {
        var pad = 0;
        for (var i = 0; i < array_length(Players) - 1; i++) pad |= 1 << Players[i].Pad;
        player.Pad = pad & 1 ? (pad & 2 ? 2 : 1) : 0;
        player.Plate = 4;
        player.Wants = 4;
        player.Tapped = -1;
        player.Claps = 0;
        player.Begins = Beat + 1;
        NovaDance_Land(player, 4);
        NovaDance_Chart();
    }
}

function NovaDance_X(pad) { return pad == 0 ? NovaArcadeHisPad : NovaArcadeHerPad; }

// Which plate to light, including over the turn of a round. The first four beats are for taking one's place.
function NovaDance_Plate(beat, pad) {
    var which = beat mod 32, round = max(0, beat div 32 - First) mod 4;
    if (which < 4) return 4;
    var plate = NovaArcade_PlateOfBeat(which), column = plate mod 3, row = plate div 3;
    if (pad == 1 && round mod 2 == 1) column = 2 - column;
    if (round >= 2) row = 2 - row;
    return row * 3 + column;
}

function NovaDance_Land(player, plate) {
    player.BeganX = player.AsideX;
    player.BeganY = player.AsideY;
    player.Hop = 0;
    player.Plate = plate;
    player.GoalX = Floor.x + NovaDance_X(player.Pad) + NovaArcadePlate * (plate mod 3 - 1);
    player.GoalY = Floor.y + NovaArcadePadsFoot - 3 + NovaArcadePlate * (plate div 3 - 1);
}

// A tap stays on its plate until the next tap or a push of the stick. The middle has to travel as a nonzero pair, too.
function NovaDance_Listen(player) {
    if (NovaBackPressed()) return true;
    if (player.Pad >= 2) {
        if (player.Claps > 0) player.Claps--;
        if (input_check_pressed(NovaVerb_Confirm) && player.Claps == 0) {
            player.Claps = 12;
            NovaArcade_Hear(Sound_NovaFair_Clap, 0.45, 1);
        }
        return false;
    }
    var dx = input_value("right") - input_value("left"), dy = input_value("down") - input_value("up");
    var column = abs(dx) > 0.38 ? sign(dx) : 0, row = abs(dy) > 0.38 ? sign(dy) : 0;
    var tap = NovaPlay_Pull();
    if (tap != undefined) player.Tapped = 4 + round(tap[0]) + 3 * round(tap[1]);
    else if (column || row) player.Tapped = -1;
    player.Wants = player.Tapped >= 0 ? player.Tapped : 4 + column + 3 * row;
    return false;
}

function NovaDance_Left(player, index) {
    if (instance_exists(player.Hero)) player.Hero.NovaUp = 0;
    if (array_length(Players) == 0) Streak = 0;
}

// With three the one who has waited dances with the one who came last. With four they change in pairs.
function NovaDance_Change() {
    var count = array_length(Players);
    // If a dancer left, the girl took over for the rest of the tune. Whoever waited still gets a turn.
    if (count < 3) {
        for (var i = 0; i < count; i++) if (Players[i].Pad >= 2) {
            Players[i].Pad = count == 2 && Players[1 - i].Pad == 0 ? 1 : 0;
            NovaDance_Land(Players[i], 4);
        }
        return;
    }
    repeat (count - 2) array_push(Players, array_shift(Players));
    for (var i = 0; i < count; i++) {
        var player = Players[i];
        player.Pad = min(i, 2);
        player.Tapped = -1;
        if (i < 2) NovaDance_Land(player, 4);
    }
}

function NovaDance_Show(player, index, part) {
    var hero = player.Hero;
    if (player.Pad >= 2) {
        player.GoalX = Floor.x + (index mod 2 == 0 ? 286 : 226);
        player.GoalY = Floor.y + 412;
        NovaPlay_Walk(player, 2);
        NovaPlay_ShowPlayer(player, player.AsideX, player.AsideY, UP, false, 0, player.Claps > 0);
        hero.NovaUp = 0;
        return;
    }
    var ready = Beat mod 32 >= 4 && Beat >= player.Begins;
    var want = ready ? player.Wants : 4;
    if (player.Plate != want || (part == 0 && player.Hop >= NovaDanceHop)) {
        NovaDance_Land(player, want);
        if (!NovaArcade_IsQuiet()) NovaArcade_PlateNote(want, 0);
    }
    player.Hop = min(player.Hop + 1, NovaDanceHop);
    var t = player.Hop / NovaDanceHop;
    player.AsideX = lerp(player.BeganX, player.GoalX, t);
    player.AsideY = lerp(player.BeganY, player.GoalY, t);
    player.ShownX = player.AsideX;
    player.ShownY = player.AsideY;
    with (hero) {
        x = player.ShownX;
        y = player.ShownY;
        NovaUp = 16 * t * (1 - t);
        Facing = DOWN;
        sprite_index = t < 1 || (ready && other.Beat mod 32 >= 30 && want == 4) ? global.LinkSpr_HoldingItem2 : global.LinkSpr_Stand_Down;
        image_index = 0;
    }
}

function NovaDance_Judge() {
    var right = true, count = 0;
    for (var i = 0; i < array_length(Players); i++) {
        var player = Players[i];
        if (player.Pad >= 2 || Beat < player.Begins) continue;
        count++;
        Landed[player.Pad] = player.Plate == NovaDance_Plate(Beat, player.Pad);
        if (!Landed[player.Pad]) right = false;
    }
    if (count == 0 || !right) {
        Streak = 0;
        return;
    }
    Together++;
    Streak++;
    Last = Beat;
    array_push(Feathers, Floor.Timer);
    if (array_length(Feathers) > 6) array_shift(Feathers);
    if (Beat mod 32 == 31 && Streak >= 8) Shower = Floor.Timer;
    if (!NovaArcade_IsQuiet()) {
        NovaArcade_PlateNote(NovaDance_Plate(Beat, 0), 7);
        if (Streak == 4) NovaArcade_Hear(Sound_Chicken, 0.52, 1);
        if (Beat mod 32 == 31 && Streak >= 8) NovaArcade_Hear(Sound_NovaFair_Clap, 0.75, 1);
    }
    for (var i = 0; i < array_length(Players); i++) if (Players[i].Pad < 2) NovaPlay_In(Players[i], function(player) { NovaPulse(0.13, 0.12); });
}

// Six plates per side, starting with this beat. The screen reads the same chart as the floor.
function NovaDance_Chart() {
    var fill = 3;
    for (var i = 0; i < array_length(Players); i++) {
        var player = Players[i];
        if (player.Pad >= 2) continue;
        Colours[player.Pad] = NovaPartyLook_Colour(player.Place);
        fill -= 1 << player.Pad;
    }
    Partner = fill == 2 ? 1 : fill == 1 ? 0 : -1;
    if (Partner >= 0) Colours[Partner] = #FFB840;
    for (var pad = 0; pad < 2; pad++) {
        Landed[pad] = true;
        for (var ahead = 0; ahead < 6; ahead++) Charts[pad * 6 + ahead] = NovaDance_Plate(Beat + ahead, pad);
    }
}

function NovaDance_Step() {
    var part = Floor.Timer mod NovaDanceBeat;
    Beat = Floor.Timer div NovaDanceBeat;
    if (Beat mod 32 == 0 && part == 0) {
        Rounds++;
        Together = 0;
        Streak = 0;
        NovaDance_Change();
    }
    NovaPlay_Listen(NovaDance_Listen, NovaDance_Left);
    if (part == 0) NovaDance_Chart();
    Flashes = global.NovaFlashes;
    for (var i = 0; i < array_length(Players); i++) NovaDance_Show(Players[i], i, part);
    if (part == 18 && Beat mod 32 >= 4) NovaDance_Judge();
    NovaPlay_Back();
    NovaPlay_Hush();
    if (!array_length(Players) && !array_length(Leaving) && Hushed == 0) instance_destroy();
}

// Where the local finger came down on its own pad. Only the two directions go over the line.
function NovaDance_Finger(pointer) {
    var i = NovaPlay_Find(max(0, beyond_party_only()));
    if (i < 0 || Players[i].Pad >= 2) return [0, 0];
    var layout = NovaHUDLayout(display_get_gui_width(), display_get_gui_height());
    NovaPartySight_Place(layout);
    var px = (device_mouse_x_to_gui(pointer) - layout.world_left) / layout.world_x;
    var py = (device_mouse_y_to_gui(pointer) - layout.world_top) / layout.world_y;
    var cx = Floor.x + NovaDance_X(Players[i].Pad), cy = Floor.y + NovaArcadePadsFoot - 3;
    var middle = NovaHD_Point(cx, cy), corner = NovaHD_Point(cx + NovaArcadePlate, cy + NovaArcadePlate);
    var column = round((px - middle[0]) / (corner[0] - middle[0])), row = round((py - middle[1]) / (corner[1] - middle[1]));
    if (abs(column) > 1 || abs(row) > 1) return [0, 0];
    return column == 0 && row == 0 ? [0.25, 0] : [column, row];
}

// Light on the glass. With flashes off it goes evenly from one plate to the next.
function NovaDance_Light(pad, plate, strength) {
    var cx = Floor.x + NovaDance_X(pad) + (plate mod 3 - 1) * NovaArcadePlate;
    var cy = Floor.y + NovaArcadePadsFoot - 3 + (plate div 3 - 1) * NovaArcadePlate;
    var colour = Colours[pad];
    draw_set_alpha(strength);
    draw_set_color(merge_color(colour, c_black, 0.34));
    draw_rectangle(cx - 5, cy - 5, cx + 5, cy + 5, false);
    draw_set_color(merge_color(colour, c_black, 0.56));
    draw_rectangle(cx - 5, cy - 5, cx + 5, cy - 4, false);
    draw_rectangle(cx + 4, cy - 5, cx + 5, cy + 5, false);
    draw_set_color(merge_color(colour, c_white, 0.28));
    draw_rectangle(cx - 5, cy - 5, cx - 4, cy + 5, false);
    draw_rectangle(cx - 5, cy + 4, cx + 5, cy + 5, false);
    draw_set_color(c_white);
    draw_set_alpha(1);
    gpu_set_blendmode(bm_add);
    draw_sprite_ext(sNovaArcade_Plate, 2, cx, cy, 1.25, 1.25, 0, colour, 0.20 * strength);
    gpu_set_blendmode(bm_normal);
}

function NovaDance_DrawPlates() {
    var part = Floor.Timer mod NovaDanceBeat;
    var pulse = Flashes / 10, fade = (1 - pulse) * max(0, 1 - part / 6);
    for (var pad = 0; pad < 2; pad++) {
        var plate = Charts[pad * 6], next = Charts[pad * 6 + 1];
        if (fade > 0) NovaDance_Light(pad, NovaDance_Plate(max(0, Beat - 1), pad), 0.8 * fade);
        if (plate != next) NovaDance_Light(pad, next, 0.33);
        if (Landed[pad]) NovaDance_Light(pad, plate, (1 - fade) * (0.95 + pulse * (0.05 - part / 110)));
    }
}

// Two for a beat, coming down on the outside of the pads or between the dancers. Their paths belong only to the picture.
// At the last landing the shower starts up on both sides. Not a single roll of the dice, even for the way a feather turns.
function NovaDance_Feather(layout, age, seed, side, shower) {
    var life = shower ? 118 : 142;
    if (age < 0 || age >= life) return;
    var t = age / life, phase = seed * 2.37, bend = sin(phase + age * 0.075);
    var across = shower ? 17 + min(1, t * 3) * (seed * 13 mod 48 - 12) : (seed mod 4 == 1 ? 3 : 32 + seed * 7 mod 24);
    var down = shower ? 8 + 22 * t - (42 + seed mod 21) * 4 * t * (1 - t) : -57 + 88 * t;
    var pos = NovaHD_Point(Floor.x + 255.5 + side * across + 5 * bend, Floor.y + 380 + down);
    var scale = pos[2] * (0.72 + (seed mod 3) * 0.1);
    var alpha = min(1, age / 7, (life - age) / 22);
    var at = pos[1] * layout.world_y / layout.world_x;
    if (NovaHD_Shines()) {
        var turn = side * (28 + 25 * bend);
        scale *= 1.2;
        draw_sprite_ext(sNovaDance_Feather, 0, pos[0], at, side * scale / 8, (0.85 + 0.15 * sin(phase + age * 0.15)) * scale / 8, turn, c_white, alpha);
    } else draw_sprite_ext(sNovaFair_Feather, (age div 9 + seed) mod 4, pos[0], at, side * scale, scale, 22 * bend, c_white, alpha);
}

// In the close picture the boots cover most of a plate. Its two lit edges cast a little of its colour up over them.
function NovaDance_Rim(layout, pad) {
    if (!Landed[pad]) return;
    var plate = Charts[pad * 6], colour = Colours[pad];
    var cx = Floor.x + NovaDance_X(pad) + (plate mod 3 - 1) * NovaArcadePlate;
    var cy = Floor.y + NovaArcadePadsFoot - 3 + (plate div 3 - 1) * NovaArcadePlate;
    var at = NovaHD_Point(cx, cy), below = NovaHD_Point(cx, cy + 6);
    var px = at[0], py = at[1] * layout.world_y / layout.world_x;
    var size = at[2], high = (below[1] - at[1]) * layout.world_y / layout.world_x;
    var part = Floor.Timer mod NovaDanceBeat;
    var light = 1 - Flashes * part / 600;
    if (Charts[pad * 6] != NovaDance_Plate(max(0, Beat - 1), pad)) light *= 1 - (1 - Flashes / 10) * max(0, 1 - part / 6);
    draw_sprite_ext(sNovaDance_Glass, 0, px, py, size * 11 / 64, high * 11 / 384, 0, colour, 0.64 * light);
    draw_sprite_ext(sNovaDance_Glass, 1, px, py, size * 11 / 64, high * 11 / 384, 0, c_white, 0.48 * light);
    gpu_set_blendmode(bm_add);
    for (var side = -1; side <= 1; side += 2) {
        draw_sprite_ext(sNovaArcade_Pool, 0, px + side * size * 5, py - high, size * 0.17, size * 0.74, 0, colour, 0.35 * light);
    }
    draw_sprite_ext(sNovaArcade_Pool, 0, px, py + high, size * 0.38, size * 0.22, 0, colour, 0.30 * light);
    gpu_set_blendmode(bm_normal);
}

// The shadow stays on the glass. It follows his feet between two plates, shrinking and fading while he is in the air.
function NovaDance_Shadows(layout) {
    gpu_set_blendmode_ext_sepalpha(bm_zero, bm_inv_src_color, bm_zero, bm_one);
    for (var i = 0; i < array_length(Players); i++) {
        var player = Players[i];
        if (player.Pad >= 2 || !instance_exists(player.Hero)) continue;
        var pos = NovaHD_Point(player.ShownX, player.ShownY + 1.5), high = player.Hero.NovaUp / 4;
        var size = pos[2] * (1 - 0.25 * high), shade = merge_color(c_black, #D0CCB0, 0.9 - 0.31 * high);
        draw_sprite_ext(sNovaArcade_Pool, 0, pos[0], pos[1] * layout.world_y / layout.world_x, size * 0.40, size * 0.22, 0, shade, 1);
    }
    gpu_set_blendmode(bm_normal);
}

function NovaDance_Over(layout) {
    var fine = NovaHD_Shines(), age = Floor.Timer - Shower;
    var pairs = fine ? 6 : (age < 118 ? 2 : 5);
    NovaUI_BeginWorld(layout.world_left, layout.world_top, layout.world_x);
    if (fine) {
        NovaDance_Rim(layout, 0);
        NovaDance_Rim(layout, 1);
    }
    NovaDance_Shadows(layout);
    for (var i = max(0, array_length(Feathers) - pairs); i < array_length(Feathers); i++) {
        var when = Feathers[i], seed = when div NovaDanceBeat;
        NovaDance_Feather(layout, Floor.Timer - when, seed, 1, false);
        NovaDance_Feather(layout, Floor.Timer - when, seed + 2, -1, false);
    }
    if (age < 118) for (var i = 0; i < (fine ? 28 : 8); i++) NovaDance_Feather(layout, age, i, 1 - 2 * (i mod 2), true);
    NovaUI_End();
}

// On the flat screen each side has twelve pixels. The two outside lanes show left and right, the inside ones up and down.
function NovaDance_FlatChart(game, part) {
    draw_set_color(#401860);
    for (var pad = 0; pad < 2; pad++) {
        var side = pad == 0 ? 1 : -1;
        draw_rectangle(x + side * 10, y - 41, x + side * 21, y - 15, false);
        for (var i = 0; i < 6; i++) {
            var plate = game.Charts[pad * 6 + i], down = i == 0 ? 0 : (i - part / NovaDanceBeat) * 5;
            if (down > 21) continue;
            var at = y - 38 + round(down);
            if (plate mod 3 != 1) draw_sprite_ext(sNovaArcade_Print, plate mod 3 == 0 ? 0 : 3, x + side * 19, at, 0.5, 0.5, 0, game.Colours[pad], 1);
            if (plate div 3 != 1) draw_sprite_ext(sNovaArcade_Print, plate div 3 == 0 ? 1 : 2, x + side * 13, at, 0.5, 0.5, 0, game.Colours[pad], 1);
        }
    }
    draw_set_color(c_white);
}
