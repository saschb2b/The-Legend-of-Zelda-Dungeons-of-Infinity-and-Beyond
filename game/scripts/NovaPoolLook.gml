// What one sees of the pool table without the HD-2D view, what a finger does there, and the buttons (NovaPool.gml). The flat view draws the table large, over a picture of the pub that gets
// darker. engine/tools/pool_paint.py paints it, five pixels for one of the game.

#macro NovaPoolLarge 5      // so much larger than in the room
#macro NovaPoolSheetX 61    // where the large table lies in a picture of 256 x 224,
#macro NovaPoolSheetY 14
#macro NovaPoolRimX 20      // and the cloth in the large table
#macro NovaPoolRimY 20
#macro NovaPoolFinger 0.27  // of the height of a window: so far a finger draws the cue all the way back

// ---- What is pressed

// How far whoever plays has pulled with his finger, 1 for all of the way, to the east and to the south, or undefined. In his moment
function NovaPool_Pull() {
    var pull = beyond_party_apart() ? [beyond_party_held(3), beyond_party_held(4)] : NovaParty_IsOn() && beyond_party_now() != 0 ? [0, 0] : NovaPool_Finger();
    return pull[0] == 0 && pull[1] == 0 ? undefined : pull;
}

// The same of whoever sits at this device, or zero. A finger, or the mouse with its left button, may come down everywhere but on a button of the glass
function NovaPool_Finger() {
    static none = [0, 0], finger = {pointer: -1, x: 0, y: 0};
    if (!instance_exists(oNovaPool)) {
        finger.pointer = -1;
        return none;
    }
    var high = display_get_gui_height();
    if (finger.pointer < 0) {
        finger.pointer = NovaTap_Catch(0, 0, display_get_gui_width(), high);
        if (finger.pointer < 0) return none;
        finger.x = device_mouse_x_to_gui(finger.pointer);
        finger.y = device_mouse_y_to_gui(finger.pointer);
    }
    if (!device_mouse_check_button(finger.pointer, mb_left)) {
        finger.pointer = -1;
        return none;
    }
    var across = (device_mouse_x_to_gui(finger.pointer) - finger.x) / (NovaPoolFinger * high), down = (device_mouse_y_to_gui(finger.pointer) - finger.y) / (NovaPoolFinger * high);
    if (NovaHD_On()) down /= 0.829; // that view looks at the table from the side, and this is the way on its cloth
    var far = sqrt(across * across + down * down);
    return far > 1 ? [across / far, down / far] : [across, down];
}

// In the moment of the one whose picture this is. Two at one screen see what whoever has the cue can do, with the buttons that he has in his hands
function NovaPool_AddPrompts(prompts) {
    if (!instance_exists(oNovaPool) || !NovaPool_Plays()) return;
    if (NovaHD_On()) NovaTouch_Need([NovaVerb_Confirm, NovaVerb_Back]);
    var before = -1;
    if (NovaParty_IsOn() && beyond_party_only() < 0 && array_length(oNovaPool.Players) > 0) before = beyond_party_turn(oNovaPool.Players[oNovaPool.Turn].Place);
    with (oNovaPool) {
        var has_it = beyond_party_only() < 0 || Players[Turn].Place == beyond_party_now();
        if (State == NovaPoolState.Won) {
            if (Cheers > NovaPoolCheers) NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, Say("arcade.do.again"));
        } else if (has_it && State == NovaPoolState.Places) NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, Say("arcade.do.put_down"));
        else if (has_it && State == NovaPoolState.Aims) NovaArcade_AddPrompt(prompts, NovaVerb_Confirm, Say("arcade.do.strike"));
        NovaArcade_AddPrompt(prompts, NovaVerb_Back, Say("arcade.do.leave"));
    }
    if (before >= 0) beyond_party_turn(before);
}

// ---- The small table, as those see it who only stand in the pub

