// What comes through a wall, for whoever stands still beside it: a little air where there is a passage that nobody sees, the breath of somebody large who
// sleeps, light under a door and whoever goes past in it. All of it is true, and nothing says what it means (docs/DIRECTION.md, key discovery). No rule changes
// by it, no dice are thrown for it, and whoever walks on has missed it. What one hears of a whole room is in NovaListen.gml.

enum NovaComes {
    None,
    Air,     // through a wall that is none, a door that nobody sees, or roots with a way behind them
    Breath,  // of somebody who sleeps in the next room
    Gap      // under a shut door: light of the next room, somebody who goes past, something that glitters
}

// How somebody goes past behind a door
enum NovaGoes {
    None,
    Boots,   // two feet, one after the other
    Heavy,   // the same of somebody very large
    Paws,    // It runs, stops, and runs on
    Hops,    // All of its body comes down at once
    Crawls,  // something long
    Wings    // Only to be heard
}

#macro NovaDraughtWaits 60   // steps for which he has to stand still
#macro NovaDraughtNobody 99  // Nobody is in that gap

// For the hero's End Step event. Of those who play together each stands still for himself, and has an oNovaDraught of his own
function NovaDraught_Step() {
    static rests = [{steps: 0, x: 0, y: 0}, {steps: 0, x: 0, y: 0}, {steps: 0, x: 0, y: 0}, {steps: 0, x: 0, y: 0}];
    if (global.Paused) return;
    var rest = rests[beyond_party_now()], is_still = State == LinkState.Standing && x == rest.x && y == rest.y && InDoorPassage == 0 && oCamera.RoomTransition == NONE;
    if (NovaParty_IsOn() && NovaDoes != NovaPartyDoes.Himself) is_still = false; // a light, or his friend carries him
    var stands = is_still ? rest.steps + 1 : 0;
    rest.steps = stands;
    rest.x = x;
    rest.y = y;
    NovaListen_Step(stands);
    if (stands < NovaDraughtWaits || stands mod 20 != 0 || instance_exists(oNovaDraught) || NovaKnock_IsFight()) return;
    var found = NovaDraught_Find();
    if (found == noone) return;
    var at = NovaDraught_Place(found);
    instance_create_layer(at.x, at.y, "ObjsFloor_" + GetFloorLevelString(FloorLevel), oNovaDraught,
        {FloorLevel: FloorLevel, y_base: at.y, Door: found, Comes: NovaDraught_Of(found), Much: NovaDraught_Much(found), Way_x: at.way_x, Way_y: at.way_y});
}

// The nearest door at which there is something, or noone. It is never more than one
function NovaDraught_Find() {
    var nearest = 1, found = noone;
    with (oDoor) {
        if (RoomIndex != global.CurrentRoomIndex || FloorLevel != oLink.FloorLevel || NovaDraught_Of(id) == NovaComes.None) continue;
        var far = NovaDraught_Far(id);
        if (far > nearest) continue;
        nearest = far;
        found = id;
    }
    return found;
}

// What there is to feel at this door
function NovaDraught_Of(door) {
    var to = door.ConnectedRoomIndex, rooms = global.Level.Rooms;
    if (to < 0 || to >= global.Level.RoomCount) return NovaComes.None;
    switch (door.Status) {
        // In the maze of the mines there are eighty more of them, from one passage to the next. A room that is hidden is something else
        case DoorStatus.Secret_Closed: return max(rooms[to].Secret, rooms[door.RoomIndex].Secret) > 0 ? NovaComes.Air : NovaComes.None;
        case DoorStatus.Secret_Open: return door.SecretType == SecretDoor.Illusion ? NovaComes.Air : NovaComes.None;
        case DoorStatus.Curtain: return NovaComes.Air;  // Only roots that hide a door have made it one of these
        case DoorStatus.Open: return to == global.Level.RoomIndex_Boss && !rooms[to].Visited && NovaDraught_Sleeper() >= 0 ? NovaComes.Breath : NovaComes.None;
        case DoorStatus.Closed:
        case DoorStatus.Locked: return NovaDraught_Shine(door) > 0 || array_length(NovaDraught_Room(to).who) > 0 ? NovaComes.Gap : NovaComes.None;
    }
    return NovaComes.None;
}

