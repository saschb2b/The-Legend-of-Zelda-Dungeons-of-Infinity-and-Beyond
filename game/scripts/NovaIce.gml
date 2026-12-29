// The table of ice in the hall. All distances on the ice are from its middle, in room pixels.
// The two devices take the same four short steps, including when a block pushes the disc against the wood.
#macro NovaIceSpeed 1.3
#macro NovaIceFastest 1.25

function NovaIce_Block(side, colour) {
    return {Side: side, Colour: colour, Ready: false, Hand: 7, X: 21 * side, Y: 0, VX: 0, VY: 0};
}

function NovaIce_Drive(block, dx, dy) {
    var length = sqrt(dx * dx + dy * dy);
    if (length > 1) {
        dx /= length;
        dy /= length;
    }
    var ax = NovaIceSpeed * dx - block.VX, ay = NovaIceSpeed * dy - block.VY;
    var change = sqrt(ax * ax + ay * ay), part = change > NovaIceSpeed / 6 ? NovaIceSpeed / (6 * change) : 1;
    block.VX += ax * part;
    block.VY += ay * part;
}

function NovaIce_Move(block) {
    block.X = block.Side * clamp(block.X * block.Side + block.Side * block.VX / 4, 3, 27);
    block.Y = clamp(block.Y + block.VY / 4, -12.5, 12.5);
}

// Reflect only the part of the velocity into the moving face. The tangential part stays.
function NovaIce_Hit(block) {
    var dx = DiscX - block.X, dy = DiscY - block.Y, square = dx * dx + dy * dy;
    if (square >= 5.7 * 5.7) return;
    // When the wood gives no room for the disc the block has to give way.
    // Send it along the rail. In a corner the open way is towards the middle.
    var at_end = abs(DiscX) >= 27.29 && abs(DiscY) > 4.6 && dx * DiscX > 0;
    var at_rail = abs(DiscY) >= 12.79 && dy * DiscY > 0;
    if (at_end || at_rail) {
        var push = min(NovaIceFastest, max(0.35, sqrt(block.VX * block.VX + block.VY * block.VY)));
        if (abs(DiscX) > 26.95 && abs(DiscY) > 12.45) {
            // Leave a clear path along the less obstructed edge.
            if (abs(dx) > abs(dy)) {
                block.X = block.Side * 21.6;
                SpeedX = 0;
                SpeedY = (DiscY > 0 ? -1 : 1) * push;
            } else {
                block.Y = DiscY > 0 ? 7.1 : -7.1;
                SpeedX = (DiscX > 0 ? -1 : 1) * push;
                SpeedY = 0;
            }
            return;
        }
        if (at_rail) {
            SpeedX = (abs(DiscX) > 22 ? (DiscX > 0 ? -1 : 1) : (dx > 0 ? 1 : -1)) * (0.96 * push);
            SpeedY = (DiscY > 0 ? -1 : 1) * (0.28 * push);
        } else {
            SpeedX = (DiscX > 0 ? -1 : 1) * (0.28 * push);
            SpeedY = (dy > 0 ? 1 : -1) * (0.96 * push);
        }
        var scale = 5.7 / max(0.001, sqrt(square));
        block.X = block.Side * clamp(block.Side * (DiscX - dx * scale), 3, 27);
        block.Y = clamp(DiscY - dy * scale, -12.5, 12.5);
        return;
    }
    // Opposed straight strokes at the centre slip north.
    if (abs(dy) < 0.001 && abs(DiscX) < 3 && abs(block.X) < 5.7) {
        dy = -0.2;
        square = dx * dx + dy * dy;
    }
    if (square == 0) {
        dx = -block.Side;
        square = 1;
    }
    var far = sqrt(square);
    dx /= far;
    dy /= far;
    DiscX = block.X + dx * 5.7;
    DiscY = block.Y + dy * 5.7;
    var speed = (block.VX - SpeedX) * dx + (block.VY - SpeedY) * dy;
    if (speed <= 0) return;
    SpeedX += 1.9 * dx * speed;
    SpeedY += 1.9 * dy * speed;
    var quick = sqrt(SpeedX * SpeedX + SpeedY * SpeedY);
    if (quick > NovaIceFastest) {
        SpeedX *= NovaIceFastest / quick;
        SpeedY *= NovaIceFastest / quick;
    }
    Knock = max(Knock, speed);
}

