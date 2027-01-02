// Friends go wherever they want, each through his own door. Only what leads on for good waits for all who stand: the stairs, the door of a boss, the castle and the
// tent. Whoever is there first stands in it, the next ones right behind him, and at its frame glows a small light in the colour of each who is missing. As soon as the last one stands
// there as well all of them go, in the order in which they came.
// Functions of oLink, in his moment.

#macro NovaPartyBehind 40   // steps from the first one on a stair to the last one, both down and out of it again, whoever goes between them,
#macro NovaPartyQueue 14    // and pixels from each to the next
#macro NovaPartyMouth 30    // so many pixels before the hole in the castle's wall one is still seen,
#macro NovaPartyInto 0.7    // and so fast both go in
#macro NovaPartyFurther 10  // so many steps further into a room whoever has his friend right behind him goes

// Asked in each step in which he wants to go through. True as long as he has to wait. `stairs`: where they lie if it is one. Whoever has waited longest goes down first then,
// and the others right behind him. `row` says in which order they go
function NovaPartyDoors_Waits(door, stairs = NONE) {
    if (!NovaParty_IsOn()) return false;
    if (NovaBreach != noone) return true; // he is on his way through it
    if (stairs == TOP ? vy > 0 : (stairs == BOTTOM && vy < 0)) return true; // he has thought better of it, and walks away from them
    var party = global.NovaParty;
    party.row = [];
    if (!NovaParty_PlaysOn()) return false;
    if (NovaWaits != door) {
        NovaPartyDoors_LeaveLine();
        NovaTicket = ++party.tickets;
        NovaWaits = door;
    }
    if (array_length(NovaPartyDoors_Missing(door)) > 0) {
        NovaWaitsAt = [x, y];
        vx = 0;
        vy = 0;
        return true;
    }
    party.row = NovaPartyDoors_Line(door);
    var row = party.row, first = row[0], is_first = first == id;
    for (var i = 0; i < array_length(row); i++) row[i].NovaWaits = noone;
    if (stairs == NONE) return false;
    if (!is_first) with (first) {
        DescendingLocation = stairs;
        UpdateState(LinkState.Descending);
    }
    for (var i = 1; i < array_length(row); i++) with (row[i]) {
        NovaFollows = NovaPartyDoors_Late(row, id);
        NovaFollowsWhom = first;
        NovaFollowsTo = stairs;
        NovaPace = i * NovaPartyQueue / NovaFollows;
        vx = 0;
        vy = 0;
    }
    return !is_first; // the first one goes down as somebody does who is alone
}

// Who waits there, whoever came first at first
function NovaPartyDoors_Line(door) {
    var line = [], heroes = global.NovaParty.heroes;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (heroes[i] != noone && heroes[i].NovaWaits == door) {
        var place = 0;
        while (place < array_length(line) && line[place].NovaTicket <= heroes[i].NovaTicket) place++;
        array_insert(line, place, heroes[i]);
    }
    return line;
}

// The places of those who stand somewhere else
function NovaPartyDoors_Missing(door) {
    var missing = [], heroes = global.NovaParty.heroes;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (heroes[i] != noone && heroes[i].NovaWaits != door && !NovaPartyLight_IsOne(heroes[i])) array_push(missing, i);
    return missing;
}

// So many steps after the first one of this row he goes
function NovaPartyDoors_Late(row, hero) {
    for (var i = 1; i < array_length(row); i++) if (row[i] == hero) return round(NovaPartyBehind * i / (array_length(row) - 1));
    return 0;
}

// The order in which they come out on the next floor: that in which they went in. `first` has made it. Whoever has come there in another way comes after all of them
function NovaPartyDoors_Row(first, by_wall) {
    var row = [], heroes = global.NovaParty.heroes, before = global.NovaParty.row;
    for (var i = 0; i < array_length(before); i++) if (NovaParty_PlaceOf(before[i]) >= 0 && !NovaPartyLight_IsOne(before[i])) array_push(row, before[i]);
    if (array_length(row) == 0 && !by_wall) array_push(row, first);
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        var is_there = false;
        for (var n = 0; n < array_length(row); n++) is_there = is_there || row[n] == heroes[i];
        if (!is_there && !NovaPartyLight_IsOne(heroes[i])) array_push(row, heroes[i]);
    }
    return row;
}

