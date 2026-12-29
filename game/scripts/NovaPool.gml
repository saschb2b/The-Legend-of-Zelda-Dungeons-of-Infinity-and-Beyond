// Pool in the pub (6:19), for one to four. The table is the author's, and so are the rack, the ball and the cue on it: they lie there as long as nobody plays.
//
// Everybody has three balls of his own colour. Whoever has sunk those and then the golden one has won. Whoever sinks one of his own goes on, whoever does not hands the table over, and
// when the white one falls the next one puts it back where he likes. That is all of it: nobody pays and nobody wins anything. Whoever plays alone finds his strokes in chalk on the wood, and
// those of the best round in gold.
//
// The stick turns the cue, holding the button draws it back, and letting it go strikes. A finger does all of that in one go: it draws back from the ball. How hard a stroke is lies in the
// hand. Nothing here throws the dice, and everything counts with plain numbers, so the balls go the same way on two devices (docs/ONLINE.md).
//
//   NovaPoolBalls    how the balls roll, meet and fall
//   NovaPoolHeroes   where everybody stands, and how he holds his cue
//   NovaPoolLook     what the flat view shows of it, what a finger does, and the buttons
//
// The HD-2D view goes down to the table itself and reads what oNovaPool says (engine/view/pool_game.h). Friends who do something else there see them play, each in a picture of his own.
//
// Places on the cloth are pixels of the game, from its corner in the north-west: `NovaPoolWide` to the east and `NovaPoolLong` to the south.

#macro NovaPoolBalls 3       // of everybody
#macro NovaPoolPatience 1500 // steps in which somebody may leave his cue alone while others wait
#macro NovaPoolLeast 5       // steps: whoever only taps has not struck
#macro NovaPoolDraws 56      // steps until the cue is all the way back
#macro NovaPoolAway 44       // steps in which the picture goes back to the room
#macro NovaPoolCheers 80     // steps for whoever has won, before somebody can begin anew
#macro NovaPoolTired 3       // the round in which the white one has had enough
#macro NovaPoolWhite 0       // the first two balls,
#macro NovaPoolGold 1
#macro NovaPoolNobodys -1    // and whose they are

enum NovaPoolState { Racks, Places, Aims, Strikes, Rolls, Won, Ends, Dodges }

// ---- Beginning and leaving

// The table that he stands before, or noone. A function of oLink
function NovaPool_Before() {
    var ahead = x + (Facing == RIGHT ? 13 : Facing == LEFT ? -13 : 0), down = y - 5 + (Facing == DOWN ? 13 : Facing == UP ? -14 : 0);
    with (oPoolTable) if (ahead > x - 1 && ahead < x + 31 && down > y && down < y + 43) return id;
    return noone;
}

// Somebody takes a cue, at any time. A function of oLink
function NovaPool_Join(table) {
    global.Paused = true;
    input_clear_momentary(true); // the same press would strike already
    UpdateState(LinkState.Idle);
    if (!instance_exists(oNovaPool)) instance_create_layer(table.x, table.y, table.layer, oNovaPool, {Table: table.id});
    var hero = id, place = NovaParty_IsOn() ? beyond_party_now() : 0;
    with (oNovaPool) {
        if (State == NovaPoolState.Ends) Struck = 0;
        array_push(Players, NovaPool_NewPlayer(hero, place));
        if (Struck == 0) NovaPool_Rack(); // later he gets his balls when the next turn begins
    }
}

// Whether the hero of this moment plays
function NovaPool_Plays() {
    if (!instance_exists(oNovaPool)) return false;
    var place = NovaParty_IsOn() ? beyond_party_now() : 0;
    with (oNovaPool) return NovaPool_Find(place) >= 0;
}

// How much he sees of the table. 2: he plays, 1: he stands at it, so that he fits into the picture of whoever does, 0: neither. Only pictures ask this, and `sees` is what he saw before
function NovaPool_Sees(sees) {
    if (NovaPool_Plays()) return 2;
    if (!instance_exists(oNovaPool) || !NovaHD_On()) return 0; // in the flat view the table is a picture of its own
    var room_left = sees > 0 ? 6 : 0;
    return abs(oLink.x - oNovaPool.x - NovaPoolClothX - NovaPoolWide / 2) < 34 + room_left && abs(oLink.y - oNovaPool.y - NovaPoolClothY - NovaPoolLong / 2) < 32 + room_left ? 1 : 0;
}

