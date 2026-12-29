// Where everybody stands around the pool table, and what he does with his cue (NovaPool.gml). They walk on a track around it: `At` is so many pixels from where that begins in the
// north-west, first to the east, and `AsideX` and `AsideY` is how far beside it somebody is. Its corners are cut off. All of this is only to be looked at, but for one thing: nobody strikes
// before he stands behind his cue.
//
// Places are those of the cloth here as well, and of a hero that of his feet. His hands are seen `NovaPoolHands` pixels further north, so there he holds the cue.

#macro NovaPoolClothX 4.5   // where the cloth begins in the author's picture of the table
#macro NovaPoolClothY 8.3
#macro NovaPoolTrack 157.44 // how long the track is
#macro NovaPoolPace 2.4     // pixels in a step: he does not let them wait
#macro NovaPoolHands 4.5
#macro NovaPoolHides 25     // so far behind the white ball his head does not hide it
#macro NovaPoolBeside 6     // his right hand is so far from his middle
#macro NovaPoolKnock 18     // steps of a cue that somebody knocks on the floor
#macro NovaPoolRoom 30      // that whoever waits leaves to whoever plays

function NovaPool_TakeCue(player) {
    var across = player.FromX - x - NovaPoolClothX, down = player.FromY - y - NovaPoolClothY;
    player.At = NovaPool_NearestOnTrack(across, down);
    player.Spot = -1;
    player.Knock = 0;
    player.Cue = 0;
    player.Waits = Struck > 0;
    var stands = NovaPool_OnTrack(player.At);
    player.AsideX = across - stands[0];
    player.AsideY = down - stands[1];
    player.GoalAt = player.At;
    player.GoalX = 0;
    player.GoalY = 0;
}

// ---- The track

// Its eight sides, each with where it begins and ends, and how far that is along it
function NovaPool_TrackSides() {
    static sides = [
        [-2.9, -7.4, 21.9, -7.4, 0, 24.8], [21.9, -7.4, 29.9, 0.6, 24.8, 11.31], [29.9, 0.6, 29.9, 31.9, 36.11, 31.3], [29.9, 31.9, 21.9, 39.9, 67.41, 11.31],
        [21.9, 39.9, -2.9, 39.9, 78.72, 24.8], [-2.9, 39.9, -10.9, 31.9, 103.52, 11.31], [-10.9, 31.9, -10.9, 0.6, 114.83, 31.3], [-10.9, 0.6, -2.9, -7.4, 146.13, 11.31]];
    return sides;
}

function NovaPool_OnTrack(at) {
    var sides = NovaPool_TrackSides(), i = 7;
    while (i > 0 && at < sides[i][4]) i--;
    var side = sides[i], part = min((at - side[4]) / side[5], 1);
    return [side[0] + (side[2] - side[0]) * part, side[1] + (side[3] - side[1]) * part];
}

function NovaPool_NearestOnTrack(across, down) {
    var sides = NovaPool_TrackSides(), best = 1000000, at = 0;
    for (var i = 0; i < 8; i++) {
        var side = sides[i], dx = side[2] - side[0], dy = side[3] - side[1], part = clamp(((across - side[0]) * dx + (down - side[1]) * dy) / (dx * dx + dy * dy), 0, 1);
        var off_x = side[0] + dx * part - across, off_y = side[1] + dy * part - down, far = off_x * off_x + off_y * off_y;
        if (far >= best) continue;
        best = far;
        at = side[4] + side[5] * part;
    }
    return at;
}

// Where somebody who looks along the cue from behind that ball comes to it: [at, how far that is]. The ball is within it, so there is one such place
function NovaPool_TrackBehind(across, down, way_x, way_y) {
    var sides = NovaPool_TrackSides();
    for (var i = 0; i < 8; i++) {
        var side = sides[i], dx = side[2] - side[0], dy = side[3] - side[1], whole = way_x * dy - way_y * dx;
        if (whole <= 0) continue; // that one lies before him
        var from_x = side[0] - across, from_y = side[1] - down, far = (from_x * dy - from_y * dx) / whole, part = (from_x * way_y - from_y * way_x) / whole;
        if (far >= 0 && part >= 0 && part <= 1) return [side[4] + side[5] * part, far];
    }
    return [NovaPool_NearestOnTrack(across + 40 * way_x, down + 40 * way_y), 20];
}