// Returns the end the disc entered, or zero.
function NovaIce_Glide() {
    Knock = 0;
    Bank = 0;
    for (var part = 0; part < 4; part++) {
        DiscX += SpeedX / 4;
        DiscY += SpeedY / 4;
        for (var i = 0; i < array_length(Blocks); i++) {
            if (Blocks[i].Ready) NovaIce_Move(Blocks[i]);
        }
        for (var i = 0; i < array_length(Blocks); i++) {
            if (!Blocks[i].Ready) continue;
            for (var j = i + 1; j < array_length(Blocks); j++) if (Blocks[j].Ready && Blocks[i].Side == Blocks[j].Side) NovaIce_Apart(Blocks[i], Blocks[j]);
            NovaIce_Hit(Blocks[i]);
            for (var j = 0; j < i; j++) if (Blocks[j].Ready && Blocks[i].Side == Blocks[j].Side) NovaIce_Apart(Blocks[j], Blocks[i]);
        }
        if (abs(DiscY) > 12.8) {
            DiscY = clamp(DiscY, -12.8, 12.8);
            if (DiscY * SpeedY > 0) {
                Bank = max(Bank, abs(SpeedY));
                SpeedY *= -0.92;
            }
        }
        if (abs(DiscX) > 27.3) {
            if (abs(DiscY) < 4.6) return DiscX < 0 ? -1 : 1;
            DiscX = clamp(DiscX, -27.3, 27.3);
            if (DiscX * SpeedX > 0) {
                Bank = max(Bank, abs(SpeedX));
                SpeedX *= -0.92;
            }
        }
    }
    SpeedX *= 0.998;
    SpeedY *= 0.998;
    return 0;
}

function NovaIce_Before() {
    var ahead = x + (Facing == RIGHT ? 14 : Facing == LEFT ? -14 : 0), down = y - 5 + (Facing == DOWN ? 14 : Facing == UP ? -14 : 0);
    with (oNovaIceTable) if (abs(x - ahead) <= 36 && abs(y - down) <= 20) return id;
    return noone;
}

function NovaIce_Join(table) {
    var player = NovaPlay_Join(table, oNovaIce);
    with (oNovaIce) {
        var count = array_length(Players), balance = 0;
        for (var i = 0; i < count - 1; i++) balance += Players[i].Block.Side;
        var side = balance == 0 ? (player.FromX <= x ? -1 : 1) : (balance > 0 ? -1 : 1);
        player.Block = NovaIce_Block(side, player.Place);
        player.Drags = false;
        player.Still = 0;
        if (count == 1) NovaIce_Begin();
        NovaIce_Poles();
    }
}

function NovaIce_Begin() {
    West = 0;
    East = 0;
    Winner = 0;
    Cheers = 0;
    NovaIce_Serve(0);
}

function NovaIce_Serve(goal) {
    Watch = goal;
    DiscX = goal * 10;
    DiscY = 0;
    SpeedX = 0;
    SpeedY = 0;
    Track = [];
    Wait = goal == 0 ? 60 : 78;
    Lift = 10;
    for (var i = 0; i < array_length(Blocks); i++) {
        var b = Blocks[i];
        b.X = 21 * b.Side;
        b.Y = b.Hand - 7;
        b.VX = 0;
        b.VY = 0;
    }
}

// Fill the short side. Keep the people and their scores where they were whenever possible.
function NovaIce_Poles() {
    Blocks = [];
    Boy = undefined;
    var balance = 0, count = array_length(Players);
    for (var i = 0; i < count; i++) {
        array_push(Blocks, Players[i].Block);
        balance += Players[i].Block.Side;
    }
    if (abs(balance) == 2) {
        var other = Blocks[1];
        other.Side = -other.Side;
        other.X = -other.X;
        balance = 0;
    }
    if (balance != 0) {
        var colour = 0;
        while (NovaPlay_Find(colour) >= 0) colour++;
        Boy = NovaIce_Block(-balance, colour);
        array_push(Blocks, Boy);
    }
    var west = 0, east = 0;
    for (var i = 0; i < array_length(Blocks); i++) {
        var block = Blocks[i], second = block.Side < 0 ? west++ : east++;
        block.Hand = count < 3 ? 7 : (second ? 15 : 1);
        if (!block.Ready) block.Y = block.Hand - 7;
    }
}