// Who sleeps at the end of this floor: 0 stone, 1 under the sand, 2 a worm, -1 nobody
function NovaDraught_Sleeper() {
    switch (global.Level.Index) {
        case DungeonLevel.CastleJails: return 0;
        case DungeonLevel.LanmolasLair: return 1;
        case DungeonLevel.MoldormsLair: return 2;
    }
    return -1;
}

// How much light there is under a shut door. Where it is light, too, one hardly sees it, and a dark room has none
function NovaDraught_Shine(door) {
    var rooms = global.Level.Rooms;
    return rooms[door.ConnectedRoomIndex].Lighting ? 0 : (rooms[door.RoomIndex].Lighting ? 1 : 0.55);
}

// What was in a room when it fell asleep, for nobody who sleeps can be asked: who goes about in there, and whether there is gold in it. `now`: from now on it is this
function NovaDraught_Room(room, now = undefined) {
    static level = -1, rooms = [], empty = {who: [], gold: false};
    if (level != global.Level) {
        level = global.Level;
        rooms = array_create(global.Level.RoomCount, empty);
    }
    if (now != undefined) rooms[room] = now;
    return rooms[room];
}

// For Dungeon_RoomDeActivate, before all that is in this room falls asleep
function NovaDraught_Remember(room) {
    if (room < 0 || room >= global.Level.RoomCount) return;
    var it = {who: [], gold: false};
    with (oEnemy) {
        if (RoomIndex != room || !Enemy_GoodForSpecialAttack(object_index)) continue;
        var goes = NovaDraught_Goes(object_index);
        if (goes != NovaGoes.None && !array_contains(it.who, goes)) array_push(it.who, goes);
    }
    // A chest that is still shut. What only a switch will show is not there yet
    with (oItem_Treasure) if (WallInst != noone && visible && image_index < 1 && Dungeon_GetRoomIndex(x, y) == room) it.gold = true;
    with (oTreasureLarge) if (visible && image_index < 1 && Dungeon_GetRoomIndex(x, y) == room) it.gold = true;
    NovaDraught_Room(room, it);
}

// Who floats, waits under the ground or stands there like a statue is not to be noticed
function NovaDraught_Goes(enemy) {
    switch (enemy) {
        case oEnemy_Soldier_Simple:
        case oEnemy_Soldier_Advanced:
        case oEnemy_Soldier_Mace:
        case oEnemy_Soldier_Slasher:
        case oEnemy_FootSoldier:
        case oEnemy_Skeleton:
        case oEnemy_Gibdo:
        case oEnemy_Goriya:
        case oEnemy_Zazak: return NovaGoes.Boots;
        case oEnemy_Hinox: return NovaGoes.Heavy;
        case oEnemy_Rat:
        case oEnemy_Crab:
        case oEnemy_HardhatBeetle:
        case oEnemy_Octorok:
        case oEnemy_Kodongo:
        case oEnemy_Helmasaur: return NovaGoes.Paws;
        case oEnemy_BuzzBlob:
        case oEnemy_Buzz:
        case oEnemy_Popo:
        case oEnemy_Ropa:
        case oEnemy_Tektite:
        case oEnemy_Pikit:
        case oEnemy_SnapDragon: return NovaGoes.Hops;
        case oEnemy_Rope:
        case oEnemy_Moldorm: return NovaGoes.Crawls;
        case oEnemy_Keese: return NovaGoes.Wings;
    }
    return NovaGoes.None;
}

// A gap lets more through than a door that is shut so well that nobody sees it, and two steps away there is less of it
function NovaDraught_Much(door) {
    var much = door.Status == DoorStatus.Curtain ? 0.9 : (door.Status == DoorStatus.Secret_Closed && door.SecretType == SecretDoor.Blank ? 0.75 : 1);
    return much * (1 - 0.25 * NovaDraught_Far(door));
}

