// How the balls of the pool table roll, meet and fall (NovaPool.gml). A ball that is struck slides first and rolls soon, and one that has met another goes on with what is left of its roll,
// as real ones do. Only + - * / and sqrt, which are the same on every chip.

#macro NovaPoolWide 19       // of the cloth between the cushions,
#macro NovaPoolLong 29
#macro NovaPoolHalf 1.05     // and half of a ball
#macro NovaPoolMost 2        // pixels in a step: the hardest stroke

#macro NovaPoolCorner 2.6    // so far from a corner the cushions end, and from the middle of the long sides
#macro NovaPoolMiddle 1.95
#macro NovaPoolIntoCorner 1.6 // how near a ball comes to the middle of a hole before it falls
#macro NovaPoolIntoMiddle 1.4

#macro NovaPoolRail 2.55     // where the sunk ones lie on the wood, so far beside the cloth,
#macro NovaPoolRailHigh 1.7  // and so high over it
#macro NovaPoolSinks 14      // steps in which one is gone in its hole,
#macro NovaPoolReturns 34    // until it comes out at the rail,
#macro NovaPoolRises 10      // and in which it does

#macro NovaPoolHomeX 5.5     // where the author has put the white one
#macro NovaPoolHomeY 20.5

enum NovaPoolBall { Lies, Drops, Falls, Down, Carried, Held, Gone }

// The white one, the golden one, and those of all who play, one after the other
function NovaPool_LayRack() {
    // For one, two, three and four of them: which place in the rows is whose, the golden one first. A row is a ball's width beside the last one, and stands between its balls
    static racks = [
        [[2, 0], [0, 0], [1, -0.5], [1, 0.5]],
        [[1, 0], [0, -0.5], [0, 0.5], [1, 1], [2, 0.5], [2, -0.5], [1, -1]],
        [[2, 0], [0, 0], [1, -0.5], [1, 0.5], [2, 1], [2, -1], [3, -1.5], [3, 1.5], [3, -0.5], [3, 0.5]],
        [[2, 0], [0, 0], [1, -0.5], [1, 0.5], [2, 1], [2, -1], [3, -1.5], [3, 1.5], [3, -0.5], [3, 0.5], [4, 0], [4, -1], [4, 1]]
    ];
    static front = 9.6, wide = 2.14, deep = 1.853; // where the first row lies, and from one ball and from one row to the next
    var count = array_length(Players), rack = racks[count - 1];
    NovaPool_ClearBalls();
    // The author has put the white one there. From the second round on it takes turns with the other side
    NovaPool_AddBall(NovaPoolNobodys, Rounds mod 2 == 1 ? NovaPoolHomeX : NovaPoolWide - NovaPoolHomeX, NovaPoolHomeY);
    for (var i = 0; i < array_length(rack); i++) {
        // A rack is never quite even, and never twice the same
        var slack = 0.004 * ((i * 7 + Rounds * 5) mod 11 - 5);
        var ball = NovaPool_AddBall(i == 0 ? NovaPoolNobodys : Players[(i - 1 + Rounds) mod count].Place, NovaPoolWide / 2 + rack[i][1] * wide + slack, front - rack[i][0] * deep);
        NovaPool_Drop(ball, 6 + 4 * i + NovaPool_RackComes());
    }
}

function NovaPool_RackTime() { return 6 + 4 * array_length(BallX) + 34 + NovaPool_RackComes(); }

// The first time it has to come from where the author has put it
function NovaPool_RackComes() { return Rounds == 1 ? 14 : 0; }

function NovaPool_ClearBalls() {
    BallX = [];
    BallY = [];
    BallAcross = [];  // how fast it is, to the east
    BallDown = [];    // and to the south,
    BallRollX = [];   // and how fast it would be if it only rolled
    BallRollY = [];
    BallOf = [];      // whose place it belongs to
    BallIs = [];
    BallUp = [];      // over the cloth
    BallTime = [];    // steps since it fell, or until it drops
    Fell = [];
}

function NovaPool_AddBall(place, across, down) {
    array_push(BallX, across);
    array_push(BallY, down);
    array_push(BallAcross, 0);
    array_push(BallDown, 0);
    array_push(BallRollX, 0);
    array_push(BallRollY, 0);
    array_push(BallOf, place);
    array_push(BallIs, NovaPoolBall.Lies);
    array_push(BallUp, 0);
    array_push(BallTime, 0);
    return array_length(BallX) - 1;
}