// So many pixels before the stairs he is there already if others stand on them
function NovaPartyDoors_Queue(door) {
    var others = NovaParty_Others(), before = 0;
    for (var i = 0; i < array_length(others); i++) if (others[i].NovaWaits == door && (NovaWaits != door || others[i].NovaTicket < NovaTicket)) before++;
    return before * NovaPartyQueue;
}

// He has thought better of it
function NovaPartyDoors_HasLeft() { return point_distance(x, y, NovaWaitsAt[0], NovaWaitsAt[1]) > 8; }

// He doesn't wait any more. Whoever stands behind him has to go on to where he was
function NovaPartyDoors_LeaveLine() {
    var door = NovaWaits, others = NovaParty_Others();
    NovaWaits = noone;
    if (door == noone || NovaDoes != NovaPartyDoes.Himself) return;
    for (var i = 0; i < array_length(others); i++) if (others[i].NovaWaits == door && others[i].NovaTicket > NovaTicket && others[i].NovaDoes == NovaPartyDoes.Himself) others[i].NovaWaits = noone;
}

// ---- The hole in the castle's wall

// So much earlier than somebody who is alone he is there, as long as he walks towards it. Whoever has come from the side may be nearer already than those who wait
function NovaPartyDoors_BeforeWall() {
    if (vy >= 0 || !NovaParty_PlaysOn()) return 0;
    var hole = instance_find(oCastleWallDoor, 0);
    return hole == noone || hole.Closed || abs(x - hole.x - 16) > 10 ? 0 : clamp(y - hole.y - 3, 0, NovaPartyMouth + NovaPartyDoors_Queue(hole));
}

// Called by whoever came last, as he begins to walk in. The others go before him, and the circle closes around all of them
function NovaPartyDoors_EnterWall() {
    if (!NovaParty_PlaysOn()) return;
    var before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        with (oLink) if (NovaDoes != NovaPartyDoes.Floats) {
            if (i != before) {
                Sword_ResetCharge();
                oRender.FadeOut();
            }
            Link_SetAutoMove(0, -1, 0);
            NovaBreach = instance_find(oCastleWallDoor, 0);
        }
    }
    beyond_party_turn(before);
}

// To the middle of the hole, and on
function NovaPartyDoors_WalkIntoWall() {
    if (!instance_exists(NovaBreach)) {
        NovaBreach = noone;
        return;
    }
    x += clamp(NovaBreach.x + 16 - x, -NovaPartyInto, NovaPartyInto);
    y -= NovaPartyInto;
    HitBox.x = x;
    HitBox.y = y;
}

// ---- The stairs, and the door of a boss

// One slow step after the other behind the first one, and then down as well
function NovaPartyDoors_Follow() {
    var pace = NovaPace;
    if (NovaParty_PlaceOf(NovaFollowsWhom) >= 0) x += clamp(NovaFollowsWhom.x - x, -pace, pace);
    y += NovaFollowsTo == TOP ? -pace : pace;
    HitBox.x = x;
    HitBox.y = y;
    if (--NovaFollows > 0) return;
    DescendingLocation = NovaFollowsTo;
    UpdateState(LinkState.Descending);
}

// On the next floor he does what `first` does there, so many steps later
function NovaPartyDoors_ComeOut(first, late) {
    State = first.State;
    DescendingPhase = first.DescendingPhase;
    sprite_index = first.sprite_index;
    Facing = first.Facing;
    x = first.x;
    y = first.y;
    AutoMoveDirX = first.AutoMoveDirX;
    AutoMoveDirY = first.AutoMoveDirY;
    AutoMoveSpeed = first.AutoMoveSpeed;
    AutoMoveFrames = first.AutoMoveFrames;
    NovaLate = late;
}

function NovaPartyDoors_IsComing(hero) { return hero.NovaLate > 0 || (hero.State == LinkState.Descending && hero.DescendingPhase == 2); }