// Where the opening of a door meets the floor of its room, and the way through it
function NovaDraught_Place(door) {
    switch (door.Location) {
        case "Top": return {x: door.x + 16, y: door.y + 24, way_x: 0, way_y: -1};
        case "Bottom": return {x: door.x + 16, y: door.y, way_x: 0, way_y: 1};
        case "Left": return {x: door.x + 24, y: door.y + 16, way_x: -1, way_y: 0};
    }
    return {x: door.x, y: door.y + 16, way_x: 1, way_y: 0};
}

// How far away he stands: 0 right before it, 1 where the last of it can be felt
function NovaDraught_Far(door) {
    var at = NovaDraught_Place(door), out, aside;
    if (at.way_x == 0) {
        out = at.way_y < 0 ? oLink.y - at.y - 17 : at.y - oLink.y - 4;  // So near does the wall let him
        aside = oLink.x - at.x;
    } else {
        out = at.way_x < 0 ? oLink.x - at.x - 11 : at.x - oLink.x - 10;
        aside = oLink.y - 6 - at.y;
    }
    return max(abs(out), abs(aside)) / NovaDraught_Reach(door);
}

// From how many pixels away one feels it: two steps, and three from the doorway to somebody that large. A crack and roots everybody sees, so there it is almost
// four: whoever has seen the leaf go to a few of them knows what it means before a wall that shows nothing
function NovaDraught_Reach(door) {
    if (door.Status == DoorStatus.Open) return 48;
    return door.Status == DoorStatus.Curtain || (door.Status == DoorStatus.Secret_Closed && door.SecretType == SecretDoor.Crack) ? 60 : 36;
}

// --- The place itself, for the events of oNovaDraught ----------------------------------------------------------------

function NovaDraught_Begin() {
    AnimationEndDestroy = false;
    Age = 0;
    There = 0;                        // from 0 to 1, how much of it has come. Nothing here begins or ends at once,
    IsHere = true;                    // and it goes as soon as he does
    Air = 0;                          // how strongly it draws towards the opening, or, below 0, out of it
    Shake = 0;                        // something heavy moves
    Puff = 0;                         // the how manieth, for the grains of dust,
    PuffMuch = 0;                     // how strong it gets,
    PuffAt = -1;                      // and from 0 to 1 how much of it has passed
    Crumbs = 0;                       // that have come loose over the door
    FootA = NovaDraughtNobody;        // of somebody behind a shut door, in pixels from its middle, and both feet,
    FootB = NovaDraughtNobody;
    FootWide = 1.2;                   // each of them so wide to both sides
    Glint = 0;                        // where something glitters there,
    GlintA = 0;                       // and how brightly, in three pieces, because the edge of the door is before it
    GlintB = 0;
    GlintC = 0;
    Shine = Comes == NovaComes.Gap ? NovaDraught_Shine(Door) : 0;
    Leaf = Comes == NovaComes.Air ? 21 : 13;  // pixels from the wall
    // and from the middle, where he does not stand and does not hide it
    if (Way_x == 0) LeafAside = oLink.x > x ? -11 : 11;
    else LeafAside = oLink.y - 6 > y + 3 ? -13 : 14;
    if (!NovaDraught_IsFree(LeafAside) && NovaDraught_IsFree(-LeafAside)) LeafAside = -LeafAside;
    Voice = -1;
}

// Whether nothing stands where the leaf lies then, and between it and the wall
function NovaDraught_IsFree(aside) {
    static kinds = [oWall, oPickupObj];
    var px = x - Way_x * 13 + (Way_x == 0 ? aside : 0), py = y - Way_y * 13 + (Way_x == 0 ? 0 : aside), wide = Way_x == 0 ? 3 : 9, high = Way_x == 0 ? 9 : 3;
    for (var i = 0; i < array_length(kinds); i++) if (collision_rectangle(px - wide, py - high, px + wide, py + high, kinds[i], false, true) != noone) return false;
    return true;
}