// From one place on it to another the shorter way around, less than zero if that is to the west
function NovaPool_WayOnTrack(from, to) {
    var way = to - from;
    if (way > NovaPoolTrack / 2) way -= NovaPoolTrack;
    if (way < -NovaPoolTrack / 2) way += NovaPoolTrack;
    return way;
}

// ---- Each step

function NovaPool_StepHeroes() {
    for (var i = 0; i < array_length(Players); i++) {
        var player = Players[i];
        if (State == NovaPoolState.Won && player.Place == Winner) NovaPool_StandBefore(player);
        else if (i == Turn && State != NovaPoolState.Won) NovaPool_StandBehind(player);
        else NovaPool_StandAside(player);
        NovaPool_Walk(player);
        NovaPool_Carry(player, i == Turn);
        NovaPool_ShowPlayer(player);
    }
    NovaPlay_Back(NovaPool_WalkBack);
    NovaPool_MoveCue();
}

function NovaPool_WalkBack(player) {
    var across = player.FromX - x - NovaPoolClothX, down = player.FromY - y - NovaPoolClothY;
    player.GoalAt = NovaPool_NearestOnTrack(across, down);
    var stands = NovaPool_OnTrack(player.GoalAt);
    player.GoalX = across - stands[0];
    player.GoalY = down - stands[1];
    NovaPool_Walk(player);
    if (!player.IsThere) NovaPool_ShowPlayer(player);
}

// Whose turn it is looks along his cue. If he stands south of the ball he steps back so far that one sees it over his cap
function NovaPool_StandBehind(player) {
    player.Spot = -1;
    if (State == NovaPoolState.Rolls && Time > 30) return; // he looks after them from where he stands
    var across = BallX[NovaPoolWhite], down = BallY[NovaPoolWhite], way_x = -AimX, way_y = -AimY;
    if (State == NovaPoolState.Strikes || State == NovaPoolState.Rolls || State == NovaPoolState.Dodges) {
        across = CueX;
        down = CueY;
    } else if (State != NovaPoolState.Aims) {
        // He has it in his hand, or waits for the rack: at the nearer of the long sides
        way_x = player.At > 24 && player.At < 91 ? 1 : -1;
        way_y = 0;
    }
    var stands = NovaPool_TrackBehind(across, down + NovaPoolHands, way_x, way_y), far = stands[1], more = 0;
    if (way_y > 0.3) {
        var beside = abs(way_x) * far, least = (NovaPoolHides - NovaPoolHands) / way_y;
        if (beside < 10 && far < least) more = min(least, abs(way_x) < 0.05 ? least : 10 / abs(way_x)) - far;
    }
    player.GoalAt = stands[0];
    // From the south and from the north one would see the end of it before his face or not at all, so he stands a step to its left there: it lies in his right hand
    player.GoalX = way_x * more - NovaPoolBeside * way_y;
    player.GoalY = way_y * more;
}

// Whoever has won comes before the table and turns around: so one sees the golden ball in his hand before the cloth, below the lamp
function NovaPool_StandBefore(player) {
    static middle = 91.12;
    player.Spot = -1;
    player.GoalAt = middle;
    player.GoalX = -NovaPoolBeside;
    player.GoalY = 1;
}

// Everybody else leaves him room, and stays where he is as long as there is enough of it
function NovaPool_StandAside(player) {
    // Along the track, and beside it. West of the table and before it there is a floor, behind it and to the east only a step to the wall
    static spots = [[121, -4, 0], [140, -4, 0], [109, -3, 13], [73, 3, 13], [44, 1.5, 0], [61, 1.5, 0], [12.4, 0, -1]];
    if (player.Spot >= 0 && NovaPool_RoomAt(player, spots[player.Spot]) >= (State == NovaPoolState.Aims ? NovaPoolRoom - 8 : NovaPoolRoom)) return;
    var best = -1, much = -1;
    for (var i = 0; i < array_length(spots); i++) {
        // Not further than he has to, but rather around the table than beside whoever plays
        var there = min(NovaPool_RoomAt(player, spots[i]), NovaPoolRoom + 6) * 3 - abs(NovaPool_WayOnTrack(player.At, spots[i][0])) * 0.4 - i;
        if (there <= much && best >= 0) continue;
        much = there;
        best = i;
    }
    player.Spot = best;
    player.GoalAt = spots[best][0];
    player.GoalX = spots[best][1];
    player.GoalY = spots[best][2];
}