// Whoever is out of the door already makes room for whoever comes behind him, on the side where nobody stands yet
function NovaPartyDoors_StepAside() {
    if (!NovaParty_IsOn() || State != LinkState.Standing) return;
    var others = NovaParty_Others(), ahead = global.Level.StartDir == DOWN ? 1 : -1, steps = 12, far = steps * WalkSpeed, comes = false, to = 0;
    for (var i = 0; i < array_length(others); i++) comes = comes || (NovaPartyDoors_IsComing(others[i]) && abs(x - others[i].x) <= 8);
    if (!comes) return;
    for (var side = 1; side >= -1; side -= 2) {
        if (!NovaParty_CanStand(x + side * far, y + ahead * far)) continue;
        var is_free = true;
        for (var i = 0; i < array_length(others); i++) if (point_distance(others[i].x, others[i].y, x + side * far, y + ahead * far) < 12) is_free = false;
        if (is_free || to == 0) to = side;
    }
    if (to != 0) Link_SetAutoMove(to, ahead, WalkSpeed, steps);
}

// Whether he is where the game leads him through a door that way, or so many pixels before it
function NovaPartyDoors_IsAt(way, before) {
    var place = global.CurrentRoom, near = before - FloorLevel * 24;
    if (way[0] < 0) return x < place.x + 40 + near;
    if (way[0] > 0) return x > place.x + place.width - 40 - near;
    if (way[1] < 0) return y < place.y + 52 + near;
    return y > place.y + place.height - 30 - near;
}

// The door of a boss, as long as nobody has been there. Whoever comes behind others is there already right behind them, if nothing stands between him and the
// opening. When all are there they go through, one behind the other
function NovaPartyDoors_WaitsForBoss(door) {
    var level = global.Level, party = global.NovaParty;
    if (!NovaParty_IsOn() || !level.IsBossLevel || (vx == 0 && vy == 0)) return false;
    var facing = Door_LocationToDir(door.Location), way = NovaPartyFriends_Ahead(facing), queue = NovaPartyDoors_Queue(door);
    if (party.goes) { // the others go, and he with them
        if (!NovaPartyDoors_IsAt(way, 0)) NovaPartyDoors_GoFromAfar(facing);
        return false;
    }
    if (vx * way[0] + vy * way[1] <= 0) return false; // he goes back
    var there = NovaPartyDoors_IsAt(way, 0);
    if (!there && (queue == 0 || !NovaPartyDoors_IsAt(way, queue) || !NovaParty_IsFree(x + way[0] * queue, y + way[1] * queue))) return false;
    var column = oCamera.DungeonGridX + way[0], row = oCamera.DungeonGridY + way[1];
    if (row < 0 || row >= array_length(level.Map_RoomIndex) || column < 0 || column >= array_length(level.Map_RoomIndex[row])) return false;
    var to = level.Map_RoomIndex[row][column];
    if (to < 0 || to != level.RoomIndex_Boss || level.Rooms[to].Visited) return false;
    var across = vx, down = vy;
    if (NovaPartyDoors_Waits(door)) return true;
    var row = party.row;
    if (array_length(row) < 2) return false; // all others are lights, and go with him
    var first_x = row[0].x, first_y = row[0].y;
    party.goes = true;
    for (var i = 0; i < array_length(row); i++) with (row[i]) {
        if (i > 0) NovaBehind = clamp((first_x - x) * way[0] + (first_y - y) * way[1], 0, i * NovaPartyQueue + 2);
        if (id == other.id) continue;
        vx = across;
        vy = down;
        CheckRoomTransition();
        vx = 0;
        vy = 0;
    }
    party.goes = false;
    if (!there) NovaPartyDoors_GoFromAfar(facing);
    return false;
}

// He is not at the border yet, only right behind those who are
function NovaPartyDoors_GoFromAfar(facing) {
    if (facing == UP) AutoMoveSpeed = FloorLevel == UPPER ? 0.55 : 1.32; // as in CheckRoomTransition, which does the rest
    oCamera.Cam_InitTransitionRoom(facing);
}