function NovaDraught_Blow() {
    // One round of it: at which step, for how long, how strongly. Through a wall that is none it blows more often
    static air = [[0, 58, 1], [58, 22, -0.3], [92, 40, 0.6], [186, 62, 0.95], [248, 22, -0.3], [300, 38, 0.5], [352, 56, 1], [408, 20, -0.25], [470, 44, 0.7]];
    static open = [[0, 58, 1], [58, 18, -0.2], [84, 50, 0.85], [142, 72, 1], [222, 24, -0.3], [268, 50, 0.7], [336, 64, 1], [404, 20, -0.25], [446, 56, 0.8]];
    static breaths = [[], [[10, 110, -0.35], [98, 134, -0.3]], [[4, 100, 0.75], [120, 160, -1]]];
    static shakes = [[[6, 84, 0.45], [96, 22, 1]], [[8, 108, 0.7], [96, 136, 0.6]], []];
    static rounds = [560, 500, 390], sounds = [Sound_NovaSleep_Stone, Sound_NovaSleep_Sand, Sound_NovaSleep_Breath];
    if (global.Paused) return;
    IsHere = instance_exists(Door) && instance_exists(oLink) && Door.RoomIndex == global.CurrentRoomIndex && oCamera.RoomTransition == NONE
        && NovaDraught_Of(Door) == Comes && NovaDraught_Far(Door) < 1.3 && !NovaKnock_IsFight();
    There = clamp(There + (IsHere ? 1 / 36 : -1 / 24), 0, 1);
    if (There <= 0) {
        if (Voice >= 0) audio_sound_gain(Voice, 0, 300);
        instance_destroy();
        return;
    }
    if (Comes == NovaComes.Gap) {
        NovaDraught_Peek();
        Age++;
        return;
    }
    var who = NovaDraught_Sleeper(), is_breath = Comes == NovaComes.Breath, at = Age mod (is_breath ? rounds[who] : 540);
    if (is_breath) {
        if (at == 0 && IsHere) Voice = audio_play_sound(sounds[who], 1, false, min(1.25 * NovaDraught_Loud(), 1));
        if (at == (who == 0 ? 97 : 122) && IsHere) {
            NovaPulse(0.15, 0);
            Crumbs += 5;
        }
    }
    var is_open = Comes == NovaComes.Air && Door.Status == DoorStatus.Secret_Open, puffs = is_breath ? breaths[who] : (is_open ? open : air);
    Air = 0;
    PuffAt = -1;
    for (var i = 0; i < array_length(puffs); i++) {
        var since = (at - puffs[i][0]) / puffs[i][1];
        if (since < 0 || since >= 1) continue;
        if (since == 0) {
            Puff++;
            PuffMuch = puffs[i][2] * Much;
        }
        PuffAt = since;
        Air = puffs[i][2] * Much * There * sin(pi * power(since, 0.75));
    }
    Shake = 0;
    if (is_breath) for (var i = 0; i < array_length(shakes[who]); i++) {
        var since = (at - shakes[who][i][0]) / shakes[who][i][1];
        if (since >= 0 && since < 1) Shake = shakes[who][i][2] * There * sin(pi * power(since, 0.5));
    }
    if (Shake > 0.3 && Age mod 16 == 0) Crumbs++;
    // It slides when the air is strong enough. To a wall that is none it goes faster and faster, through the middle of the opening, and is gone after some four seconds
    var slides = is_open ? 0.5 - 0.3 * clamp(Leaf / 21, 0, 1) : (is_breath ? 0.1 : 0.2);
    if (abs(Air) > 0.12) Leaf = clamp(Leaf - Air * slides, is_open ? -12 : 6, 24);
    if (is_open && Leaf < 16) LeafAside *= 1 - 0.012 * max(Air, 0);
    Age++;
}

// How loud something is that sounds behind this door
function NovaDraught_Loud() { return (0.55 + 0.45 * (1 - min(NovaDraught_Far(Door), 1))) * NovaListen_Over(); }