// For how many steps he has done so, or -1. Only pictures ask this
function NovaPool_PlaysFor() {
    if (!NovaPool_Plays()) return -1;
    with (oNovaPool) return Players[NovaPool_Find(NovaParty_IsOn() ? beyond_party_now() : 0)].Since;
}

function NovaPool_Find(place) {
    for (var i = 0; i < array_length(Players); i++) if (Players[i].Place == place) return i;
    return -1;
}

// Calls `run` with this player, in his moment
function NovaPool_In(player, run) {
    if (!NovaParty_IsOn()) return run(player);
    var before = beyond_party_turn(player.Place), answer = run(player);
    beyond_party_turn(before);
    return answer;
}

// He puts his cue away, and his balls are taken from the table. The others play on. `at_once`: nobody moves him any more, so he does not walk to where he came from either
function NovaPool_Leave(player, at_once = false) {
    var index = NovaPool_Find(player.Place), had_it = index == Turn;
    array_delete(Players, index, 1);
    for (var i = 0; i < array_length(BallOf); i++) if (BallOf[i] == player.Place) NovaPool_Sweep(i);
    player.Leaves = at_once ? 1000 : 1;
    array_push(Leaving, player);
    if (index < Turn) Turn--;
    if (array_length(Players) == 0) return NovaPool_End();
    if (Turn >= array_length(Players)) Turn = 0;
    if (Struck == 0) NovaPool_Rack();
    else if (!had_it || State == NovaPoolState.Won) return;
    else if (State == NovaPoolState.Rolls) Passed = true; // or whoever comes after him would lose his turn when the balls rest
    else NovaPool_BeginTurn();
}

// The last one has gone. What the author has put on his table comes back to where it was
function NovaPool_End() {
    NovaPool_SetState(NovaPoolState.Ends);
    if (BallIs[NovaPoolGold] != NovaPoolBall.Gone) NovaPool_Sweep(NovaPoolGold);
    if (BallIs[NovaPoolWhite] == NovaPoolBall.Lies) return;
    BallX[@ NovaPoolWhite] = NovaPoolHomeX;
    BallY[@ NovaPoolWhite] = NovaPoolHomeY;
    NovaPool_Drop(NovaPoolWhite, 8);
}

// ---- Each step, a function of oNovaPool

function NovaPool_Step() {
    Time++;
    for (var i = array_length(Players) - 1; i >= 0; i--) {
        var player = Players[i];
        player.Since++;
        if (NovaPool_In(player, NovaPool_IsGone)) NovaPool_Leave(player, true);
        else if (NovaPool_In(player, NovaPool_Listen)) NovaPool_Leave(player);
    }
    switch (State) {
        case NovaPoolState.Racks: NovaPool_StepRack(); break;
        case NovaPoolState.Strikes:
            if (!Players[Turn].IsThere) Time = 0; // a finger may be quicker than he is
            if (Time >= Swings) NovaPool_Strike();
            break;
        case NovaPoolState.Rolls: if (!NovaPool_Roll() && Time > 24 && !NovaPool_Falls()) NovaPool_Rest(); break;
        case NovaPoolState.Won: Cheers++; break;
        case NovaPoolState.Dodges: NovaPool_StepDodge(); break;
        case NovaPoolState.Ends:
            BallX[@ NovaPoolWhite] += (NovaPoolHomeX - BallX[NovaPoolWhite]) * 0.13;
            BallY[@ NovaPoolWhite] += (NovaPoolHomeY - BallY[NovaPoolWhite]) * 0.13;
            if (Time >= NovaPoolAway && array_length(Leaving) == 0) instance_destroy();
            break;
    }
    NovaPool_StepBalls();
    if (State == NovaPoolState.Aims) NovaPool_FindLine();
    NovaPool_StepHeroes();
    NovaPool_Hush();
}

// One should hear the balls, so the song of the pub is softer as long as all who are in this adventure are there
function NovaPool_Hush() {
    static takes = 40;
    var to = array_length(Players) > 0 && (!NovaParty_IsOn() || NovaPartyScene_AreAllWithFirst()) ? 1 : 0;
    if (Hushed == to) return;
    Hushed = Hushed < to ? min(Hushed + 1 / takes, 1) : max(Hushed - 1 / takes, 0);
    if (oMusic.State == MusicState.Playing) _Music_SetGain(oMusic.SongPlaying_Gain);
}

function NovaPool_SongIs() { return instance_exists(oNovaPool) ? 1 - 0.6 * oNovaPool.Hushed : 1; }

