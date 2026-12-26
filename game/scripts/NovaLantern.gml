// The small lantern at Link's belt, which only the HD-2D view shows: the candle that he starts with, or the blue oil lamp. In the game it works from his
// bag, and nothing on him says where his light comes from. It hangs on the side without the shield, goes up and down with his hip, and swings by whole
// pixels. The rules know nothing of it, and it throws no dice.

#macro NovaLanternCarries (LinkState.VideoGame + 1)  // how he walks with something over his head,
#macro NovaLanternCharges (LinkState.VideoGame + 2)  // and with his sword held out
#macro NovaLanternSwings 5  // so many pictures it has: from two pixels to the left to two to the right,
#macro NovaLanternSizes 4   // and so many times that what burns in it

// For his Create event
function NovaLantern_Create() {
    LanternSwing = 0;          // how far its lower end hangs beside its ring, in pixels
    LanternSpeed = 0;
    LanternWas = undefined;    // what he did in the step before
    LanternPlace = undefined;  // of its flame, from his own place. The view reads it, because his light comes from there
}

// Whether he has one that anybody can see
function NovaLantern_IsWorn(doing) {
    if (!NovaHD_On() || global.Inventory.ItemData[ItemClass.Lamp].Index < 0 || Cape || AghanimTakingItems) return false;
    switch (doing) {
        case LinkState.Dead:
        case LinkState.Falling:
        case LinkState.FallingOverEdge:
        case LinkState.Descending:
        case LinkState.VideoGame: return false;
    }
    return true;
}

// Which way is out from him where it hangs, to the right (1) or to the left (-1)
function NovaLantern_Out(side) { return side == DOWN || side == LEFT ? 1 : -1; }

// For his End Step event: a weight on a short strap. The strap goes with him, and the weight comes after it
function NovaLantern_Step() {
    if (global.Paused) return;
    if (!NovaLantern_IsWorn(State)) {
        LanternSwing = 0;
        LanternSpeed = 0;
        LanternWas = undefined;
        return;
    }
    var was = LanternWas, now = {x: x, y: y, across: 0, down: 0, side: Facing, doing: State, lights: instance_exists(oLampFlame)};
    LanternWas = now;
    if (was == undefined) return;
    var out = NovaLantern_Out(Facing), kick = 0;
    if (abs(x - was.x) < 8 && abs(y - was.y) < 8) {  // else he was put somewhere else
        now.across = lerp(was.across, x - was.x, 0.5);  // He goes by whole pixels, not by the same number in every step
        now.down = lerp(was.down, y - was.y, 0.5);
        kick = (was.across - now.across) * 0.42 + abs(was.down - now.down) * 0.37 * out;
    }
    if (Facing != was.side) kick += 0.55 * out;
    if (State != was.doing && NovaLantern_IsSudden(State)) kick += 0.6 * out;
    if (State == LinkState.SwordSpin) kick += 0.17 * out;
    if (now.lights && !was.lights) kick += 0.6 * (Facing == LEFT ? -1 : (Facing == RIGHT ? 1 : -out));  // towards the torch, over to which a flame jumps
    LanternSpeed = (LanternSpeed + kick - LanternSwing * 0.07) * 0.945;
    LanternSwing = clamp(LanternSwing + LanternSpeed, -2.4, 2.4);
}

function NovaLantern_IsSudden(doing) {
    switch (doing) {
        case LinkState.Hit:
        case LinkState.Throwing:
        case LinkState.Sword:
        case LinkState.SwordSpin:
        case LinkState.SwordPoke:
        case LinkState.Bow:
        case LinkState.Boomerang:
        case LinkState.Hookshot:
        case LinkState.Rod:
        case LinkState.Star: return true;
    }
    return false;
}

// How much lower his hip is than in somebody who stands, in each picture of what he does: seen from behind, from the front and from the side, and how much
// further ahead it is there. Where nothing is said it is the same
function NovaLantern_Hips() {
    var hips = array_create(NovaLanternCharges + 1, [[0], [0], [0], [0]]);
    hips[LinkState.Walking] = [[1, 0, -1, 1, 1, 0, -1, 1], [1, 0, -1, 1, 1, 0, -1, 1], [0, -1, -1, 0, 0, -1, -1, 0], [0]];
    hips[LinkState.AutoMove] = hips[LinkState.Walking];
    hips[NovaLanternCarries] = [[0, 1, 1, 0, 1, 1], [0, 1, 1, 0, 1, 1], [0, 1, 1], [0]];
    hips[NovaLanternCharges] = [[1, 1, 0, 1, 1, 0], [1, 1, 0, 1, 1, 0], [1, 1, 0], [0]];
    hips[LinkState.Hit] = [[-1], [-1], [-1], [0]];
    hips[LinkState.PickUp] = [[1, 1, 1, 1, 0, 0], [0, 1, 1, 1, 0, 0], [1, 1, 1, 1, 0, 0], [0]];
    hips[LinkState.PutDown] = hips[LinkState.PickUp];
    hips[LinkState.Pushing] = [[1], [0, 1, 1], [-1, 0, 1, -1, 0], [-1]];
    hips[LinkState.Sword] = [[1, 1, 0, 0, -1, -3, -3, -3, -3, -1, 0, 0, 0, 0], [0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0], [1], [0, 0, 2, 2, 1, 2, 2, 2, 2, 1, 0, 0, 0, 0]];
    hips[LinkState.SwordPoke] = [[0, -1, 0], [0, 1, 0], [1], [0, 1, 0]];
    hips[LinkState.Bow] = [[0, 1, 0, 0, 0, 0], [0], [-1, 1, 0, 0, 0, 0], [0, 1, 0, 0, 0, 0]];
    hips[LinkState.Boomerang] = [[1, 0, 0], [0, 1, 1], [0, 1, 1], [-1, 1, 1]];
    hips[LinkState.Hookshot] = [[0], [1], [1], [1]];
    hips[LinkState.Rod] = [[1, 0, 1, 1, 1], [0, 0, 1, 1, 1], [1], [-1, 1, 1, 1, 1]];
    hips[LinkState.Powder] = [[1, 0, -1, 0, 0, 0], [0, 0, 1, 0, 0, 0], [1, 1, 1, 0, 0, 0], [0, 2, 1, 0, 0, 0]];
    return hips;
}