// Somebody goes past behind the door, each in their own way, and when they come back they stay there for a moment. And gold throws the light back now and then
function NovaDraught_Peek() {
    static glints = [[96, -5, 1], [286, 2, 1.06], [372, 6, 0.97]];  // when, where, and how high it sounds
    var inside = NovaDraught_Room(Door.ConnectedRoomIndex), many = array_length(inside.who), turn = Age div 330, since = Age mod 330 - 40;
    var way = turn mod 2 == 0 ? 1 : -1, waits = turn mod 2 == 0 ? 0 : 100;
    FootA = NovaDraughtNobody;
    FootB = NovaDraughtNobody;
    GlintA = 0;
    GlintB = 0;
    GlintC = 0;
    if (many > 0 && since >= 0) switch (inside.who[(turn div 2) mod many]) {
        case NovaGoes.Boots: NovaDraught_Walk(since, way, waits, 15, 1); break;
        case NovaGoes.Heavy: NovaDraught_Walk(since, way, waits, 23, 1.7); break;
        case NovaGoes.Paws: NovaDraught_Run(since, way, waits); break;
        case NovaGoes.Hops: NovaDraught_Hop(since, way, waits); break;
        case NovaGoes.Crawls: NovaDraught_Crawl(since, way); break;
        case NovaGoes.Wings: if (since == 0) NovaDraught_Sound(Sound_NovaFlutter, 0, way > 0 ? 1 : 1.09); break;
    }
    if (Shine <= 0 || !inside.gold) return;
    for (var i = 0; i < array_length(glints); i++) {
        var at = Age mod 440 - glints[i][0];
        if (at < 0 || at >= 20) continue;
        if (at == 0) NovaDraught_Sound(Sound_NovaGlint, 0, glints[i][2]);
        Glint = glints[i][1];
        GlintA = NovaDraught_Bright(at);
        GlintB = NovaDraught_Bright(at - 5);
        GlintC = NovaDraught_Bright(at - 10);
    }
}

// One piece of what glitters, so many steps after it has begun
function NovaDraught_Bright(since) { return There * sin(pi * clamp(since / 10, 0, 1)); }

// So many pixels from the middle of the door
function NovaDraught_Sound(sound, aside, high) {
    if (IsHere) audio_play_sound(sound, 1, false, NovaDraught_Loud() * (1 - min(abs(aside), 24) / 40), 0, high);
}

// One foot stands while the other goes on. `waits`: for so many steps both stand in the middle, `pace`: so many take one step of his
function NovaDraught_Walk(since, way, waits, pace, large) {
    var at = since < 3 * pace ? since : max(3 * pace, since - waits), step = at div pace;
    if (at > 7 * pace) return;
    var feet = [0, 0];
    for (var i = 0; i < 2; i++) {
        var part = at / pace + i, whole = floor(part / 2);
        feet[i] = way * (-18 - 7 * i + 14 * (whole + clamp(part - 2 * whole - 1, 0, 1)));
    }
    FootA = feet[0];
    FootB = feet[1];
    FootWide = 1.2 * large;
    if (at > 0 && at mod pace == 0 && (since <= 3 * pace || since > 3 * pace + waits)) NovaDraught_Sound(Sound_NovaStep, feet[step mod 2], (0.94 + 0.03 * (step mod 5)) * (large > 1 ? 0.75 : 1));
}

// It runs, stops, looks around, and runs on
function NovaDraught_Run(since, way, waits) {
    var on = 54 + waits;
    if (since > on + 26) return;
    FootA = way * (since < 24 ? since - 27 : (since < on ? ((since div 13) mod 4 == 3 ? -2 : -3) : 1.1 * (since - on) - 3));
    FootWide = 2.4;
    if (since == 0 || since == on) NovaDraught_Sound(Sound_NovaPatter, 8, since == 0 ? 1 : 1.05);
}

// While it is in the air there is light under it
function NovaDraught_Hop(since, way, waits) {
    var at = since < 108 ? since : max(108, since - waits), part = min((at mod 36) / 15, 1);
    if (at >= 180) return;
    FootA = way * (10 * (at div 36 + part) - 25);
    FootWide = 4.2 - 3.6 * sin(pi * part);
    if (at mod 36 == 15) NovaDraught_Sound(Sound_NovaPlop, FootA, 0.95 + 0.04 * ((at div 36) mod 3));
}