// Somebody puts it there from above, after so many steps
function NovaPool_Drop(ball, after) {
    BallIs[@ ball] = NovaPoolBall.Drops;
    BallTime[@ ball] = -after;
    BallUp[@ ball] = 1000; // nobody sees it yet
}

// Three more for somebody who comes while the others play already
function NovaPool_AddBalls(place) {
    static spots = [[9.5, 5], [5, 7.5], [14, 7.5], [9.5, 10], [5, 3], [14, 3], [5, 12], [14, 12], [9.5, 14.5], [4, 17], [15, 17], [9.5, 19], [3, 24], [16, 24], [9.5, 24], [9.5, 27]];
    var added = 0;
    for (var i = 0; i < array_length(spots) && added < NovaPoolBalls; i++) {
        if (!NovaPool_IsFree(spots[i][0], spots[i][1], -1)) continue;
        NovaPool_Drop(NovaPool_AddBall(place, spots[i][0], spots[i][1]), 4 + 6 * added++);
    }
}

function NovaPool_LeftOf(place) {
    var left = 0;
    for (var i = NovaPoolGold + 1; i < array_length(BallOf); i++) if (BallOf[i] == place && (BallIs[i] == NovaPoolBall.Lies || BallIs[i] == NovaPoolBall.Drops)) left++;
    return left;
}

// Whether none but this one lies in the way there
function NovaPool_IsFree(across, down, but) {
    for (var i = 0; i < array_length(BallX); i++) {
        if (i == but || (BallIs[i] != NovaPoolBall.Lies && BallIs[i] != NovaPoolBall.Drops)) continue;
        var dx = BallX[i] - across, dy = BallY[i] - down;
        if (dx * dx + dy * dy < 4.1 * NovaPoolHalf * NovaPoolHalf) return false;
    }
    return true;
}

// The golden one comes back to where it began, or as near as there is room
function NovaPool_PutBack() {
    var down = 5.9;
    while (down < NovaPoolLong - 2 && !NovaPool_IsFree(NovaPoolWide / 2, down, NovaPoolGold)) down += 0.35;
    BallX[@ NovaPoolGold] = NovaPoolWide / 2;
    BallY[@ NovaPoolGold] = down;
    NovaPool_Drop(NovaPoolGold, 8);
}

function NovaPool_TakeWhite() {
    BallIs[@ NovaPoolWhite] = NovaPoolBall.Carried;
    BallX[@ NovaPoolWhite] = NovaPoolWide / 2;
    BallY[@ NovaPoolWhite] = 21.5;
    BallUp[@ NovaPoolWhite] = 3;
    NovaPool_MoveWhite(NovaPoolWide / 2, 21.5);
}

// It lies beside the others and not on them: they push it aside, or it stays where it is
function NovaPool_MoveWhite(across, down) {
    var least = 2 * NovaPoolHalf + 0.06, edge = NovaPoolHalf + 0.05;
    for (var again = 0; again < 4; again++) {
        across = clamp(across, edge, NovaPoolWide - edge);
        down = clamp(down, edge, NovaPoolLong - edge);
        for (var i = 1; i < array_length(BallX); i++) {
            if (BallIs[i] != NovaPoolBall.Lies && BallIs[i] != NovaPoolBall.Drops) continue;
            var dx = across - BallX[i], dy = down - BallY[i], far = dx * dx + dy * dy;
            if (far >= least * least) continue;
            far = sqrt(far);
            if (far < 0.01) {
                dy = 1;
                far = 1;
            }
            across = BallX[i] + dx / far * least;
            down = BallY[i] + dy / far * least;
        }
    }
    across = clamp(across, edge, NovaPoolWide - edge);
    down = clamp(down, edge, NovaPoolLong - edge);
    if (!NovaPool_IsFree(across, down, NovaPoolWhite)) return;
    BallX[@ NovaPoolWhite] = across;
    BallY[@ NovaPoolWhite] = down;
}

// ---- One step of them