function NovaPool_SetState(state) {
    State = state;
    Time = 0;
    Idle = 0;
    Drawn = 0;
    Draws = 0;
    Ready = false; // a button that is down has to be up before
}

// Somebody whom no controller moves any more, who has gone home, or whom something else has taken away. In his moment
function NovaPool_IsGone(player) {
    if (!instance_exists(player.Hero) || !NovaPool_IsHere(player)) return true;
    if (!NovaParty_IsOn()) return !global.Paused;
    with (player.Hero) return NovaParts || NovaDoes != NovaPartyDoes.Himself || NovaPartyLight_IsAway() || !global.Paused;
}

// What he presses. True if he goes. In his moment
function NovaPool_Listen(player) {
    var has_it = Players[Turn].Place == player.Place;
    if (NovaBackPressed()) {
        if (!has_it || State != NovaPoolState.Aims || Drawn == 0) return true;
        Drawn = 0; // he only takes the cue back
        Draws = 0;
        Ready = false;
        return false;
    }
    var presses = input_check_pressed(NovaVerb_Confirm);
    if (State == NovaPoolState.Won) {
        if (presses && Cheers > NovaPoolCheers) NovaPool_Rack();
        return false;
    }
    if (has_it && State == NovaPoolState.Places) NovaPool_Place();
    else if (has_it && State == NovaPoolState.Aims) NovaPool_Aim(player);
    else if (presses && player.Knock == 0) player.Knock = NovaPoolKnock; // that is how one claps with a cue in his hand
    return false;
}

// ---- A round

// The balls of all who play, and the golden one in their middle
function NovaPool_Rack() {
    NovaPool_SetState(NovaPoolState.Racks);
    Struck = 0;
    Cheers = 0;
    Winner = -1;
    Passed = false;
    Rounds++;
    if (Turn >= array_length(Players)) Turn = 0;
    for (var i = 0; i < array_length(Players); i++) Players[i].Waits = false;
    Best = beyond_party_apart() ? 0 : NovaScores_Read()[NovaPoolScore];
    NovaPool_LayRack();
}

function NovaPool_StepRack() {
    if (Time < NovaPool_RackTime()) return;
    NovaPool_BeginTurn();
}

// It is the turn of whoever plays now
function NovaPool_BeginTurn() {
    for (var i = 0; i < array_length(Players); i++) if (Players[i].Waits) {
        Players[i].Waits = false;
        NovaPool_AddBalls(Players[i].Place);
    }
    Passed = false;
    if (BallIs[NovaPoolWhite] != NovaPoolBall.Lies) {
        NovaPool_SetState(NovaPoolState.Places);
        NovaPool_TakeWhite();
        return;
    }
    NovaPool_SetState(NovaPoolState.Aims);
    NovaPool_LookAtOwn();
}

function NovaPool_GiveTable() {
    Turn = (Turn + 1) mod array_length(Players);
    NovaPool_BeginTurn();
}

// All of them rest
function NovaPool_Rest() {
    var place = Players[Turn].Place, own = 0, count = array_length(Fell), white = false, gold = false, last = -1;
    for (var i = 0; i < count; i++) {
        last = Fell[i];
        if (last == NovaPoolWhite) white = true;
        else if (last == NovaPoolGold) gold = true;
        else if (BallOf[last] == place) own++;
    }
    // Whoever had it has gone meanwhile, and with him all that he did
    if (Passed) {
        if (gold) NovaPool_PutBack();
        return NovaPool_BeginTurn();
    }
    if (gold && !white && NovaPool_LeftOf(place) == 0 && (own == 0 || last == NovaPoolGold)) return NovaPool_Win(place);
    if (gold) NovaPool_PutBack(); // too early
    if (own > 0 && !white && !gold) NovaPool_BeginTurn();
    else NovaPool_GiveTable();
}

function NovaPool_Win(place) {
    NovaPool_SetState(NovaPoolState.Won);
    Winner = place;
    BallIs[@ NovaPoolGold] = NovaPoolBall.Held;
    if (array_length(Players) == 1) NovaPool_Keep(Struck);
    audio_play_sound(Sound_NovaPool_Won, 1, false);
    // The next round begins with whoever comes after him
    Turn = (Turn + 1) mod array_length(Players);
}

// ---- What he does with the ball and with the cue. In his moment