// At the end of the picture's way the last steps bring him into the room: whoever came through the door of a boss behind the first one as far as that one, and
// anybody a little further for each who is right behind him or stands there already. If that one has gone further himself, he stays behind him
function NovaPartyDoors_WalkIn() {
    if (NovaBehind > 0) {
        AutoMoveFrames += round(NovaBehind / AutoMoveSpeed);
        NovaBehind = 0;
        return;
    }
    var others = NovaParty_Others();
    for (var i = 0; i < array_length(others); i++) {
        var friend = others[i], far = AutoMoveFrames * AutoMoveSpeed, further = far + NovaPartyFurther * AutoMoveSpeed;
        if (friend.NovaDoes != NovaPartyDoes.Himself || friend.FloorLevel != FloorLevel) continue;
        if (!NovaPartyDoors_IsFollowed(friend)) {
            var left = friend.State == LinkState.AutoMove ? max(friend.AutoMoveFrames, 0) * friend.AutoMoveSpeed : 0; // so far he still goes by himself
            var across = friend.x + friend.AutoMoveDirX * left - x, down = friend.y + friend.AutoMoveDirY * left - y;
            var ahead = across * AutoMoveDirX + down * AutoMoveDirY, aside = abs(across * AutoMoveDirY) + abs(down * AutoMoveDirX);
            if (aside >= NovaPartyApart || abs(ahead - far) >= NovaPartyApart || abs(ahead - further) <= abs(ahead - far)) continue;
        }
        if (NovaParty_CanStand(x + AutoMoveDirX * further, y + AutoMoveDirY * further)) AutoMoveFrames += NovaPartyFurther;
    }
}

// Whether somebody else can do something in a room while he is at its door. In an open dungeon, too, although nobody there is of his party
function NovaPartyDoors_IsShared() { return NovaParty_IsOn() || global.NovaOpenGame != undefined; }

// He comes through a door that is just shutting behind his friend. Then it stays open, that one has no more to wait for, and it shuts behind him
function NovaPartyDoors_HoldsOpen(door) {
    if (!NovaPartyDoors_IsShared() || !door.Close || (NovaParty_IsOn() && !NovaParty_Has(door.NovaShutBy))) return false;
    door.Close = false;
    door.DoorChangeAniFrame = 0;
    var before = beyond_party_turn(door.NovaShutBy);
    with (oLink) if (State == LinkState.Idle) UpdateState(LinkState.Standing);
    global.Paused = false;
    beyond_party_turn(before);
    return true;
}

// Whatever kept this room shut is over: its last enemy is beaten, or somebody has found the switch. One of us may be on his way into it still. Then nothing would
// ever open the door again that shuts behind him, so from now on none does
function NovaPartyDoors_Open(room_index) {
    if (!NovaPartyDoors_IsShared()) return;
    global.Level.Rooms[room_index].NovaOpen = true;
    with (oDoor) if (RoomIndex == room_index && NovaPartyDoors_HoldsOpen(id)) Open = true;
}
function NovaPartyDoors_StaysOpen(door) { return NovaPartyDoors_IsShared() && (global.Level.Rooms[door.RoomIndex][$ "NovaOpen"] ?? false); }

// Whether this friend is on the same way through the same door
function NovaPartyDoors_IsFollowed(friend) {
    var to = global.TransitionRoomIndex, way = oCamera.RoomTransition, before = beyond_party_turn(NovaParty_PlaceOf(friend));
    var follows = oCamera.RoomTransition == way && global.TransitionRoomIndex == to;
    beyond_party_turn(before);
    return follows;
}

// Beside the opening, on the side where there is more room
function NovaPartyDoors_Frame(door) {
    with (door) {
        var middle_x = (bbox_left + bbox_right) / 2, middle_y = (bbox_top + bbox_bottom) / 2;
        if (variable_instance_exists(id, "Location")) switch (Location) {
            case "Top": return [bbox_right + 5, bbox_bottom + 1];
            case "Bottom": return [bbox_right + 5, bbox_top - 1];
            case "Left": return [bbox_right + 1, bbox_top - 2];
            case "Right": return [bbox_left - 1, bbox_top - 2];
        }
        return [bbox_right + 4, bbox_bottom + 2];
    }
    return [0, 0];
}

// ---- The tent. Whoever goes in first sits there until all who stand have come, or until he has enough of it. A light rests with him