function NovaDraught_Crawl(since, way) {
    if (since > 150) return;
    FootA = way * (0.43 * since - 32 + 1.4 * sin(since * 0.21));
    FootWide = 7;
    if (since == 0) NovaDraught_Sound(Sound_NovaSlither, 0, way > 0 ? 1 : 1.05);
}

// --- How it looks in the flat view -----------------------------------------------------------------------------------
// In the HD-2D view the program draws all of this itself (engine/view/effects_draught.cpp), but for what is loose at the hero

function NovaDraught_Draw() {
    gpu_set_colorwriteenable(true, true, true, false);  // The picture stays opaque, or it would get darker where something clear lies on it
    if (Comes == NovaComes.Gap) NovaDraught_DrawGap();
    else {
        NovaDraught_DrawDust();
        NovaDraught_DrawLeaf();
    }
    gpu_set_colorwriteenable(true, true, true, true);
}

function NovaDraught_DrawDust() {
    static grains = [[-11, 26, 9, 0], [6, 31, 14, 0.12], [-3, 20, 5, 0.05], [13, 24, 11, 0.2], [-7, 33, 3, 0.26], [2, 16, 16, 0.3], [9, 29, 7, 0.08]];  // aside, out, high, from when on
    static dust = make_color_rgb(216, 208, 176);
    if (PuffAt >= 0) for (var i = 0; i < array_length(grains); i++) {
        var grain = grains[(i + Puff * 3) mod array_length(grains)], since = (PuffAt - grain[3]) / 0.7;
        if (i >= 5 || since <= 0 || since >= 1) continue;
        var out = grain[1] - (Air >= 0 ? since : 1 - since) * 15, aside = grain[0] * (1 - 0.35 * since);
        var px = x - Way_x * out + (Way_x == 0 ? aside : 0), py = y - Way_y * out + (Way_x == 0 ? 0 : aside) - grain[2];
        draw_sprite_ext(sPixel, 0, floor(px), floor(py), 1, 1, 0, dust, 0.8 * min(abs(Air) * 1.4, 1) * sin(pi * since));
    }
    // What comes loose over the door falls down, lies there and is gone
    if (Shake > 0.3 && Way_y < 0) for (var i = 0; i < 3; i++) {
        var falls = (Age + 17 * i) mod 48, aside = ((Age + 17 * i) div 48 * 7 + 5 * i) mod 19 - 9;
        draw_sprite_ext(sPixel, 0, x + aside, y - 17 + min(floor(0.03 * falls * falls), 17), 1, 1, 0, dust, min(2 * Shake, 1) * clamp((48 - falls) / 20, 0, 0.9));
    }
}

function NovaDraught_DrawLeaf() {
    static light = make_color_rgb(200, 136, 56), dark = make_color_rgb(112, 72, 24);
    if (Leaf <= 2.5) return;  // It is behind the wall's lowest stones
    var px = floor(x - Way_x * Leaf + (Way_x == 0 ? LeafAside : 0)), py = floor(y - Way_y * Leaf + (Way_x == 0 ? 0 : LeafAside)), much = There * min(1, (Leaf - 2.5) / 3.5);
    if (Shake > 0.4) py -= (Age div 4) mod 2;
    // It lies flat, and the air lifts one end of it
    var is_up = abs(Air) > 0.45, turned = ((floor(Leaf) div 3) mod 2 == 0);
    draw_sprite_ext(sPixel, 0, px - 2, py, 5, 1, 0, dark, much);
    draw_sprite_ext(sPixel, 0, px - 1, py - 1, 3, 1, 0, light, much);
    if (is_up) draw_sprite_ext(sPixel, 0, turned ? px + 1 : px - 2, py - 2, 2, 1, 0, light, much);
}