// All that does not roll: what drops into the rack, what sinks into a hole and comes out at the rail
function NovaPool_StepBalls() {
    for (var i = 0; i < array_length(BallX); i++) {
        switch (BallIs[i]) {
            case NovaPoolBall.Drops:
                var time = ++BallTime[@ i];
                if (time < 0) break;
                // It falls from a hand's height, and jumps once a little
                BallUp[@ i] = time < 9 ? 7 * (1 - time * time / 81) : time < 15 ? 0.09 * (time - 9) * (15 - time) : 0;
                if (time == 9) NovaPool_Hear(i <= 2 ? Sound_NovaPool_Put : Sound_NovaPool_Click, 0.35, 0.92 + 0.03 * (i mod 4));
                if (time >= 15) BallIs[@ i] = NovaPoolBall.Lies;
                break;
            case NovaPoolBall.Falls:
                var sinks = ++BallTime[@ i];
                BallX[@ i] += (BallRollX[i] - BallX[i]) * 0.3;
                BallY[@ i] += (BallRollY[i] - BallY[i]) * 0.3;
                BallUp[@ i] = -5 * min(sinks * sinks / (NovaPoolSinks * NovaPoolSinks), 1);
                if (sinks < NovaPoolReturns) break;
                NovaPool_ComeOut(i);
                break;
            case NovaPoolBall.Down: BallTime[@ i] = min(BallTime[i] + 1, NovaPoolRises); break;
            case NovaPoolBall.Lies: BallUp[@ i] = max(BallUp[i] - 0.5, 0); break;
        }
    }
}

// Whether one of them is still on its way through the table. The white one and the golden one don't come out by themselves
function NovaPool_Falls() {
    for (var i = 0; i < array_length(BallIs); i++) if (BallIs[i] == NovaPoolBall.Falls) return true;
    return false;
}

// Somebody puts it away with his hand, into the nearest hole. It is nobody's any more, but one still sees whose it was
function NovaPool_Sweep(ball) {
    var is = BallIs[ball], is_middle = abs(BallY[ball] - NovaPoolLong / 2) < NovaPoolLong / 4, out = is_middle ? 0.9 : 0.4;
    BallAcross[@ ball] = 0;
    BallDown[@ ball] = 0;
    BallRollX[@ ball] = BallX[ball] < NovaPoolWide / 2 ? -out : NovaPoolWide + out;
    BallRollY[@ ball] = is_middle ? NovaPoolLong / 2 : BallY[ball] < NovaPoolLong / 2 ? -out : NovaPoolLong + out;
    BallIs[@ ball] = is == NovaPoolBall.Lies || is == NovaPoolBall.Falls ? NovaPoolBall.Falls : NovaPoolBall.Gone;
    BallTime[@ ball] = is == NovaPoolBall.Falls ? BallTime[ball] : 0;
    if (BallOf[ball] >= 0) BallOf[@ ball] = -2 - BallOf[ball];
}

// What somebody has sunk lies on the wood before him, so everybody sees how far he is
function NovaPool_ComeOut(ball) {
    BallRollX[@ ball] = 0;
    BallRollY[@ ball] = 0;
    if (ball <= NovaPoolGold || BallOf[ball] < 0) {
        BallIs[@ ball] = NovaPoolBall.Gone;
        return;
    }
    var before = 0;
    for (var i = 0; i < array_length(BallIs); i++) if (BallOf[i] == BallOf[ball] && BallIs[i] == NovaPoolBall.Down) before++;
    BallIs[@ ball] = NovaPoolBall.Down;
    BallX[@ ball] = NovaPool_TrayX(BallOf[ball]);
    BallY[@ ball] = NovaPool_TrayY(BallOf[ball]) + (before - 1) * 2.5;
    BallUp[@ ball] = NovaPoolRailHigh;
    BallTime[@ ball] = 0;
    NovaPool_Hear(Sound_NovaPool_Put, 0.7, 1);
}

// Everybody has his part of the two long rails, whoever else plays
function NovaPool_TrayX(place) { return place mod 2 == 0 ? -NovaPoolRail : NovaPoolWide + NovaPoolRail; }
function NovaPool_TrayY(place) { return place < 2 ? 7.5 : NovaPoolLong - 7.5; }

function NovaPool_Hear(sound, loud, height) { audio_play_sound(sound, 1, false, loud, 0, height); }

// One step of all that lie on the cloth. Whether one of them still moves
function NovaPool_Roll() {
    var count = array_length(BallX), most = 0;
    for (var i = 0; i < count; i++) if (BallIs[i] == NovaPoolBall.Lies) most = max(most, BallAcross[i] * BallAcross[i] + BallDown[i] * BallDown[i]);
    var parts = min(1 + floor(sqrt(most) / 0.45), 5);
    Loudest = 0;
    Bumps = 0;
    repeat (parts) NovaPool_RollPart(1 / parts);
    if (Loudest > 0.015) NovaPool_Hear(Sound_NovaPool_Click, clamp(0.12 + 0.8 * Loudest, 0, 1), 0.97 + 0.06 * min(Loudest, 1));
    if (Bumps > 0.05) NovaPool_Hear(Sound_NovaPool_Cushion, clamp(0.7 * Bumps, 0.05, 0.8), 0.95 + 0.1 * min(Bumps, 1));
    return NovaPool_SlowDown();
}