function NovaPool_Draw() {
    if (NovaHD_On() || State == NovaPoolState.Ends) return;
    var left = x + NovaPoolClothX, top = y + 4.5; // in his picture the cloth begins higher than it lies in the room
    draw_sprite(sNovaPool_Cloth, 0, x, y); // over what the author has put there
    for (var i = 0; i < array_length(BallX); i++) {
        if (BallIs[i] == NovaPoolBall.Gone || BallUp[i] > 100 || (BallIs[i] == NovaPoolBall.Falls && BallTime[i] > 6)) continue;
        draw_sprite(sNovaPool_Dot, NovaPool_BallLook(i), round(left + BallX[i]), round(top + BallY[i] - BallUp[i]));
    }
    var player = array_length(Players) == 0 ? undefined : Players[Turn];
    if (player == undefined || player.Cue <= 0.5) return;
    draw_set_color(#E0B878);
    draw_line(left + CueX - AimX * Tip, top + CueY - AimY * Tip, left + CueX - AimX * (Tip + 26), top + CueY - AimY * (Tip + 26));
    draw_set_color(c_white);
}

// 0 white, 1 golden, and from 2 on those of the four places
function NovaPool_BallLook(ball) {
    var who = BallOf[ball] < NovaPoolNobodys ? -2 - BallOf[ball] : BallOf[ball]; // see NovaPool_Sweep
    return ball <= NovaPoolGold ? ball : 2 + (global.Xmas && who < 2 ? 1 - who : who); // as NovaPartyLook_Colour
}

// ---- The large table of the flat view

// Whether the hero of this moment sees it
function NovaPool_IsLarge() { return !NovaHD_On() && NovaPool_Plays(); }

// In pixels of its own, before the picture of the room is made. A function of oRender
function NovaPool_Paint() {
    static sheet = -1;
    if (!NovaPool_IsLarge()) {
        if (surface_exists(sheet)) surface_free(sheet);
        sheet = -1;
        return -1;
    }
    if (!surface_exists(sheet)) sheet = surface_create(256, 224);
    surface_set_target(sheet);
    draw_clear_alpha(c_black, 0);
    with (oNovaPool) NovaPool_DrawLarge();
    surface_reset_target();
    return sheet;
}

// Onto the picture, 1024 x 896
function NovaPool_DrawPicture(sheet) {
    if (sheet == -1) return;
    draw_set_alpha(0.62);
    draw_set_color(#0A0610);
    draw_rectangle(0, 0, 1023, 895, false);
    draw_set_color(c_white);
    draw_set_alpha(1);
    draw_surface_ext(sheet, 0, 0, 4, 4, 0, c_white, 1);
}

// A function of oNovaPool
function NovaPool_DrawLarge() {
    var left = NovaPoolSheetX + NovaPoolRimX, top = NovaPoolSheetY + NovaPoolRimY, large = NovaPoolLarge, count = array_length(BallX), turn = Players[Turn], place = turn.Place, count_of_players = array_length(Players);
    draw_sprite(sNovaPool_Table, 0, NovaPoolSheetX, NovaPoolSheetY);
    // Whose part of the rail is whose, and how he looks. Whoever plays hops a little
    for (var i = 0; i < array_length(Players); i++) {
        var who = Players[i].Place, west = who mod 2 == 0, middle = top + NovaPool_TrayY(who) * large, hops = i == Turn && State == NovaPoolState.Aims ? abs(sin(NovaPool_Clock() * 0.09)) * 2 : 0;
        var head = NovaPartyLook_Head(who);
        for (var k = -1; k <= 1; k++) draw_sprite_ext(sNovaPool_Hollow, 0, round(left + NovaPool_TrayX(who) * large), round(middle + k * 2.5 * large), 1, 1, 0, NovaPartyLook_Colour(who), 1);
        draw_sprite_ext(head, 0, west ? NovaPoolSheetX - 14 : NovaPoolSheetX + 148, middle - hops, 1, 1, 0, i == Turn ? c_white : #9A93A8, 1);
    }
    if (count_of_players == 1) NovaPool_DrawTally(place, left, top);
    // What he should hit has a light below it
    if (State == NovaPoolState.Aims) {
        var last = NovaPool_LeftOf(place) == 0, glows = 0.45 + 0.25 * sin(NovaPool_Clock() * 0.07);
        for (var i = 1; i < count; i++) if (BallIs[i] == NovaPoolBall.Lies && (last ? i == NovaPoolGold : BallOf[i] == place)) {
            draw_sprite_ext(sNovaPool_Mark, 0, round(left + BallX[i] * large), round(top + BallY[i] * large), 1, 1, 0, last ? #FFE08A : NovaPartyLook_Colour(place), glows);
        }
        var far = sqrt((LineX - BallX[NovaPoolWhite]) * (LineX - BallX[NovaPoolWhite]) + (LineY - BallY[NovaPoolWhite]) * (LineY - BallY[NovaPoolWhite]));
        for (var at = 2.4; at < far - 1.4; at += 1.6) draw_sprite_ext(sNovaPool_Dot, 6, round(left + (BallX[NovaPoolWhite] + AimX * at) * large), round(top + (BallY[NovaPoolWhite] + AimY * at) * large), 1, 1, 0, c_white, 0.7);
        draw_sprite_ext(sNovaPool_Ring, 0, round(left + LineX * large), round(top + LineY * large), 1, 1, 0, c_white, 0.8);
    }
    for (var i = 0; i < count; i++) if (BallIs[i] != NovaPoolBall.Gone && BallIs[i] != NovaPoolBall.Falls && BallUp[i] < 50) {
        draw_sprite(sNovaPool_Shade, 0, round(left + BallX[i] * large + 1 + BallUp[i]), round(top + BallY[i] * large + 2 + BallUp[i]));
    }
    for (var i = 0; i < count; i++) NovaPool_DrawBall(i, left + BallX[i] * large, top + (BallY[i] - 0.5 * min(BallUp[i], 12)) * large);
    if (turn.Cue > 0) {
        var up = 12 * (1 - turn.Cue);
        draw_sprite_ext(sNovaPool_Cue, 0, left + (CueX - AimX * (Tip + up)) * large, top + (CueY - AimY * (Tip + up)) * large, 1, 1, point_direction(0, 0, -AimX, -AimY), c_white, min(turn.Cue * 2, 1));
    }
}

// His strokes in chalk, on the side where nothing of his is, and those of the best round in gold below his balls or above them
function NovaPool_DrawTally(place, left, top) {
    for (var gold = 0; gold < 2; gold++) {
        var count = min(gold ? Best : Struck, NovaPool_TallyMost(gold));
        draw_set_color(gold ? #F2C04A : #E4E0EC);
        for (var i = 0; i < count; i++) {
            var at = NovaPool_TallyAt(place, gold, i), across = round(left + at[0] * NovaPoolLarge), down = round(top + at[1] * NovaPoolLarge);
            if (i mod 5 < 4) draw_line(across, down - 4, across + (i * 7 mod 3 == 1), down + 4);
            else draw_line(across - 7, down + 2, across + 6, down - 2); // the fifth one goes through the four before it
        }
    }
    draw_set_color(c_white);
}

function NovaPool_TallyMost(gold) { return gold ? 20 : 40; }

// The middle of such a stroke on the cloth's plate, four beside each other in every row. The other view does the same (PoolDrawing::lay_tally)
function NovaPool_TallyAt(place, gold, i) {
    static rows = [2.9, 5.4, 7.9, 10.4, 18.6, 21.1, 23.6, 26.1];
    var row = i div 5, column = i mod 5, middle = NovaPool_TrayX(gold ? place : 1 - place mod 2);
    if (gold && place < 2) row += 4;
    return [middle + (column < 4 ? (column - 1.5) * 0.62 : 0), rows[row]];
}

// With its stones, which go around with it: so many as the place of whoever it belongs to
function NovaPool_DrawBall(ball, across, down) {
    var is = BallIs[ball];
    if (is == NovaPoolBall.Gone || BallUp[ball] > 50) return;
    if (State == NovaPoolState.Won && ball == NovaPoolGold) {
        across = 128;
        down = 100;
    }
    var small = is == NovaPoolBall.Falls ? max(1 - BallTime[ball] / NovaPoolSinks, 0) : is == NovaPoolBall.Down ? BallTime[ball] / NovaPoolRises : 1;
    if (small <= 0.2) return;
    across = round(across);
    down = round(down);
    draw_sprite_ext(sNovaPool_Ball, NovaPool_BallLook(ball), across, down, small, small, 0, c_white, 1);
    if (small < 1) return;
    // The white one has red dots, and the golden one stars
    var turns = NovaPool_TurnOf(ball), stones = ball == NovaPoolWhite ? 0 : ball == NovaPoolGold ? 7 : NovaPool_BallLook(ball) - 1;
    for (var k = 0; k < 3; k++) for (var other_side = 1; other_side >= -1; other_side -= 2) {
        var up = turns[3 * k + 2] * other_side, dx = turns[3 * k] * other_side, dy = turns[3 * k + 1] * other_side;
        if (up < (ball <= NovaPoolGold ? 0.45 : 0.12)) continue;
        if (up > 0.72 || ball <= NovaPoolGold) draw_sprite(sNovaPool_Stones, stones, across + round(dx * 4), down + round(dy * 4));
        else draw_sprite(sNovaPool_Stones, up > 0.4 ? 5 : 6, across + round(dx * 4.4), down + round(dy * 4.4));
    }
    draw_sprite(sNovaPool_Gleam, 0, across, down);
}

function NovaPool_Clock() { return current_time * 0.06; }

// How a ball has turned: three of its sides, each as a way of length 1 to the east, to the south and up. Only the flat view asks for this, so it counts by itself: a ball rolls as far as it
// has gone since the picture before. The other one does that in engine/view/pool_game.cpp
function NovaPool_TurnOf(ball) {
    static known = [];
    while (array_length(known) <= ball) array_push(known, {x: 0, y: 0, sides: [0, 0, 1, 1, 0, 0, 0, 1, 0]});
    var one = known[ball], dx = (BallX[ball] - one.x) / NovaPoolHalf, dy = (BallY[ball] - one.y) / NovaPoolHalf, sides = one.sides;
    one.x = BallX[ball];
    one.y = BallY[ball];
    if (dx * dx + dy * dy > 9 || BallIs[ball] == NovaPoolBall.Down || (dx == 0 && dy == 0)) return sides;
    repeat (4) for (var k = 0; k < 9; k += 3) {
        var a = sides[k], b = sides[k + 1], c = sides[k + 2];
        a += dx / 4 * c;
        b += dy / 4 * c;
        c -= dx / 4 * sides[k] + dy / 4 * sides[k + 1];
        var long = sqrt(a * a + b * b + c * c);
        sides[@ k] = a / long;
        sides[@ k + 1] = b / long;
        sides[@ k + 2] = c / long;
    }
    return sides;
}
