// Two friends go wherever they want, each through his own door. Only what leads on for good waits for both: the stairs, the door of a boss, the castle and the
// tent. Whoever is there first stands in it, and at its frame glows a small light in the colour of the one who is missing. As soon as he stands there as well
// both go.
// Functions of oLink, in his moment.

#macro NovaPartyBehind 40   // steps from the first one on a stair to the second one, both down and out of it again,
#macro NovaPartyQueue 14    // and pixels
#macro NovaPartyMouth 30    // so many pixels before the hole in the castle's wall one is still seen,
#macro NovaPartyInto 0.7    // and so fast both go in
#macro NovaPartyFurther 10  // so many steps further into a room whoever has his friend right behind him goes

// Asked in each step in which he wants to go through. True as long as he has to wait. `stairs`: where they lie if it is one. Whoever has waited goes down first then,
// and this one right behind him
function NovaPartyDoors_Waits(door, stairs = NONE) {
    if (!NovaParty_IsOn()) return false;
    if (NovaBreach != noone) return true; // he is on his way through it
    if (stairs == TOP ? vy > 0 : (stairs == BOTTOM && vy < 0)) return true; // he has thought better of it, and walks away from them
    var friend = NovaParty_Other();
    if (NovaPartyLight_IsOne(friend)) return false;
    if (friend.NovaWaits != door) {
        NovaWaits = door;
        NovaWaitsAt = [x, y];
        vx = 0;
        vy = 0;
        return true;
    }
    NovaWaits = noone;
    friend.NovaWaits = noone;
    if (stairs == NONE) return false;
    with (friend) {
        DescendingLocation = stairs;
        UpdateState(LinkState.Descending);
    }
    NovaFollows = NovaPartyBehind;
    NovaFollowsTo = stairs;
    vx = 0;
    vy = 0;
    return true;
}

// So many pixels before the stairs he is there already if his friend stands on them
function NovaPartyDoors_Queue(door) { return NovaParty_IsOn() && NovaParty_Other().NovaWaits == door ? NovaPartyQueue : 0; }

// He has thought better of it
function NovaPartyDoors_HasLeft() { return point_distance(x, y, NovaWaitsAt[0], NovaWaitsAt[1]) > 8; }

// ---- The hole in the castle's wall

// So much earlier than somebody who is alone he is there, as long as he walks towards it
function NovaPartyDoors_BeforeWall() {
    if (!NovaParty_IsOn() || vy >= 0 || NovaPartyLight_IsOne(NovaParty_Other())) return 0;
    var hole = instance_find(oCastleWallDoor, 0);
    return hole == noone || hole.Closed || abs(x - hole.x - 16) > 10 ? 0 : NovaPartyMouth + NovaPartyDoors_Queue(hole);
}