function NovaPool_RollPart(part) {
    var xs = BallX, ys = BallY, across = BallAcross, down = BallDown, is = BallIs, count = array_length(xs), near = 4 * NovaPoolHalf * NovaPoolHalf;
    for (var i = 0; i < count; i++) if (is[i] == NovaPoolBall.Lies) {
        xs[@ i] += across[i] * part;
        ys[@ i] += down[i] * part;
    }
    for (var i = 0; i < count - 1; i++) {
        if (is[i] != NovaPoolBall.Lies) continue;
        var still = across[i] == 0 && down[i] == 0;
        for (var j = i + 1; j < count; j++) {
            var dx = xs[j] - xs[i];
            if (dx * dx >= near || is[j] != NovaPoolBall.Lies || (still && across[j] == 0 && down[j] == 0)) continue;
            var dy = ys[j] - ys[i], far = dx * dx + dy * dy;
            if (far >= near || far == 0) continue;
            far = sqrt(far);
            dx /= far;
            dy /= far;
            var over = NovaPoolHalf - far / 2;
            xs[@ i] -= dx * over;
            ys[@ i] -= dy * over;
            xs[@ j] += dx * over;
            ys[@ j] += dy * over;
            var hard = (across[i] - across[j]) * dx + (down[i] - down[j]) * dy;
            if (hard <= 0) continue;
            Loudest = max(Loudest, hard);
            hard *= 0.98; // a little is lost in each
            across[@ i] -= hard * dx;
            down[@ i] -= hard * dy;
            across[@ j] += hard * dx;
            down[@ j] += hard * dy;
            still = false;
        }
    }
    for (var i = 0; i < count; i++) if (is[i] == NovaPoolBall.Lies && (across[i] != 0 || down[i] != 0)) NovaPool_MeetEdge(i);
}

// The cushions, their round ends beside the holes, and the holes. All of it is there four times, so this looks at it as if the ball were in the corner in the north-west
function NovaPool_MeetEdge(ball) {
    static cushion = 0.75, ends = 0.55;
    var east = BallX[ball] > NovaPoolWide / 2, south = BallY[ball] > NovaPoolLong / 2, x1 = BallX[ball], y1 = BallY[ball], half = NovaPoolLong / 2;
    if (east) x1 = NovaPoolWide - x1;
    if (south) y1 = NovaPoolLong - y1;
    if (x1 >= NovaPoolHalf && y1 >= NovaPoolHalf) return;
    // Into a hole?
    var dx = x1 + 0.4, dy = y1 + 0.4, corner = dx * dx + dy * dy < NovaPoolIntoCorner * NovaPoolIntoCorner;
    dx = x1 + 0.9;
    dy = half - y1;
    var middle = dx * dx + dy * dy < NovaPoolIntoMiddle * NovaPoolIntoMiddle;
    if (corner || middle || x1 < -0.9 || y1 < -0.9) {
        var is_middle = middle || y1 > half / 2;
        NovaPool_Sink(ball, is_middle ? -0.9 : -0.4, is_middle ? half : -0.4, east, south);
        return;
    }
    if (x1 < NovaPoolHalf) {
        if (y1 > NovaPoolCorner && half - y1 > NovaPoolMiddle) {
            BallX[@ ball] = east ? NovaPoolWide - NovaPoolHalf : NovaPoolHalf;
            NovaPool_Bounce(ball, east ? -1 : 1, 0, cushion);
        } else NovaPool_MeetEnd(ball, x1, y1, 0, y1 > half / 2 ? half - NovaPoolMiddle : NovaPoolCorner, east, south, ends);
    }
    if (y1 < NovaPoolHalf) {
        if (x1 > NovaPoolCorner) {
            BallY[@ ball] = south ? NovaPoolLong - NovaPoolHalf : NovaPoolHalf;
            NovaPool_Bounce(ball, 0, south ? -1 : 1, cushion);
        } else NovaPool_MeetEnd(ball, x1, y1, NovaPoolCorner, 0, east, south, ends);
    }
}

function NovaPool_MeetEnd(ball, x1, y1, end_x, end_y, east, south, keeps) {
    var dx = x1 - end_x, dy = y1 - end_y, far = dx * dx + dy * dy;
    if (far >= NovaPoolHalf * NovaPoolHalf || far == 0) return;
    far = sqrt(far);
    dx /= far * (east ? -1 : 1);
    dy /= far * (south ? -1 : 1);
    BallX[@ ball] += dx * (NovaPoolHalf - far);
    BallY[@ ball] += dy * (NovaPoolHalf - far);
    NovaPool_Bounce(ball, dx, dy, keeps);
}