// How far the thumb pushes, to the east and to the south
function NovaPool_Thumb() {
    ThumbX = input_value("right") - input_value("left");
    ThumbY = input_value("down") - input_value("up");
    var far = ThumbX * ThumbX + ThumbY * ThumbY;
    if (far < 0.04) {
        ThumbX = 0;
        ThumbY = 0;
        Held = 0;
        return false;
    }
    if (far > 1) {
        far = sqrt(far);
        ThumbX /= far;
        ThumbY /= far;
    }
    Held++;
    Idle = 0;
    return true;
}

// He has the white one in his hand
function NovaPool_Place() {
    if (NovaPool_WaitsTooLong()) return;
    var pull = NovaPool_Pull();
    if (pull != undefined) {
        if (!Pulls) {
            Pulls = true;
            PullX = BallX[NovaPoolWhite];
            PullY = BallY[NovaPoolWhite];
        }
        NovaPool_MoveWhite(PullX + pull[0] * NovaPoolLong, PullY + pull[1] * NovaPoolLong);
        Idle = 0;
        return;
    }
    if (NovaPool_Thumb()) {
        var quick = 0.08 + 0.004 * min(Held, 60);
        NovaPool_MoveWhite(BallX[NovaPoolWhite] + ThumbX * quick, BallY[NovaPoolWhite] + ThumbY * quick);
    }
    var is_let_go = Pulls;
    Pulls = false;
    if (!input_check(NovaVerb_Confirm)) Ready = true;
    if (!is_let_go && !(Ready && input_check_pressed(NovaVerb_Confirm))) return;
    BallIs[@ NovaPoolWhite] = NovaPoolBall.Lies;
    audio_play_sound(Sound_NovaPool_Put, 1, false, 0.6);
    NovaPool_BeginTurn();
}

// The end of the line goes where the thumb pushes, a little for a tap and quicker the longer it is held. As long as it touches a ball it goes slowly
function NovaPool_Aim(player) {
    if (NovaPool_WaitsTooLong()) return;
    var pull = NovaPool_Pull();
    if (pull != undefined) {
        // A finger shows both at once: away from it, and as hard as it is far
        static touch = 0.07;
        var far = sqrt(pull[0] * pull[0] + pull[1] * pull[1]);
        Pulls = true;
        Idle = 0;
        Drawn = clamp((far - touch) / (1 - touch), 0, 1);
        if (far < touch) return;
        AimX = -pull[0] / far;
        AimY = -pull[1] / far;
        return;
    }
    if (Pulls) {
        Pulls = false;
        if (Drawn > 0) NovaPool_Swing();
        return;
    }
    if (NovaPool_Thumb()) {
        var turns = ThumbY * AimX - ThumbX * AimY;
        if (abs(turns) < 0.05 && ThumbX * AimX + ThumbY * AimY < 0) turns = 0.5; // exactly the other way
        var part = min(Held / 44, 1), quick = 0.0022 + 0.043 * part * part;
        if (LineBall >= 0) quick *= 0.4;
        if (Drawn > 0) quick *= 0.4;
        NovaPool_Turn(turns * quick);
    }
    if (input_check(NovaVerb_Confirm)) {
        if (!Ready) return;
        Idle = 0;
        if (!player.IsThere) return;
        Draws++;
        Drawn = min(Draws / NovaPoolDraws, 1);
        return;
    }
    if (Draws >= NovaPoolLeast) return NovaPool_Swing();
    Ready = true;
    Drawn = 0;
    Draws = 0;
}

function NovaPool_Turn(much) {
    var x1 = AimX - AimY * much, y1 = AimY + AimX * much, size = sqrt(x1 * x1 + y1 * y1);
    AimX = x1 / size;
    AimY = y1 / size;
}

// Others would like to play, too
function NovaPool_WaitsTooLong() {
    if (++Idle < NovaPoolPatience || array_length(Players) < 2) return false;
    if (State == NovaPoolState.Places) BallIs[@ NovaPoolWhite] = NovaPoolBall.Gone; // it goes from hand to hand
    NovaPool_GiveTable();
    return true;
}

// He has let the cue go. It takes a few steps to the ball, and fewer the harder that is
function NovaPool_Swing() {
    var drawn = Drawn;
    if (NovaPool_StepsAside()) return;
    NovaPool_SetState(NovaPoolState.Strikes);
    Drawn = drawn;
    Swings = 6 - round(3 * drawn);
}

