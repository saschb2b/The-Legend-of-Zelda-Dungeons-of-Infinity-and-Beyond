// The small lantern at Link's belt, which only the HD-2D view shows: the candle that he starts with, or the blue oil lamp. In the game it works from his
// bag, and nothing on him says where his light comes from. It hangs at the back of his belt, a little to the side without the shield: from behind all of
// it is seen on his tunic, from the side behind his hip, and from the front it looks out beside his leg. There no hand, no blade and no shield meets it. It
// goes up and down with his hip, and swings by whole pixels. The rules know nothing of it, and it throws no dice.

#macro NovaLanternCarries (LinkState.VideoGame + 1)  // how he walks with something over his head,
#macro NovaLanternCharges (LinkState.VideoGame + 2)  // and with his sword held out
#macro NovaLanternSwings 5  // so many pictures it has: from two pixels to the left to two to the right,
#macro NovaLanternSizes 4   // and so many times that what burns in it

global.NovaLantern = true;  // whether the player wants to see it, `Options > Game`. Only its pictures are gone without that, and his light stays as it is

// For his Create event
function NovaLantern_Create() {
    LanternSwing = 0;          // how far its lower end hangs beside its ring, in pixels
    LanternSpeed = 0;
    LanternWas = undefined;    // what he did in the step before
    LanternPlace = undefined;  // of its flame, from his own place, and 1 if that is before him, -1 if it is behind him. The view reads it, because his
                               // light comes from there
}

