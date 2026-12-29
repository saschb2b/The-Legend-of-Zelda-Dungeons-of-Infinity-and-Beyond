// The table of ice in the hall. All distances on the ice are from its middle, in room pixels.
// The two devices take the same four short steps, including when a block pushes the disc against the wood.
#macro NovaIceSpeed 1.3
#macro NovaIceFastest 1.25

function NovaIce_Block(side, colour) {
    return {Side: side, Colour: colour, X: 21 * side, Y: 0, VX: 0, VY: 0};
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
            NovaIce_Move(Blocks[i]);
            NovaIce_Hit(Blocks[i]);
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
        var side = array_length(Players) == 1 ? (player.FromX <= x ? -1 : 1) : -Players[0].Block.Side;
        player.Block = NovaIce_Block(side, player.Place);
        player.Drags = false;
        player.GoalX = x + side * 50;
        player.GoalY = y + 4;
        array_push(Blocks, player.Block);
    }
}

function NovaIce_Left(player, index) {
    array_delete(Blocks, index, 1);
}

function NovaIce_Listen(player) {
    if (NovaBackPressed()) return true;
    NovaPlay_Walk(player);
    NovaPlay_ShowPlayer(player, player.AsideX, player.AsideY, player.Block.Side > 0 ? LEFT : RIGHT, player.IsThere);
    if (!player.IsThere) return false;
    var pull = NovaPlay_Pull(), block = player.Block;
    if (pull == undefined) {
        player.Drags = false;
        NovaIce_Drive(block, input_value("right") - input_value("left"), input_value("down") - input_value("up"));
    } else {
        if (!player.Drags) {
            player.Drags = true;
            player.StartX = block.X;
            player.StartY = block.Y;
        }
        NovaIce_Drive(block, (player.StartX + pull[0] * 24 - block.X) / 2, (player.StartY + pull[1] * 24 - block.Y) / 2);
    }
    return false;
}

function NovaIce_Step() {
    NovaPlay_Listen(NovaIce_Listen, NovaIce_Left);
    NovaPlay_Back();
    NovaPlay_Hush();
    if (array_length(Players) == 0) {
        if (array_length(Leaving) == 0 && Hushed == 0) instance_destroy();
        return;
    }
    if (Wait > 0) {
        Wait--;
        return;
    }
    var goal = NovaIce_Glide();
    if (goal != 0) {
        DiscX = goal * 10;
        DiscY = 0;
        SpeedX = 0;
        SpeedY = 0;
        Wait = 40;
        for (var i = 0; i < array_length(Blocks); i++) {
            Blocks[i].X = Blocks[i].Side * 21;
            Blocks[i].Y = 0;
        }
    }
}