// How far such a place is from where the others stand or go to. `but` is whoever asks
function NovaPool_RoomAt(but, spot) {
    var here = NovaPool_OnTrack(spot[0]), least = 1000;
    for (var i = 0; i < array_length(Players); i++) {
        var player = Players[i];
        if (player.Place == but.Place) continue;
        var there = NovaPool_OnTrack(player.GoalAt), dx = there[0] + player.GoalX - here[0] - spot[1], dy = there[1] + player.GoalY - here[1] - spot[2], far = sqrt(dx * dx + dy * dy);
        // Two who wait may stand closer to each other than to him
        least = min(least, (State == NovaPoolState.Won ? player.Place == Winner : i == Turn) ? far : far + 12);
    }
    return least;
}

function NovaPool_Walk(player) {
    var way = NovaPool_WayOnTrack(player.At, player.GoalAt);
    player.At += clamp(way, -NovaPoolPace, NovaPoolPace);
    if (player.At < 0) player.At += NovaPoolTrack;
    if (player.At >= NovaPoolTrack) player.At -= NovaPoolTrack;
    NovaPlay_Walk(player);
    player.IsThere = abs(way) <= NovaPoolPace && player.IsThere;
    if (player.Knock > 0 && --player.Knock == NovaPoolKnock - 8) NovaPool_Hear(Sound_NovaPool_Knock, 0.55, 0.94 + 0.04 * player.Place);
}

// The cue comes down to the ball when he stands there, and goes up again after the stroke
function NovaPool_Carry(player, has_it) {
    var aims = has_it && player.IsThere && (State == NovaPoolState.Aims || State == NovaPoolState.Strikes || State == NovaPoolState.Dodges || (State == NovaPoolState.Rolls && Time < 34));
    player.Cue = clamp(player.Cue + (aims ? 0.12 : -0.1), 0, 1);
    if (State != NovaPoolState.Won) return;
    player.Cue = 0;
    if (player.Place != Winner && Time < 110 && Time mod 32 == 4 + 7 * player.Place) player.Knock = NovaPoolKnock;
}

// How far its tip is behind the middle of the ball: a little, further the more it is drawn back, and past it after the stroke
function NovaPool_MoveCue() {
    static rests = 1.9, back = 6.5;
    if (State == NovaPoolState.Aims) {
        CueX = BallX[NovaPoolWhite];
        CueY = BallY[NovaPoolWhite];
        Tip += (rests + back * Drawn - Tip) * 0.4;
    } else if (State == NovaPoolState.Strikes) {
        if (Time > 0) Tip = NovaPoolHalf + (rests + back * Drawn - NovaPoolHalf) * max(1 - Time / Swings, 0);
    } else if (State == NovaPoolState.Rolls) {
        var past = NovaPoolHalf - 1 - 3 * Power;
        Tip = Time < 6 ? NovaPoolHalf + (past - NovaPoolHalf) * Time / 6 : past;
    } else if (State == NovaPoolState.Dodges) {
        // Through where it was, and after a while back
        if (Time < 6) Tip = -2.4 + (rests + back * Drawn + 2.4) * (1 - Time / 6);
        else if (Time > 38) Tip += (rests + 2 - Tip) * 0.12;
    } else Tip = rests;
}

// ---- What one sees of him

function NovaPool_ShowPlayer(player) {
    var stands = NovaPool_OnTrack(player.At), hero = player.Hero, new_x = x + NovaPoolClothX + stands[0] + player.AsideX, new_y = y + NovaPoolClothY + stands[1] + player.AsideY;
    if (!instance_exists(hero)) return;
    var wins = State == NovaPoolState.Won && player.Place == Winner && player.IsThere;
    NovaPlay_ShowPlayer(player, new_x, new_y, NovaPool_LooksFrom(player.At), player.Cue > 0.5, State == NovaPoolState.Aims ? 0 : 2, wins);
    if (wins) {
        BallX[@ NovaPoolGold] = new_x + 6 - x - NovaPoolClothX; // in the hand that he raises
        BallY[@ NovaPoolGold] = new_y - y - NovaPoolClothY;
        BallUp[@ NovaPoolGold] = 22;
    }
}

// To the table
function NovaPool_LooksFrom(at) {
    if (at < 30 || at > 152) return DOWN;
    return at < 73 ? LEFT : at < 109 ? UP : RIGHT;
}