function NovaDraught_DrawGap() {
    static shine = make_color_rgb(248, 224, 152), gold = make_color_rgb(255, 248, 208), rows = [0.9, 0.35, 0.15];
    if (Shine > 0) for (var aside = -9; aside < 9; aside++) for (var i = 0; i < 3; i++) {
        if (i == 0 && (aside < -8 || aside > 7)) continue;
        NovaDraught_DrawDot(aside, i - 1, shine, There * Shine * rows[i] * NovaDraught_LightAt(aside + 0.5));
    }
    NovaDraught_DrawDot(Glint - 2, -1, gold, GlintA);
    NovaDraught_DrawDot(Glint, -1, gold, GlintB);
    NovaDraught_DrawDot(Glint + 2, -1, gold, GlintC);
}

// So many pixels beside the middle of the door and before it
function NovaDraught_DrawDot(aside, out, colour, much) {
    if (much <= 0) return;
    if (Way_x == 0) draw_sprite_ext(sPixel, 0, x + aside, Way_y < 0 ? y + out : y - 1 - out, 1, 1, 0, colour, much);
    else draw_sprite_ext(sPixel, 0, Way_x < 0 ? x + out : x - 1 - out, y + aside, 1, 1, 0, colour, much);
}

// How much of the light is left by whoever stands in it
function NovaDraught_LightAt(aside) { return min(clamp((abs(aside - FootA) - FootWide) / 2.4, 0.1, 1), clamp((abs(aside - FootB) - FootWide) / 2.4, 0.1, 1)); }

// Roots before an opening, for the Draw event of oCurtain. The loose ends of both bundles stir in the air, each in its own time
function NovaDraught_DrawRoots() {
    var air = 0, age = 0;
    with (oNovaDraught) if (Door == other.DoorInst) { air = Air; age = Age; }
    if (abs(air) < 0.15) {
        draw_sprite(sprite_index, image_index, x, y);
        return;
    }
    var hangs = Location == "Top" || Location == "Bottom", ends_first = Location == "Bottom" || Location == "Right", held = ends_first ? 16 : 0, loose = 16 - held, pull = air > 0.6 ? (ends_first ? 1 : -1) : 0;
    if (hangs) draw_sprite_part(sprite_index, image_index, 0, held, 32, 16, x, y + held);
    else draw_sprite_part(sprite_index, image_index, held, 0, 16, 32, x + held, y);
    for (var i = 0; i < 2; i++) {
        var aside = round(1.5 * abs(air) * sin(age * 0.13 + i * 2.1));
        if (hangs) draw_sprite_part(sprite_index, image_index, 16 * i, loose, 16, 16, x + 16 * i + aside, y + loose + pull);
        else draw_sprite_part(sprite_index, image_index, loose, 16 * i, 16, 16, x + loose + pull, y + 16 * i + aside);
    }
}

// --- What is loose at him --------------------------------------------------------------------------------------------

// The air that he stands in, or noone. While something is drawn one finds that of his friend, too
function NovaDraught_Own() {
    with (oNovaDraught) if (!NovaParty_IsOn() || beyond_party_whose(id) == beyond_party_now()) return id;
    return noone;
}

// How many pixels the end of his cap goes to the right and down in it
function NovaDraught_Cap() {
    with (NovaDraught_Own()) {
        var strong = abs(Air), much = strong > 0.66 ? 2 : (strong > 0.2 ? 1 : 0);
        if (Air < 0 && Comes == NovaComes.Air) much = min(much, 1);
        return [much * sign(Air) * Way_x, much * sign(Air) * Way_y];
    }
    return [0, 0];
}

// The lantern at his belt hangs on a strap (NovaLantern.gml). So many pixels it swings to the right in that air
function NovaDraught_Lantern() {
    with (NovaDraught_Own()) return abs(Air) > 0.4 && abs(x - oLink.x) > 6 ? sign(Air) * sign(x - oLink.x) : 0;
    return 0;
}