// Interact, beside the tent. True if somebody is in there already: then nobody has to be asked any more
function NovaPartyDoors_JoinsTent(tent) {
    var others = NovaParty_Others(), rests = false;
    for (var i = 0; i < array_length(others); i++) rests = rests || others[i].NovaDoes == NovaPartyDoes.Rests;
    if (rests) NovaPartyDoors_EnterTent(tent);
    return rests;
}

// Whether he wants to rest is his own question. Alone the tent listens to the answer
function NovaPartyDoors_AsksTent(tent) {
    if (!NovaParty_IsOn()) return false;
    NovaTent = tent;
    return true;
}

function NovaPartyDoors_HasAnswered() {
    if (instance_exists(global.DB_Inst)) return false;
    var tent = NovaTent;
    NovaTent = noone;
    if (global.DB_ExitCode != 1) return false;
    NovaPartyDoors_EnterTent(tent);
    return true;
}

function NovaPartyDoors_EnterTent(tent) {
    NovaDoes = NovaPartyDoes.Rests;
    NovaWaits = tent;
    NovaTicket = ++global.NovaParty.tickets;
    NovaOutside = [x, y, layer];
    layer = global.LayerID_ObjsFloor_Upper;
    Facing = DOWN;
    UpdateState(LinkState.Idle);
    NovaPartyFriends_Spare();
    audio_play_sound(Sound_TextDone, 1, false);
    NovaPartyDoors_Rest();
}

function NovaPartyDoors_Rest() {
    var others = NovaParty_Others(), tent = NovaWaits, places = [[-5, 26], [7, 26], [-13, 24], [15, 24]], place = places[beyond_party_now()];
    x = tent.x + 16 + place[0];
    y = tent.y + place[1];
    if (global.NovaParty.sleeps) return;
    var rest = true;
    for (var i = 0; i < array_length(others); i++) rest = rest && (others[i].NovaDoes == NovaPartyDoes.Rests || NovaPartyLight_IsOne(others[i]));
    if (rest) {
        NovaPartyDoors_Sleep(tent);
        return;
    }
    if (NovaPartyPads_WalksOn()) NovaPartyDoors_LeaveTent();
}

function NovaPartyDoors_LeaveTent() {
    NovaWaits = noone;
    layer = NovaOutside[2];
    NovaPartyFriends_Stand(NovaOutside[0], NovaOutside[1]);
    Facing = LEFT;
    UpdateState(LinkState.Standing);
}

// All have said yes. The tent does the rest as it does for one, and its page belongs to the first one
function NovaPartyDoors_Sleep(tent) {
    var before = beyond_party_now();
    global.NovaParty.sleeps = true;
    tent.DB_Started = true;
    NovaPartyLight_RaiseWith(ChallengeMax_StartingHearts, true, false);
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        global.DB_ExitCode = 1;
        global.Paused = true;
        with (oLink) if (NovaDoes != NovaPartyDoes.Floats) {
            NovaDoes = NovaPartyDoes.Rests;
            NovaWaits = tent;
            UpdateState(LinkState.Idle);
        }
    }
    beyond_party_turn(before);
}

// The first one stands where one goes on, and the others beside him, right, left and before him. `awake`: the page is gone, too
function NovaPartyDoors_WakeUp(awake) {
    if (!NovaParty_IsOn()) return;
    var first = oLink.id, before = beyond_party_now(), sides = [[1, 0], [-1, 0], [0, 1]], stands = 0;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        with (oLink) if (NovaDoes == NovaPartyDoes.Floats) {
            x = first.x - NovaPartyBeside;
            y = first.y;
        } else {
            layer = first.layer;
            FloorLevel = first.FloorLevel;
            NovaWaits = noone;
            NovaPartyFriends_Stand(first.x + sides[stands][0] * NovaPartyBeside, first.y + sides[stands][1] * NovaPartyBeside);
            stands++;
            Facing = DOWN;
            UpdateState(awake ? LinkState.Standing : LinkState.Idle);
        }
        global.Paused = !awake;
        if (awake) input_clear_momentary(true);
    }
    beyond_party_turn(before);
    with (first) {
        NovaDoes = NovaPartyDoes.Himself;
        NovaWaits = noone;
        alarm[4] = 24;
    }
    global.NovaParty.sleeps = !awake;
}