function NovaIce_Left(player, index) {
    NovaIce_Poles();
}

// Walk round either long edge, even if the free pole is on the other side.
function NovaIce_Walk(player, home) {
    var side = player.Block.Side, tx = home ? player.FromX : x + side * 50, ty = home ? player.FromY : y + player.Block.Hand - 3;
    var ax = player.AsideX - x, ay = player.AsideY - y;
    var edge = (home ? ty : player.FromY) < y ? -24 : 32;
    if (abs(tx - player.AsideX) > 2 && (abs(ax) < 44 || (tx - x) * ax < 0 || abs(tx - x) < 44)) {
        if (abs(ay - edge) > 1 && abs(ax) > 43) tx = player.AsideX;
        ty = y + edge;
    }
    player.GoalX = tx;
    player.GoalY = ty;
    NovaPlay_Walk(player, 1.9);
    player.IsThere = player.IsThere && tx == (home ? player.FromX : x + side * 50) && ty == (home ? player.FromY : y + player.Block.Hand - 3);
    var wins = Winner == side && Cheers > 25 && player.IsThere && !home;
    NovaPlay_ShowPlayer(player, player.AsideX, player.AsideY, side > 0 ? LEFT : RIGHT, player.IsThere && !wins && !home, 0, wins);
}

function NovaIce_Back(player) { NovaIce_Walk(player, true); }

function NovaIce_Listen(player) {
    if (NovaBackPressed()) return true;
    NovaIce_Walk(player, false);
    player.Block.Ready = player.IsThere && Winner == 0;
    if (Winner != 0) {
        if (Cheers > 95 && input_check_pressed(NovaVerb_Confirm)) NovaIce_Begin();
        return false;
    }
    if (!player.IsThere || Wait > 0) return false;
    var pull = NovaPlay_Pull(), block = player.Block;
    var dx = input_value("right") - input_value("left"), dy = input_value("down") - input_value("up");
    if (pull == undefined) player.Drags = false;
    else {
        if (!player.Drags) {
            player.Drags = true;
            player.StartX = block.X;
            player.StartY = block.Y;
        }
        dx = (player.StartX + pull[0] * 24 - block.X) / 2;
        dy = (player.StartY + pull[1] * 24 - block.Y) / 2;
    }
    if (dx != 0 || dy != 0) player.Still = 0;
    else if (++player.Still >= 1500 && array_length(Players) > 1) return true;
    NovaIce_Drive(block, dx, dy);
    return false;
}

function NovaIce_Answer() {
    var b = Boy, close = DiscX * b.Side > -1 && SpeedX * b.Side >= -0.1;
    var tx = b.Side * (close ? max(3, DiscX * b.Side - 3) : 22);
    var dx = tx - b.X, dy = DiscY - b.Y;
    var scale = 0.5 / max(1, sqrt(dx * dx + dy * dy));
    NovaIce_Drive(b, dx * scale, dy * scale);
}

// Both blocks may use the whole half. If a rail stops one of them the other gives way.
function NovaIce_Apart(a, b) {
    var dx = b.X - a.X, dy = b.Y - a.Y, far = sqrt(dx * dx + dy * dy);
    if (far >= 6) return;
    if (far < 0.001) {
        dx = 0;
        dy = 1;
    } else {
        dx /= far;
        dy /= far;
    }
    var space = (6 - far) / 2;
    a.X = a.Side * clamp((a.X - dx * space) * a.Side, 3, 27);
    a.Y = clamp(a.Y - dy * space, -12.5, 12.5);
    b.X = b.Side * clamp((a.X + dx * 6) * b.Side, 3, 27);
    b.Y = clamp(a.Y + dy * 6, -12.5, 12.5);
    a.X = b.X - dx * 6;
    a.Y = b.Y - dy * 6;
}

