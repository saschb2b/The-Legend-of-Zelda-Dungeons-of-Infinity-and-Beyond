// Cucco Hop. Pad 0 is the free one in the east, pad 1 the girl's in the west. Players wait in order of arrival.
// Only the hall clock and the buttons decide what happens, including for a friend on another device.
#macro NovaDanceBeat 24
#macro NovaDanceHop 8

function NovaDance_Before() {
    with (oNovaArcade) if (object_index == oNovaArcade && Kind.body == sNovaArcade_Stage) {
        if (abs(other.x - Floor.x - 255.5) <= 42 && abs(other.y - Floor.y - NovaArcadePadsFoot) <= 23) return id;
    }
    return noone;
}

function NovaDance_Join(stage) {
    var player = NovaPlay_Join(stage, oNovaDance);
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
    }
}

function NovaDance_X(pad) { return pad == 0 ? NovaArcadeHisPad : NovaArcadeHerPad; }

// Which plate to light, including over the turn of a round. The first four beats are for taking one's place.
function NovaDance_Plate(beat, pad) {
    var which = beat mod 32, round = (beat div 32 - First) mod 4;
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
    player.GoalY = Floor.y + NovaArcadePadsFoot + NovaArcadePlate * (plate div 3 - 1);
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
    if (count < 3) return;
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
        player.GoalX = Floor.x + (index mod 2 == 0 ? 300 : 218);
        player.GoalY = Floor.y + 407;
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
        if (player.Plate != NovaDance_Plate(Beat, player.Pad)) right = false;
    }
    if (count == 0 || !right) {
        Streak = 0;
        return;
    }
    Together++;
    Streak++;
    Last = Beat;
    if (!NovaArcade_IsQuiet()) {
        NovaArcade_PlateNote(NovaDance_Plate(Beat, 0), 7);
        if (Streak == 4) NovaArcade_Hear(Sound_Chicken, 0.52, 1);
        if (Beat mod 32 == 31 && Streak >= 8) NovaArcade_Hear(Sound_NovaFair_Clap, 0.75, 1);
    }
    for (var i = 0; i < array_length(Players); i++) if (Players[i].Pad < 2) NovaPlay_In(Players[i], function(player) { NovaPulse(0.13, 0.12); });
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
    var px = (device_mouse_x_to_gui(pointer) - layout.world_left) / layout.world_x;
    var py = (device_mouse_y_to_gui(pointer) - layout.world_top) / layout.world_y;
    var cx = Floor.x + NovaDance_X(Players[i].Pad), cy = Floor.y + NovaArcadePadsFoot - 3;
    var middle = NovaHD_Point(cx, cy), corner = NovaHD_Point(cx + NovaArcadePlate, cy + NovaArcadePlate);
    var column = round((px - middle[0]) / (corner[0] - middle[0])), row = round((py - middle[1]) / (corner[1] - middle[1]));
    if (abs(column) > 1 || abs(row) > 1) return [0, 0];
    return column == 0 && row == 0 ? [0.25, 0] : [column, row];
}
