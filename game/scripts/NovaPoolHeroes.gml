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

function NovaPool_NewPlayer(hero, place) {
    var across = hero.x - x - NovaPoolClothX, down = hero.y - y - NovaPoolClothY;
    var player = {Place: place, Hero: hero, FromX: across, FromY: down, At: NovaPool_NearestOnTrack(across, down), AsideX: 0, AsideY: 0, GoalAt: 0, GoalX: 0, GoalY: 0, Spot: -1,
        IsThere: false, Walked: 0, Pace: 0, Knock: 0, Cue: 0, Leaves: 0, Waits: Struck > 0, Since: 0, ShownX: hero.x, ShownY: hero.y};
    var stands = NovaPool_OnTrack(player.At);
    player.AsideX = across - stands[0];
    player.AsideY = down - stands[1];
    player.GoalAt = player.At;
    return player;
}

// Whether he has put his shield away for one, or is on his way back from the table. A function of oLink
function NovaPool_HoldsCue() {
    var hero = id;
    with (oNovaPool) {
        for (var i = 0; i < array_length(Players); i++) if (Players[i].Hero == hero) return true;
        for (var i = 0; i < array_length(Leaving); i++) if (Leaving[i].Hero == hero) return true;
    }
    return false;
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
    for (var i = array_length(Leaving) - 1; i >= 0; i--) {
        var player = Leaving[i];
        if (player.Leaves++ < 90 && instance_exists(player.Hero)) {
            NovaPool_StandWhereHeWas(player);
            NovaPool_Walk(player);
            if (!player.IsThere) {
                NovaPool_ShowPlayer(player);
                continue;
            }
        }
        array_delete(Leaving, i, 1);
        NovaPool_In(player, NovaPool_Release);
    }
    NovaPool_MoveCue();
}

// He is back where he came from, and does what he likes. In his moment
function NovaPool_Release(player) {
    if (!instance_exists(player.Hero)) return;
    var is_here = NovaPool_IsHere(player);
    with (player.Hero) {
        if (!global.Paused) return; // something else has him already
        if (is_here) {
            x = other.x + NovaPoolClothX + player.FromX;
            y = other.y + NovaPoolClothY + player.FromY;
        }
        UpdateState(LinkState.Standing);
        image_index = 0; // that of his walk is not one of his shield's
    }
    global.Paused = false;
    input_clear_momentary(true);
}

// Whether he still stands where this has put him, or something has taken him elsewhere
function NovaPool_IsHere(player) { return abs(player.Hero.x - player.ShownX) + abs(player.Hero.y - player.ShownY) < 8; }

function NovaPool_StandWhereHeWas(player) {
    player.GoalAt = NovaPool_NearestOnTrack(player.FromX, player.FromY);
    var stands = NovaPool_OnTrack(player.GoalAt);
    player.GoalX = player.FromX - stands[0];
    player.GoalY = player.FromY - stands[1];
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
    var way = NovaPool_WayOnTrack(player.At, player.GoalAt), dx = player.GoalX - player.AsideX, dy = player.GoalY - player.AsideY, beside = sqrt(dx * dx + dy * dy);
    player.At += clamp(way, -NovaPoolPace, NovaPoolPace);
    if (player.At < 0) player.At += NovaPoolTrack;
    if (player.At >= NovaPoolTrack) player.At -= NovaPoolTrack;
    if (beside > 1.4) {
        dx *= 1.4 / beside;
        dy *= 1.4 / beside;
    }
    player.AsideX += dx;
    player.AsideY += dy;
    player.IsThere = abs(way) <= NovaPoolPace && beside <= 1.4;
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
    var dx = new_x - hero.x, dy = new_y - hero.y, pace = sqrt(dx * dx + dy * dy), plays = player.Cue > 0.5, wins = State == NovaPoolState.Won && player.Place == Winner && player.IsThere;
    player.ShownX = new_x;
    player.ShownY = new_y;
    player.Pace += (pace - player.Pace) * 0.3;
    player.Walked += pace;
    var looks = NovaPool_LooksFrom(player.At), leans = !plays ? 0 : State == NovaPoolState.Aims ? 0 : 2;
    with (hero) {
        x = new_x;
        y = new_y;
        if (player.Pace > 0.9 && !plays) {
            Facing = abs(dx) > abs(dy) ? (dx > 0 ? RIGHT : LEFT) : (dy > 0 ? DOWN : UP);
            sprite_index = Facing == LEFT ? global.LinkSpr_Walk_Left : Facing == RIGHT ? global.LinkSpr_Walk_Right : Facing == UP ? global.LinkSpr_Walk_Up : global.LinkSpr_Walk_Down;
            image_index = floor(player.Walked / 4.2) mod image_number;
        } else if (wins) {
            Facing = DOWN;
            sprite_index = global.LinkSpr_HoldingItem;
            image_index = 0;
        } else {
            Facing = looks;
            if (plays) sprite_index = looks == LEFT ? global.LinkSpr_Push_Left : looks == RIGHT ? global.LinkSpr_Push_Right : looks == UP ? global.LinkSpr_Push_Up : global.LinkSpr_Push_Down;
            else sprite_index = looks == LEFT ? global.LinkSpr_Stand_Left : looks == RIGHT ? global.LinkSpr_Stand_Right : looks == UP ? global.LinkSpr_Stand_Up : global.LinkSpr_Stand_Down;
            image_index = leans;
        }
    }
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
