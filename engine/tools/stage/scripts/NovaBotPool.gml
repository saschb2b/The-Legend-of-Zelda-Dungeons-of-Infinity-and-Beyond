// Plays pool (NovaPool.gml) as somebody with a good eye does: `auto pool [ROUNDS] [LEAVES] [MISSES]`. He takes a cue at the table before which he stands, looks for the ball that goes into a hole most
// easily, turns the cue with the four ways of the pad and holds the button as long as it needs. After so many rounds, or with that many strokes on the table, he puts his cue away.
// MISSES is a word of 0 and 1, one for each of his strokes: with 1 he is a little beside it. For the test of the rules and for films.

function NovaBot_Pool(bot, task) {
    if (!instance_exists(oNovaPool) || !NovaPlay_Plays(oNovaPool)) {
        if (bot.phase > 0) {
            NovaBot_Say("pool: away from the table");
            return true;
        }
        if (bot.age mod 30 == 10) NovaBot_Press("A");
        return bot.age > 400;
    }
    var pool = oNovaPool.id, place = NovaParty_IsOn() ? beyond_party_now() : 0, turn = pool.Players[pool.Turn];
    if (bot.phase == 0) {
        bot.phase = 1;
        bot.begun = pool.Rounds;
        bot.round = -1;
        bot.map = undefined;
        bot.swing = 0;
    }
    if (NovaBot_Number(task, 2, 1000) <= pool.Struck) {
        if (bot.age mod 20 == 0) NovaBot_Press("B");
        return false;
    }
    if (pool.State == NovaPoolState.Won) {
        if (bot.round != pool.Rounds && place == pool.Winner) {
            bot.round = pool.Rounds;
            NovaBot_Say("pool: round " + string(pool.Rounds) + " won by " + string(pool.Winner) + " of " + string(array_length(pool.Players)) + " with " + string(pool.Struck) + " strokes");
        }
        if (pool.Cheers > 150 && bot.age mod 20 == 0) NovaBot_Press(pool.Rounds - bot.begun + 1 >= NovaBot_Number(task, 1, 1) ? "B" : "A");
        return false;
    }
    if (turn.Place != place) return false;
    if (pool.State == NovaPoolState.Places) {
        if (pool.Time mod 30 == 24) NovaBot_Press("A");
        return false;
    }
    if (pool.State != NovaPoolState.Aims) {
        bot.map = undefined;
        return false;
    }
    if (bot.map == undefined) {
        bot.map = NovaBot_PoolPlan(pool, place);
        bot.swing++;
        if (array_length(task) > 3 && string_char_at(task[3], bot.swing) == "1") {
            var x1 = bot.map.x - 0.09 * bot.map.y, y1 = bot.map.y + 0.09 * bot.map.x, size = sqrt(x1 * x1 + y1 * y1);
            bot.map.x = x1 / size;
            bot.map.y = y1 / size;
        }
    }
    var plan = bot.map, across = pool.AimX * plan.y - pool.AimY * plan.x, along = pool.AimX * plan.x + pool.AimY * plan.y;
    if (plan.holds == 0 && (abs(across) > 0.0012 || along < 0)) {
        // As long as it is far he holds one way, and near it he taps
        var side = across < 0 ? -1 : 1, part = min(pool.Held / 44, 1), quick = (0.0022 + 0.043 * part * part) * (pool.LineBall >= 0 ? 0.4 : 1);
        if (along > 0 && abs(across) < quick * 2 && pool.Held > 0) return false;
        var ways = [["right", -pool.AimY], ["left", pool.AimY], ["down", pool.AimX], ["up", -pool.AimX]], best = 0;
        for (var i = 1; i < 4; i++) if (ways[i][1] * side > ways[best][1] * side) best = i;
        NovaBot_Press(ways[best][0]);
        return false;
    }
    if (++plan.holds < 14) return false; // a look along the cue
    if (pool.Draws < plan.draws) NovaBot_Press("A");
    return false;
}

// Which way, and how many steps he holds the button
function NovaBot_PoolPlan(pool, place) {
    var holes = [[0.2, 0.2], [18.8, 0.2], [-0.5, 14.5], [19.5, 14.5], [0.2, 28.8], [18.8, 28.8]], best = undefined, least = 1000000;
    with (pool) {
        var from_x = BallX[NovaPoolWhite], from_y = BallY[NovaPoolWhite], last = NovaPool_LeftOf(place) == 0;
        for (var i = 1; i < array_length(BallX); i++) {
            if (BallIs[i] != NovaPoolBall.Lies || (last ? i != NovaPoolGold : BallOf[i] != place)) continue;
            for (var k = 0; k < 6; k++) {
                var dx = holes[k][0] - BallX[i], dy = holes[k][1] - BallY[i], far = sqrt(dx * dx + dy * dy);
                dx /= far;
                dy /= far;
                var to_x = BallX[i] - dx * 2 * NovaPoolHalf, to_y = BallY[i] - dy * 2 * NovaPoolHalf, way_x = to_x - from_x, way_y = to_y - from_y, way = max(sqrt(way_x * way_x + way_y * way_y), 0.01);
                way_x /= way;
                way_y /= way;
                var straight = dx * way_x + dy * way_y, costs = way + 1.5 * far + 40 * (1 - straight);
                if (straight < 0.3) costs += 2000;
                if ((k == 2 || k == 3) && abs(dx) < 0.6) costs += 1500;
                if (NovaBot_PoolMeets(pool, from_x, from_y, to_x, to_y, i)) costs += 1000;
                if (NovaBot_PoolMeets(pool, BallX[i], BallY[i], holes[k][0], holes[k][1], i)) costs += 700;
                if (costs >= least) continue;
                least = costs;
                best = {x: way_x, y: way_y, holds: 0, draws: Struck == 0 ? 56 : round(clamp(20 + 0.55 * way + 0.75 * far + 14 * (1 - straight), 22, 52))};
            }
        }
        if (best == undefined) best = {x: AimX, y: AimY, holds: 0, draws: 30};
    }
    return best;
}

// Whether another ball lies in the way from there to there
function NovaBot_PoolMeets(pool, from_x, from_y, to_x, to_y, but) {
    var dx = to_x - from_x, dy = to_y - from_y, far = max(sqrt(dx * dx + dy * dy), 0.01);
    dx /= far;
    dy /= far;
    with (pool) for (var i = 1; i < array_length(BallX); i++) {
        if (i == but || BallIs[i] != NovaPoolBall.Lies) continue;
        var along = clamp((BallX[i] - from_x) * dx + (BallY[i] - from_y) * dy, 0, far), off_x = from_x + dx * along - BallX[i], off_y = from_y + dy * along - BallY[i];
        if (off_x * off_x + off_y * off_y < 4 * NovaPoolHalf * NovaPoolHalf) return true;
    }
    return false;
}