function NovaIce_Step() {
    if (!instance_exists(Table)) { instance_destroy(); return; }
    NovaPlay_Listen(NovaIce_Listen, NovaIce_Left);
    NovaPlay_Back(NovaIce_Back);
    NovaPlay_Hush();
    if (array_length(Players) == 0) {
        if (array_length(Leaving) == 0 && Hushed == 0) instance_destroy();
        return;
    }
    if (Winner != 0) {
        Cheers++;
        if (Cheers == 26) {
            DiscX = Winner * 47;
            for (var i = 0; i < array_length(Blocks); i++) if (Blocks[i].Side == Winner) {
                DiscY = Blocks[i].Hand - 3;
                // The raised hand is six pixels to the right in the front pose.
                if (i < array_length(Players)) DiscX += Players[i].Hero.image_xscale < 0 ? -6 : 6;
                break;
            }
            Lift = 23;
        }
        if (Cheers == 30 || Cheers == 49 || Cheers == 68) NovaArcade_Hear(Sound_NovaFair_Clap, 0.53, 1);
        return;
    }
    if (Wait > 0) {
        if (Wait == 66) NovaArcade_Hear(Sound_NovaFair_Bell, 0.35, 1.1);
        if (Wait <= 18) Watch = 0;
        if (Wait == 1 && Boy != undefined && !Boy.Ready) return;
        Wait--;
        Lift = min(10, Wait * 0.6);
        return;
    }
    if (Boy != undefined && Boy.Ready) NovaIce_Answer();
    var goal = NovaIce_Glide();
    if (Knock > 0.08) NovaArcade_Hear(Sound_NovaPool_Click, min(0.9, Knock * 0.39), 1.16);
    if (Bank > 0.08) NovaArcade_Hear(Sound_NovaPool_Cushion, Bank * 0.39, 1.2);
    if (++TraceTime == 2) {
        if (array_length(Track) == 30) array_delete(Track, 0, 1);
        TraceTime = 0;
        array_push(Track, [DiscX, DiscY]);
    }
    if (goal == 0) return;
    NovaArcade_Hear(Sound_NovaPool_Pocket, 0.82, 1);
    if (goal > 0) West++;
    else East++;
    if (West < 5 && East < 5) NovaIce_Serve(goal);
    else {
        Winner = -goal;
        Rounds++;
        Track = [];
        NovaArcade_Hear(Sound_NovaPool_Won, 0.82, 1);
    }
}
// The two who stroll behind the table come to watch. With an odd number the boy takes the spare pole.
function NovaIce_Guest() {
    if (Dress != NovaDress.Sister && Dress != NovaDress.Boy) return false;
    Claps = -1;
    var table = instance_exists(oNovaIce) && array_length(oNovaIce.Players) > 0;
    var block = table && Dress == NovaDress.Boy ? oNovaIce.Boy : undefined;
    var tx = Left + (Dress == NovaDress.Sister ? 245 : 268), ty = Top + (Dress == NovaDress.Sister ? 251 : 252);
    if (!table && abs(y - ty) < 1) return false;
    if (block != undefined) {
        tx = Left + 256 + block.Side * 50;
        if (abs(x - tx) < 1) ty = Top + 273 + block.Hand;
    } else if (abs(y - ty) >= 1) tx = x;
    var dx = tx - x, dy = ty - y;
    x += clamp(dx, -1.5, 1.5);
    y += clamp(dy, -1.5, 1.5);
    var walking = abs(dx) + abs(dy) > 0.1;
    if (block != undefined) {
        block.Ready = !walking && y == Top + 273 + block.Hand && oNovaIce.Winner == 0;
        if (!walking) sprite_index = Poses[block.Side < 0 ? 3 : 2];
    } else sprite_index = Poses[1];
    if (table && !walking && oNovaIce.Cheers >= 24 && oNovaIce.Cheers < 81 && (block == undefined || oNovaIce.Winner != block.Side)) {
        sprite_index = Poses[1];
        Claps = ((oNovaIce.Cheers - 24) mod 19 < 6);
    }
    if (walking) sprite_index = abs(dx) > abs(dy) ? Poses[dx > 0 ? 3 : 2] : Poses[dy > 0 ? 1 : 0];
    image_index = walking ? (Timer div Pace) mod max(1, image_number) : 0;
    if (instance_exists(Body)) {
        Body.x = x - 7;
        Body.y = y - 9;
    }
    return true;
}

// A forced room change may put the hall to sleep before the last player's next step.
function NovaIce_Close(room_index) {
    with (oNovaIce) if (Table.RoomIndex == room_index) {
        for (var i = 0; i < array_length(Players); i++) NovaPlay_In(Players[i], NovaPlay_Release);
        for (var i = 0; i < array_length(Leaving); i++) NovaPlay_In(Leaving[i], NovaPlay_Release);
        instance_destroy();
    }
}