// Called by whoever came last, as he begins to walk in. The other one goes before him, and the circle closes around both
function NovaPartyDoors_EnterWall() {
    if (!NovaParty_IsOn() || NovaPartyLight_IsOne(NovaParty_Other())) return;
    var before = beyond_party_now();
    for (var i = 0; i < beyond_party_size(); i++) {
        beyond_party_turn(i);
        with (oLink) {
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

// One slow step after the other behind his friend, and then down as well
function NovaPartyDoors_Follow() {
    var friend = NovaParty_Other(), pace = NovaPartyQueue / NovaPartyBehind;
    x += clamp(friend.x - x, -pace, pace);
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

// Whoever is out of the door already makes room for him
function NovaPartyDoors_StepAside() {
    if (!NovaParty_IsOn() || State != LinkState.Standing) return;
    var friend = NovaParty_Other(), ahead = global.Level.StartDir == DOWN ? 1 : -1, steps = 12;
    if (!NovaPartyDoors_IsComing(friend) || abs(x - friend.x) > 8) return;
    for (var side = -1; side <= 1; side += 2) if (NovaParty_CanStand(x + side * steps * WalkSpeed, y + ahead * steps * WalkSpeed)) {
        Link_SetAutoMove(side, ahead, WalkSpeed, steps);
        return;
    }
}

// Whether he is where the game leads him through a door that way, or so many pixels before it
function NovaPartyDoors_IsAt(way, before) {
    var place = global.CurrentRoom, near = before - FloorLevel * 24;
    if (way[0] < 0) return x < place.x + 40 + near;
    if (way[0] > 0) return x > place.x + place.width - 40 - near;
    if (way[1] < 0) return y < place.y + 52 + near;
    return y > place.y + place.height - 30 - near;
}

// The door of a boss, as long as nobody has been there. Whoever comes last is there already right behind his friend, if nothing stands between him and the
// opening. Then both go through, one behind the other
function NovaPartyDoors_WaitsForBoss(door) {
    var level = global.Level, party = global.NovaParty;
    if (!NovaParty_IsOn() || party.goes || !level.IsBossLevel || (vx == 0 && vy == 0)) return false;
    var facing = Door_LocationToDir(door.Location), way = NovaPartyFriends_Ahead(facing), queue = NovaPartyDoors_Queue(door);
    if (vx * way[0] + vy * way[1] <= 0) return false; // he goes back
    var there = NovaPartyDoors_IsAt(way, 0);
    if (!there && (queue == 0 || !NovaPartyDoors_IsAt(way, queue) || !NovaParty_IsFree(x + way[0] * queue, y + way[1] * queue))) return false;
    var column = oCamera.DungeonGridX + way[0], row = oCamera.DungeonGridY + way[1];
    if (row < 0 || row >= array_length(level.Map_RoomIndex) || column < 0 || column >= array_length(level.Map_RoomIndex[row])) return false;
    var to = level.Map_RoomIndex[row][column];
    if (to < 0 || to != level.RoomIndex_Boss || level.Rooms[to].Visited) return false;
    var friend = NovaParty_Other(), across = vx, down = vy;
    if (NovaPartyDoors_Waits(door)) return true;
    if (queue == 0) return false; // the friend is a light, and goes with him
    NovaBehind = clamp((friend.x - x) * way[0] + (friend.y - y) * way[1], 0, queue + 2);
    party.goes = true;
    with (friend) {
        vx = across;
        vy = down;
        CheckRoomTransition();
        vx = 0;
        vy = 0;
    }
    party.goes = false;
    if (!there) {
        if (facing == UP) AutoMoveSpeed = FloorLevel == UPPER ? 0.55 : 1.32; // as in CheckRoomTransition, which does the rest
        oCamera.Cam_InitTransitionRoom(facing);
    }
    return false;
}

// At the end of the picture's way the last steps bring him into the room: whoever came through the door of a boss behind his friend as far as that one, and
// anybody a little further if his friend is right behind him or stands there already. If that one has gone further himself, he stays behind him
function NovaPartyDoors_WalkIn() {
    if (NovaBehind > 0) {
        AutoMoveFrames += round(NovaBehind / AutoMoveSpeed);
        NovaBehind = 0;
        return;
    }
    var friend = NovaParty_Other(), far = AutoMoveFrames * AutoMoveSpeed, further = far + NovaPartyFurther * AutoMoveSpeed;
    if (friend.NovaDoes != NovaPartyDoes.Himself || friend.FloorLevel != FloorLevel) return;
    if (!NovaPartyDoors_IsFollowed()) {
        var left = friend.State == LinkState.AutoMove ? max(friend.AutoMoveFrames, 0) * friend.AutoMoveSpeed : 0; // so far he still goes by himself
        var across = friend.x + friend.AutoMoveDirX * left - x, down = friend.y + friend.AutoMoveDirY * left - y;
        var ahead = across * AutoMoveDirX + down * AutoMoveDirY, aside = abs(across * AutoMoveDirY) + abs(down * AutoMoveDirX);
        if (aside >= NovaPartyApart || abs(ahead - far) >= NovaPartyApart || abs(ahead - further) <= abs(ahead - far)) return;
    }
    if (NovaParty_CanStand(x + AutoMoveDirX * further, y + AutoMoveDirY * further)) AutoMoveFrames += NovaPartyFurther;
}

// He comes through a door that is just shutting behind his friend. Then it stays open, that one has no more to wait for, and it shuts behind him
function NovaPartyDoors_HoldsOpen(door) {
    if (!NovaParty_IsOn() || !door.Close) return false;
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
    if (!NovaParty_IsOn()) return;
    global.Level.Rooms[room_index].NovaOpen = true;
    with (oDoor) if (RoomIndex == room_index && NovaPartyDoors_HoldsOpen(id)) Open = true;
}
function NovaPartyDoors_StaysOpen(door) { return NovaParty_IsOn() && (global.Level.Rooms[door.RoomIndex][$ "NovaOpen"] ?? false); }

// Whether his friend is on the same way through the same door
function NovaPartyDoors_IsFollowed() {
    var to = global.TransitionRoomIndex, way = oCamera.RoomTransition, before = beyond_party_turn(1 - beyond_party_now());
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

// ---- The tent. Whoever goes in first sits there until his friend comes, or until he has enough of it. A light rests with him

// Interact, beside the tent. True if his friend is in there already: then nobody has to be asked any more
function NovaPartyDoors_JoinsTent(tent) {
    if (!NovaParty_IsOn() || NovaParty_Other().NovaDoes != NovaPartyDoes.Rests) return false;
    NovaPartyDoors_EnterTent(tent);
    return true;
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
    NovaOutside = [x, y, layer];
    layer = global.LayerID_ObjsFloor_Upper;
    Facing = DOWN;
    UpdateState(LinkState.Idle);
    NovaPartyFriends_Spare();
    audio_play_sound(Sound_TextDone, 1, false);
    NovaPartyDoors_Rest();
}

function NovaPartyDoors_Rest() {
    var friend = NovaParty_Other(), tent = NovaWaits;
    x = tent.x + 16 + (beyond_party_now() == 0 ? -5 : 7);
    y = tent.y + 26;
    if (global.NovaParty.sleeps) return;
    if (friend.NovaDoes == NovaPartyDoes.Rests || NovaPartyLight_IsOne(friend)) {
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

// Both have said yes. The tent does the rest as it does for one, and its page belongs to the first one
function NovaPartyDoors_Sleep(tent) {
    var before = beyond_party_now();
    global.NovaParty.sleeps = true;
    tent.DB_Started = true;
    NovaPartyLight_RaiseWith(ChallengeMax_StartingHearts, false);
    for (var i = 0; i < beyond_party_size(); i++) {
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

// The first one stands where one goes on, and the other one beside him. `awake`: the page is gone, too
function NovaPartyDoors_WakeUp(awake) {
    if (!NovaParty_IsOn()) return;
    var first = oLink.id, before = beyond_party_turn(1 - beyond_party_now());
    with (oLink) if (NovaDoes == NovaPartyDoes.Floats) {
        x = first.x - NovaPartyBeside;
        y = first.y;
    } else {
        layer = first.layer;
        FloorLevel = first.FloorLevel;
        NovaWaits = noone;
        NovaPartyFriends_Stand(first.x + NovaPartyBeside, first.y);
        Facing = DOWN;
        UpdateState(awake ? LinkState.Standing : LinkState.Idle);
    }
    global.Paused = !awake;
    if (awake) input_clear_momentary(true);
    beyond_party_turn(before);
    with (first) {
        NovaDoes = NovaPartyDoes.Himself;
        NovaWaits = noone;
        alarm[4] = 24;
    }
    global.NovaParty.sleeps = !awake;
}
