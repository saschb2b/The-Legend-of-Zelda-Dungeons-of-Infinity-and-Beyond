// The table of ice in the hall. All distances on the ice are from its middle, in room pixels.
// The two devices take the same four short steps, including when a block pushes the disc against the wood.
#macro NovaIceSpeed 1.3
#macro NovaIceFastest 2.4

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