// For his Draw event, after all the rest of him. The stair between two floors says by itself what he does there
function NovaLantern_Draw(doing = State, side = Facing, picture = floor(image_index)) {
    static hips = NovaLantern_Hips();
    static beside = [0, -8, 7, 5, -6];            // its ring, seen from UP, DOWN, LEFT and RIGHT
    static next = [NONE, RIGHT, LEFT, UP, DOWN];  // He spins from each to this one,
    static around = [DOWN, LEFT, UP, RIGHT];      // and with a star around himself
    LanternPlace = undefined;
    if (!NovaLantern_IsWorn(doing)) return;

    switch (doing) {
        case LinkState.SwordSpin: if (picture < 12) repeat (max(picture div 2 - 2, 0)) side = next[side]; break;
        case LinkState.Star: side = around[picture div 2 % 4]; break;
        case LinkState.Shocked:
        case LinkState.HoldingItem: side = DOWN; break;
    }
    var out = NovaLantern_Out(side), walks = doing == LinkState.Walking || doing == LinkState.AutoMove;
    if (walks && SwordCharge > 0) doing = NovaLanternCharges;
    else if (walks && ItemHolding != noone) doing = NovaLanternCarries;
    var hip = hips[doing], low = hip[side == UP ? 0 : (side == DOWN ? 1 : 2)], ahead = hip[3];
    var across = x + beside[side], down = y - 9 + low[picture % array_length(low)], swing = round(LanternSwing);
    if (side == LEFT || side == RIGHT) across -= ahead[picture % array_length(ahead)] * out;
    if (doing == LinkState.HoldingItem) across += out;
    if (InWater) down -= 3;
    if (walks) {
        // To and fro with his steps. Seen from the side it only comes after him
        var step = NovaLantern_Sway(picture, array_length(low));
        swing = clamp(swing + (side == LEFT || side == RIGHT ? abs(step) * out : step), -2, 2);
    }

    var lamp = global.Inventory.ItemData[ItemClass.Lamp].Index;
    Link_PixelRender();
    NovaLantern_DrawIt(lamp, swing, across, down);
    shader_reset();
    NovaLantern_DrawFlame(lamp, swing, NovaHD_Lantern(), across, down);
    LanternPlace = [across + swing - x, down + 5 - y];
}

function NovaLantern_Sway(picture, pictures) { return round(0.9 * sin(2 * pi * (picture + 0.5) / pictures)); }

// With its ring there. `lamp` is the number of his lamp in the game, and `burns` how large its flame is, from 0 to 1
function NovaLantern_DrawIt(lamp, swing, across, down) { draw_sprite(sNovaLantern, min(lamp, 1) * NovaLanternSwings + swing + NovaLanternSwings div 2, across, down); }
function NovaLantern_DrawFlame(lamp, swing, burns, across, down) {
    var size = burns < 0.05 ? 0 : (burns < 0.4 ? 1 : (burns < 0.8 ? 2 : 3));
    draw_sprite(sNovaLantern_Light, (min(lamp, 1) * NovaLanternSizes + size) * NovaLanternSwings + swing + NovaLanternSwings div 2, across, down);
}

// On the title, in the menu and on the way from there into the game nothing runs that is his, and the place draws him itself, from behind (NovaVista_DrawHero).
// `walk` counts his steps, -1 when he stands. Answers what LanternPlace is in the game
function NovaLantern_DrawBefore(x, y, walk, lamp, swing) {
    static low = [1, 0, -1, 1, 1, 0, -1, 1];
    if (!global.NovaHDView || lamp < 0) return undefined;
    var across = x - 8, down = y - 9, hangs = round(swing);
    if (walk >= 0) {
        var picture = floor(walk) mod 8;
        down += low[picture];
        hangs = clamp(hangs + NovaLantern_Sway(picture, 8), -2, 2);
    }
    NovaLantern_DrawIt(lamp, hangs, across, down);
    NovaLantern_DrawFlame(lamp, hangs, NovaVista_Lantern(), across, down);
    return [across + hangs - x, down + 5 - y];
}