// Draws him as he stands, for his Draw event. The tip of his cap, her hair or a tail goes with the air, and half as far where it is held
function NovaDraught_DrawHero() {
    if (NovaOwn_DrawFlat(x, y)) return;
    // Of each character what is loose when he looks to the right, where it is held on the right, and from behind, where it is held above: x, y, wide, high
    static side = [[0, 3, 6, 8], [0, 2, 5, 11], [2, 16, 5, 5], [], [1, 12, 4, 6], [0, 3, 5, 9], [2, 3, 6, 6], [1, 12, 4, 6], [1, 18, 5, 5], []];
    static back = [[7, 7, 5, 6], [6, 6, 5, 6], [], [], [8, 14, 4, 4], [8, 6, 4, 6], [], [], [7, 20, 4, 3], []];
    var box = [], is_back = sprite_index == global.LinkSpr_Stand_Up, is_left = sprite_index == global.LinkSpr_Stand_Left;
    if (instance_exists(oNovaDraught) && NovaDraught_Own() != noone && floor(image_index) == 0) {
        if (is_back) box = back[global.LinkCharacterIndex];
        else if (is_left || sprite_index == global.LinkSpr_Stand_Right) box = side[global.LinkCharacterIndex];
        if (global.Xmas && global.LinkCharacterIndex == LinkCharacter.Link && array_length(box) > 0) box = is_back ? [7, 8, 5, 7] : [0, 3, 6, 10];
    }
    var goes = array_length(box) > 0 ? NovaDraught_Cap() : [0, 0], dx = goes[0], dy = goes[1];
    if (dx == 0 && dy == 0) {
        draw_sprite(sprite_index, image_index, x, y);
        return;
    }
    var wide = sprite_get_width(sprite_index), high = sprite_get_height(sprite_index), w = box[2], h = box[3], bx = is_left ? wide - box[0] - w : box[0], by = box[1];
    NovaDraught_Part(0, 0, wide, by, 0, 0);
    NovaDraught_Part(0, by + h, wide, high - by - h, 0, 0);
    NovaDraught_Part(0, by, bx, h, 0, 0);
    NovaDraught_Part(bx + w, by, wide - bx - w, h, 0, 0);
    var half_x = sign(dx) * (abs(dx) div 2), half_y = sign(dy) * (abs(dy) div 2);
    if (is_back) {
        var held = h div 2, loose = h - held;
        // What was behind it is like what is beside and below it, and where it is drawn out there is more of it
        for (var i = 1; i <= abs(dx); i++) {
            NovaDraught_Part(dx > 0 ? bx - 1 : bx + w, by + held, 1, loose, sign(dx) * i, 0);
            if (i <= abs(half_x)) NovaDraught_Part(dx > 0 ? bx - 1 : bx + w, by, 1, held, sign(dx) * i, 0);
        }
        for (var i = 1; i <= -dy; i++) NovaDraught_Part(bx, by + h, w, 1, 0, -i);
        for (var i = 0; i < dy; i++) NovaDraught_Part(bx, i < half_y ? by : by + held, w, 1, 0, i);
        NovaDraught_Part(bx, by, w, held, half_x, half_y);
        NovaDraught_Part(bx, by + held, w, loose, dx, dy);
        return;
    }
    var held = w div 2, loose = w - held, held_x = is_left ? bx : bx + loose, loose_x = is_left ? bx + held : bx, away = is_left ? 1 : -1;
    if (dx * away > 0) for (var i = 0; i < abs(dx); i++) {
        if (i < abs(half_x)) NovaDraught_Part(is_left ? held_x : held_x + held - 1, by, 1, h, away * i, 0);
        else NovaDraught_Part(is_left ? loose_x : loose_x + loose - 1, by, 1, h, away * i, 0);
    }
    NovaDraught_Part(held_x, by, held, h, half_x, half_y);
    NovaDraught_Part(loose_x, by, loose, h, dx, dy);
}

// A piece of him, so many pixels beside its place
function NovaDraught_Part(left, top, wide, high, dx, dy) {
    if (wide > 0 && high > 0) draw_sprite_part(sprite_index, image_index, left, top, wide, high, x - sprite_get_xoffset(sprite_index) + left + dx, y - sprite_get_yoffset(sprite_index) + top + dy);
}