// Off something that looks there. It keeps such a part of its speed, and its roll turns with it
function NovaPool_Bounce(ball, dx, dy, keeps) {
    var hard = BallAcross[ball] * dx + BallDown[ball] * dy;
    if (hard >= 0) return;
    Bumps = max(Bumps, -hard);
    BallAcross[@ ball] -= (1 + keeps) * hard * dx;
    BallDown[@ ball] -= (1 + keeps) * hard * dy;
    var rolls = -0.4 * keeps * hard - (BallRollX[ball] * dx + BallRollY[ball] * dy);
    BallRollX[@ ball] += rolls * dx;
    BallRollY[@ ball] += rolls * dy;
}

function NovaPool_Sink(ball, across, down, east, south) {
    var hard = sqrt(BallAcross[ball] * BallAcross[ball] + BallDown[ball] * BallDown[ball]);
    BallAcross[@ ball] = 0;
    BallDown[@ ball] = 0;
    BallRollX[@ ball] = east ? NovaPoolWide - across : across; // from now on the middle of the hole
    BallRollY[@ ball] = south ? NovaPoolLong - down : down;
    BallIs[@ ball] = NovaPoolBall.Falls;
    BallTime[@ ball] = 0;
    array_push(Fell, ball);
    NovaPool_Hear(ball == NovaPoolGold ? Sound_NovaPool_Gold : Sound_NovaPool_Pocket, clamp(0.55 + 0.4 * hard, 0, 1), ball == NovaPoolWhite ? 0.86 : 1);
}

// The cloth takes speed from them, and what slides begins to roll
function NovaPool_SlowDown() {
    static slides = 0.03, rolls = 0.0028, drags = 0.9955;
    var moves = false, across = BallAcross, down = BallDown, turns_x = BallRollX, turns_y = BallRollY;
    for (var i = 0; i < array_length(across); i++) {
        if (BallIs[i] != NovaPoolBall.Lies || (across[i] == 0 && down[i] == 0 && turns_x[i] == 0 && turns_y[i] == 0)) continue;
        var dx = across[i] - turns_x[i], dy = down[i] - turns_y[i], slip = dx * dx + dy * dy;
        if (slip > 12.25 * slides * slides) {
            slip = slides / sqrt(slip);
            across[@ i] -= dx * slip;
            down[@ i] -= dy * slip;
            turns_x[@ i] += 2.5 * dx * slip;
            turns_y[@ i] += 2.5 * dy * slip;
        } else {
            dx = (5 * across[i] + 2 * turns_x[i]) / 7;
            dy = (5 * down[i] + 2 * turns_y[i]) / 7;
            var quick = sqrt(dx * dx + dy * dy), left = quick > rolls ? (1 - rolls / quick) * drags : 0;
            across[@ i] = dx * left;
            down[@ i] = dy * left;
            turns_x[@ i] = dx * left;
            turns_y[@ i] = dy * left;
        }
        moves = moves || across[i] != 0 || down[i] != 0;
    }
    return moves;
}

// ---- The way of the white one

// Up to what it meets first: `LineX` and `LineY` are its middle there, and `LineBall` is the ball that it touches then, or -1
function NovaPool_FindLine() {
    var from_x = BallX[NovaPoolWhite], from_y = BallY[NovaPoolWhite], far = 1000;
    LineBall = -1;
    if (AimX != 0) far = min(far, ((AimX > 0 ? NovaPoolWide - NovaPoolHalf : NovaPoolHalf) - from_x) / AimX);
    if (AimY != 0) far = min(far, ((AimY > 0 ? NovaPoolLong - NovaPoolHalf : NovaPoolHalf) - from_y) / AimY);
    for (var i = 1; i < array_length(BallX); i++) {
        if (BallIs[i] != NovaPoolBall.Lies) continue;
        var dx = BallX[i] - from_x, dy = BallY[i] - from_y, along = dx * AimX + dy * AimY, beside = dx * AimY - dy * AimX, room = 4 * NovaPoolHalf * NovaPoolHalf - beside * beside;
        if (along <= 0 || room <= 0) continue;
        along -= sqrt(room);
        if (along >= far) continue;
        far = max(along, 0);
        LineBall = i;
    }
    far = max(far, 0);
    LineX = from_x + AimX * far;
    LineY = from_y + AimY * far;
}