function NovaPool_Strike() {
    var hard = NovaPoolMost * (0.10 + 0.32 * Drawn + 0.58 * Drawn * Drawn);
    Power = Drawn;
    Struck++;
    Fell = [];
    BallAcross[@ NovaPoolWhite] = AimX * hard;
    BallDown[@ NovaPoolWhite] = AimY * hard;
    State = NovaPoolState.Rolls;
    Time = 0;
    audio_play_sound(Sound_NovaPool_Stroke, 1, false, 0.35 + 0.65 * Power, 0, 0.94 + 0.1 * Power);
    NovaPool_In(Players[Turn], function(player) { NovaPulse(0.15 + 0.5 * Power, 0.2); });
}

// Whoever plays a third round has it once: the white one steps out of the way of a hard stroke, and comes back when the cue is gone. That stroke does not count
function NovaPool_StepsAside() {
    static aside = 3.3;
    if (Tired || Rounds < NovaPoolTired || Struck < 2 || Drawn < 0.55) return false;
    var home_x = BallX[NovaPoolWhite], home_y = BallY[NovaPoolWhite], ahead_x = LineX - home_x, ahead_y = LineY - home_y, edge = NovaPoolHalf + 0.1;
    if (ahead_x * ahead_x + ahead_y * ahead_y < 25) return false; // the cue goes where it was
    for (var side = -1; side <= 1; side += 2) {
        var across = home_x - AimY * side * aside, down = home_y + AimX * side * aside;
        if (across < edge || across > NovaPoolWide - edge || down < edge || down > NovaPoolLong - edge) continue;
        if (!NovaPool_IsFree(across, down, NovaPoolWhite) || !NovaPool_IsFree((across + home_x) / 2, (down + home_y) / 2, NovaPoolWhite)) continue;
        var drawn = Drawn;
        Tired = true;
        PullX = across;
        PullY = down;
        CueX = home_x;
        CueY = home_y;
        NovaPool_SetState(NovaPoolState.Dodges);
        Drawn = drawn;
        return true;
    }
    return false;
}

function NovaPool_StepDodge() {
    static goes = 8, stays = 58, comes = 92;
    var part = Time < goes ? Time / goes : Time < stays ? 1 : max(1 - (Time - stays) / (comes - stays), 0);
    part = part * part * (3 - 2 * part);
    BallX[@ NovaPoolWhite] = CueX + (PullX - CueX) * part;
    BallY[@ NovaPoolWhite] = CueY + (PullY - CueY) * part;
    if (Time == 5) audio_play_sound(Sound_Sword1, 1, false, 0.4, 0, 1.2);
    for (var i = 0; i < array_length(Players); i++) if (i != Turn && (Time == 24 + 5 * i || Time == 46 + 5 * i)) Players[i].Knock = NovaPoolKnock; // they have seen it
    if (Time < comes + 6) return;
    BallX[@ NovaPoolWhite] = CueX;
    BallY[@ NovaPoolWhite] = CueY;
    NovaPool_SetState(NovaPoolState.Aims);
}

// To begin with the cue looks at the nearest of the balls that he should hit. So nobody has to ask which ones are his
function NovaPool_LookAtOwn() {
    var place = Players[Turn].Place, wanted = NovaPool_LeftOf(place) > 0 ? place : -2, best = 100000, from_x = BallX[NovaPoolWhite], from_y = BallY[NovaPoolWhite];
    for (var i = 1; i < array_length(BallOf); i++) {
        if (BallIs[i] != NovaPoolBall.Lies || (wanted == -2 ? i != NovaPoolGold : BallOf[i] != wanted)) continue;
        var across = BallX[i] - from_x, down = BallY[i] - from_y, far = across * across + down * down;
        if (far >= best || far == 0) continue;
        best = far;
        far = sqrt(far);
        AimX = across / far;
        AimY = down / far;
    }
}

// The best round of somebody who plays alone: so few strokes. It stands beside the scores of the machines, on the device of whoever has played it
#macro NovaPoolScore 3
function NovaPool_Keep(strokes) {
    if (!NovaPartyWire_IsHere()) return;
    var scores = NovaScores_Read();
    if (scores[NovaPoolScore] > 0 && scores[NovaPoolScore] <= strokes) return;
    scores[NovaPoolScore] = strokes;
    if (!beyond_party_apart()) Best = strokes;
    var packed = EncodeDataToBuffer(scores);
    NovaArchive_Write(USERSFILE, packed, XZIPFILE_ARCADES);
    buffer_delete(packed);
}