// Whether he has one that anybody can see
function NovaLantern_IsWorn(doing) {
    if (!NovaHD_On() || global.Inventory.ItemData[ItemClass.Lamp].Index < 0 || Cape || AghanimTakingItems) return false;
    switch (doing) {
        case LinkState.Dead:
        case LinkState.Falling:
        case LinkState.FallingOverEdge:
        case LinkState.VideoGame: return false;
        case LinkState.Descending: return DescendingPhase == 1 && DescendingLocation == TOP && image_index < 20;  // In a lower wall one sees only his head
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
    var side = NovaThird_Seen(Facing);  // as he is drawn
    var was = LanternWas, now = {x: x, y: y, across: undefined, down: 0, side: side, doing: State, lights: instance_exists(oLampFlame)};
    LanternWas = now;
    if (was == undefined) return;
    var out = NovaLantern_Out(side), kick = 0;
    if (abs(x - was.x) < 8 && abs(y - was.y) < 8) {  // else he was put somewhere else
        var went = NovaThird_SeenWay(x - was.x, y - was.y);
        if (was.across == undefined) {
            now.across = went[0];
            now.down = went[1];
            return;
        }
        now.across = lerp(was.across, went[0], 0.5);  // He goes by whole pixels, not by the same number in every step
        now.down = lerp(was.down, went[1], 0.5);
        kick = (was.across - now.across) * 0.42 + abs(was.down - now.down) * 0.37 * out;
    } else {
        now.across = 0;
    }
    if (side != was.side) kick += 0.55 * out;
    if (State != was.doing && NovaLantern_IsSudden(State)) kick += 0.6 * out;
    if (State == LinkState.SwordSpin) kick += 0.17 * out;
    if (now.lights && !was.lights) kick += 0.6 * (side == LEFT ? -1 : (side == RIGHT ? 1 : -out));  // towards the torch, over to which a flame jumps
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

// How much lower his hip is than in somebody who stands, in each picture of what he does: seen from behind, from the front and from the side, how much
// further ahead it is there, and from the front how much closer to his middle it hangs: where he is narrower, so that its ring stays behind him, and where the
// arm on that side holds something. Where nothing is said it is the same
function NovaLantern_Hips() {
    var hips = array_create(NovaLanternCharges + 1, [[0], [0], [0], [0], [0]]);
    hips[LinkState.Walking] = [[1, 0, -1, 1, 1, 0, -1, 1], [1, 0, -1, 1, 1, 0, -1, 1], [0, -1, -1, 0, 0, -1, -1, 0], [0, 0, 0, 0, 0, 0, 0, -1], [0]];
    hips[LinkState.AutoMove] = hips[LinkState.Walking];
    hips[NovaLanternCarries] = [[0, 1, 1, 0, 1, 1], [0, 1, 1, 0, 1, 1], [0, 1, 1], [0], [0]];
    hips[NovaLanternCharges] = [[1, 1, 0, 1, 1, 0], [1, 1, 0, 1, 1, 0], [1, 1, 0], [0], [1]];
    hips[LinkState.Hit] = [[-1], [-1], [-1], [0], [0]];
    hips[LinkState.PickUp] = [[1, 1, 1, 1, 0, 0], [0, 1, 1, 1, 0, 0], [1, 1, 1, 1, 0, 0], [0], [0, 0, 0, 0, 1, 1]];
    hips[LinkState.PutDown] = hips[LinkState.PickUp];
    hips[LinkState.Pushing] = [[1], [0, 1, 1], [-1, 0, 1, -1, 0], [-1], [1, 1, 0]];
    hips[LinkState.HoldingItem] = [[0], [0], [0], [0], [1]];
    hips[LinkState.Sword] = [[1, 1, 0, 0, -1, -3, -3, -3, -3, -1, 0, 0, 0, 0], [0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0], [1], [0, 0, 2, 2, 1, 2, 2, 2, 2, 1, 0, 0, 0, 0], [1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2]];
    hips[LinkState.SwordPoke] = [[0, -1, 0], [0, 1, 0], [1], [0, 1, 0], [1, 2, 1]];
    hips[LinkState.SwordSpin] = [[0], [0], [0], [0], [1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1]];
    hips[LinkState.Star] = [[0], [0], [0], [0], [1]];
    hips[LinkState.Throwing] = [[0], [0], [0], [0], [1, 0, 0]];
    hips[LinkState.Bow] = [[0, 1, 0, 0, 0, 0], [0], [-1, 1, 0, 0, 0, 0], [0, 1, 0, 0, 0, 0], [1]];
    hips[LinkState.Boomerang] = [[1, 0, 0], [0, 1, 1], [0, 1, 1], [-1, 1, 1], [1, 2, 2]];
    hips[LinkState.Hookshot] = [[0], [1], [1], [1], [2]];
    hips[LinkState.Rod] = [[1, 0, 1, 1, 1], [0, 0, 1, 1, 1], [1], [-1, 1, 1, 1, 1], [1, 2, 2, 2, 2]];
    hips[LinkState.Powder] = [[1, 0, -1, 0, 0, 0], [0, 0, 1, 0, 0, 0], [1, 1, 1, 0, 0, 0], [0, 2, 1, 0, 0, 0], [1, 1, 2, 1, 1, 1]];
    return hips;
}

// Where it is in each of his pictures on the way down through a door in the upper wall. There he goes away from us first and turns to the left then
function NovaLantern_GoDown() {
    static across = [-2, -2, -2, -2, -2, -2, 0, 0, -1, -2, -2, -3, -5, -1, -2, -3, -4, -4, -5, -7];
    static down = [-5, -7, -8, -7, -8, -10, -9, -9, -11, -8, -10, -9, -11, -9, -10, -10, -10, -8, -9, -9];
    var picture = floor(image_index);
    return [across[picture], down[picture]];
}

// For his Draw event, before his body and after it: seen from the front it hangs behind him. Answers whether it was drawn. The stair between two floors says by
// itself what he does there
function NovaLantern_Draw(is_first, doing = State, side = Facing, picture = floor(image_index)) {
    static hips = NovaLantern_Hips();
    static beside = [0, -2, 6, 6, -5];            // its ring, seen from UP, DOWN, LEFT and RIGHT
    static next = [NONE, RIGHT, LEFT, UP, DOWN];  // He spins from each to this one,
    static around = [DOWN, LEFT, UP, RIGHT];      // and with a star around himself
    if (!NovaLantern_IsWorn(doing)) {
        LanternPlace = undefined;
        return false;
    }

    switch (doing) {
        case LinkState.SwordSpin: if (picture < 12) repeat (max(picture div 2 - 2, 0)) side = next[side]; break;
        case LinkState.Star: side = around[picture div 2 % 4]; break;
        case LinkState.Shocked:
        case LinkState.HoldingItem: side = DOWN; break;
        case LinkState.Descending: side = UP; break;
    }
    // Before he spins he winds up. From the front his back turns to his other side then, and from the left his arm goes past the lantern
    var winds = doing == LinkState.SwordSpin && (picture < 4 || picture > 11);
    if (is_first != (side == DOWN || (winds && side == LEFT))) return false;

    var out = NovaLantern_Out(side), walks = doing == LinkState.Walking || doing == LinkState.AutoMove;
    if (walks && SwordCharge > 0) doing = NovaLanternCharges;
    else if (walks && ItemHolding != noone) doing = NovaLanternCarries;
    var hip = hips[doing], low = hip[side == UP ? 0 : (side == DOWN ? 1 : 2)], ahead = hip[3], narrow = hip[4];
    var pictures = array_length(low), high = low[picture % pictures];
    var across = beside[side], down = high - 5, swing = clamp(round(LanternSwing) + NovaDraught_Lantern(), -2, 2);
    if (InWater) down -= 2;
    if (side == DOWN) {
        // Behind him, where his hip holds its lower end a pixel further out: so far that the lower side of his arm leaves its light free (Figures::draw_card).
        // While he walks it only goes in from there, with every step, or it would look as if he carried it. When he stops it swings out, and his hand stays
        if (doing == LinkState.HoldingItem || (winds && picture > 0 && picture < 3)) out = -1;  // There he turns his other side to us
        var falls = high < low[(picture + 1) % pictures], far = walks ? min(swing, 0) - (falls ? 1 : 0) : swing * out;
        across = out * (across - narrow[picture % array_length(narrow)] + min(far + 1, 0));
        swing = out * clamp(far + 1, 0, 2);
    } else {
        // To and fro with his steps. Seen from the side it only comes after him, and from behind his back turns it away from the hand that comes to us
        var step = walks ? NovaLantern_Sway(picture, pictures) : 0;
        if (side != UP) across -= ahead[picture % array_length(ahead)] * out;
        if (winds && side == LEFT) across -= picture % 3 == 0 ? 2 : 1;  // so that his arm covers the ring
        swing = clamp(swing + (side == UP ? -step : abs(step) * out), -2, 2);
    }
    if (doing == LinkState.Descending) {
        var place = NovaLantern_GoDown();
        across = place[0];
        down = place[1];
    }

    var lamp = global.Inventory.ItemData[ItemClass.Lamp].Index;
    Link_PixelRender();
    NovaLantern_DrawIt(lamp, swing, x + across, y + down);
    shader_reset();
    NovaLantern_DrawFlame(lamp, swing, NovaHD_Lantern(), x + across, y + down);
    LanternPlace = [across + swing, down + 3, side == DOWN ? -1 : 1];
    return true;
}

function NovaLantern_Sway(picture, pictures) { return round(0.9 * sin(2 * pi * (picture + 0.5) / pictures)); }

// With its ring there, if the player wants to see it. `lamp` is the number of his lamp in the game, and `burns` how large its flame is, from 0 to 1
function NovaLantern_DrawIt(lamp, swing, across, down) {
    if (global.NovaLantern) draw_sprite(sNovaLantern, NovaLantern_Picture(lamp, swing), across, down);
}
function NovaLantern_DrawFlame(lamp, swing, burns, across, down) {
    if (global.NovaLantern) draw_sprite(sNovaLantern_Light, NovaLantern_LightPicture(lamp, swing, burns), across, down);
}
function NovaLantern_Picture(lamp, swing) { return min(lamp, 1) * NovaLanternSwings + swing + NovaLanternSwings div 2; }
function NovaLantern_LightPicture(lamp, swing, burns) {
    var size = burns < 0.05 ? 0 : (burns < 0.4 ? 1 : (burns < 0.8 ? 2 : 3));
    return (min(lamp, 1) * NovaLanternSizes + size) * NovaLanternSwings + swing + NovaLanternSwings div 2;
}

// For the picture beside its option: the hero from behind in his light, which stays when the lantern goes. (px, py) is the ground between his feet
function NovaLantern_DrawSample(px, py, scale) {
    NovaSoft_Draw(NovaSoft.Pool, px - 17 * scale, py - 7 * scale, 34 * scale, 13 * scale, #FFB868, 0.42);
    NovaOptions_DrawHero(global.LinkCharacterIndex, NovaPose.Up, px, py, scale);
    if (!global.NovaLantern) return;
    var lamp = max(instance_exists(oGame) ? global.Inventory.ItemData[ItemClass.Lamp].Index : global.NovaVista_Lamp, 0), swing = round(1.4 * sin(current_time / 420));
    var across = NovaUI_SnapX(px - NovaFigureW / 2 * scale) + 10 * scale, down = NovaUI_SnapY(py - (NovaFigureH - 2) * scale) + 20 * scale;
    NovaUI_Sprite(sNovaLantern, NovaLantern_Picture(lamp, swing), across, down, scale, 1, c_white, 0, 0);
    NovaUI_Sprite(sNovaLantern_Light, NovaLantern_LightPicture(lamp, swing, 1), across, down, scale, 1, c_white, 0, 0);
}

// On the title, in the menu and on the way from there into the game nothing runs that is his, and the place draws him itself, from behind (NovaVista_DrawHero).
// `walk` counts his steps, -1 when he stands. Answers what LanternPlace is in the game
function NovaLantern_DrawBefore(x, y, walk, lamp, swing) {
    static low = [1, 0, -1, 1, 1, 0, -1, 1];
    if (!global.NovaHDView || lamp < 0) return undefined;
    var across = -2, down = -5, hangs = round(swing);
    if (walk >= 0) {
        var picture = floor(walk) mod 8;
        down += low[picture];
        hangs = clamp(hangs - NovaLantern_Sway(picture, 8), -2, 2);
    }
    NovaLantern_DrawIt(lamp, hangs, x + across, y + down);
    NovaLantern_DrawFlame(lamp, hangs, NovaVista_Lantern(), x + across, y + down);
    return [across + hangs, down + 3, 1];
}
