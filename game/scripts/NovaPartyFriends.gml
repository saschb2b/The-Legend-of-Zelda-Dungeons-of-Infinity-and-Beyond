// Friends in one room push, lift and throw each other. None of that hurts.
//
// Whoever stands still is lifted like a pot, with the same button. He stands on his friend's hands then, looks where he wants, and gets off with that button,
// too. A friend on his hands goes with him. Thrown, he flies four tiles, over pits and all that is low, and comes down on his feet. Whoever has been thrown into a pit loses no heart for it.
//
// The functions belong to oLink, in his own moment. What he does then is in `NovaDoes`: nothing of his own step runs as long as he doesn't walk by himself.

enum NovaPartyDoes { Himself, Rides, Flies, Floats, Rests } // the last two: he is a small light (NovaPartyLight.gml), or waits in the tent (NovaPartyDoors.gml)

#macro NovaPartyThrow 66    // pixels that he flies: four tiles
#macro NovaPartyHop 18      // or gets off
#macro NovaPartyPush 0.75   // pixels in a step
#macro NovaPartyDrift 0.375 // and while both walk
#macro NovaPartyHands 18    // so high over the ground they are
#macro NovaPartyApart 14    // pixels between two who want to be in the same place
#macro NovaPartyOut 1.5     // pixels in a step out of a wall

// Of a hero who has just come, and of the one who was alone before
function NovaPartyFriends_Begin(hero) {
    with (hero) {
        NovaDoes = NovaPartyDoes.Himself;
        NovaFlight = undefined;
        NovaRise = [0, 0];     // where he stood when somebody lifted him, seen from there
        NovaLean = 0;          // to this side the tower bends under the lintel, only in the picture
        NovaThrown = false;    // into a pit
        NovaWaits = noone;     // the door or the tent in which he waits (NovaPartyDoors.gml),
        NovaWaitsAt = [x, y];  // and where he stands there. Of several who wait at one whoever has the lowest `NovaTicket` came first
        NovaTicket = 0;
        NovaBreach = noone;    // the hole in the castle's wall that he walks into
        NovaTent = noone;      // he has been asked whether he wants to rest in this one
        NovaFollows = 0;       // in so many steps he goes down the stairs behind the first one on them,
        NovaFollowsWhom = noone; // who that is,
        NovaFollowsTo = NONE;  // where they lie
        NovaPace = 0;          // and how many pixels he goes in each of these
        NovaLate = 0;          // and in so many he comes out of them, on the next floor
        NovaBehind = 0;        // so many pixels behind the first one he goes through the door of a boss
        NovaAway = false;      // nobody plays him
        NovaRaises = 0;        // for so many steps he has been helping a friend up (NovaPartyLight.gml),
        NovaHelps = noone;     // the one he chose when he pressed, even if somebody else comes nearer
        NovaHelper = noone;    // who is helping him
        NovaGlow = 0;          // how much of his crystal shines, also while the light sinks back
        NovaHeldBy = noone;    // whose hands he stands on
        NovaFallen = false;    // he has lost his last heart
        NovaWakes = 0;         // his pendant brings him back in so many steps
        NovaHeart = undefined; // the heart that a friend gives him is on its way: how much of one, for how many steps still, from where and from whom
        NovaRose = -NovaPartyRings; // when somebody got him up
        NovaFree = 0;          // for so many steps nothing has held him (NovaPartyScenes.gml)
        NovaCaught = 0;        // and for so many he has stood in a wall
        NovaLit = 0;           // when he became a light (NovaPartyLight.gml)
        NovaLeaves = 0;        // that light is on its way to his friend's room: 1 as long as the circle closes, and then so many steps it stays dark
        NovaLed = -1;          // and the place of that friend
        NovaParts = false;     // he steps back,
        NovaHome = 0;          // and for so many steps his light has been on its way to the first one (NovaParty.gml)
        y_base = undefined;    // the ground below him while he is over it. The pictures ask for that
    }
}

// This friend goes, and whatever he does only with him is over. If that was the last one he stands on his own feet from here on, and if he has fallen he gets one last heart from him. The first
// one gets it as well if nobody else stands who could get him up
function NovaPartyFriends_End(friend, gift) {
    if (friend.NovaHeart != undefined && friend.NovaHeart.from == beyond_party_now() && friend.NovaHeart.cost > 0) HealthAdd(friend.NovaHeart.cost); // it comes back to him
    if (NovaHelps == friend) NovaPartyLight_StopHelping();
    if (NovaHelper == friend) NovaHelper = noone; // so that another one can
    if (ItemHolding == friend) NovaPartyFriends_FreeHands();
    if (beyond_party_size() > 2) {
        if (beyond_party_now() > 0 || NovaDoes != NovaPartyDoes.Floats) return;
        var others = NovaParty_Others(), stands = false;
        for (var i = 0; i < array_length(others); i++) stands = stands || (others[i] != friend && !NovaPartyLight_IsOne(others[i]));
        if (!stands) NovaPartyLight_Rise(NovaFallen ? gift : LinkHealth);
        return;
    }
    if (NovaDoes == NovaPartyDoes.Flies) NovaPartyFriends_Stand(NovaFlight.free[0], NovaFlight.free[1]); // also from his hands
    else if (NovaDoes == NovaPartyDoes.Floats) NovaPartyLight_Rise(NovaFallen ? gift : LinkHealth);
    else if (NovaDoes == NovaPartyDoes.Rests) NovaPartyDoors_LeaveTent();
    NovaDoes = NovaPartyDoes.Himself;
}

// Before everything else in his step. True if there is nothing else
function NovaPartyFriends_Step() {
    if (NovaLate > 0) {
        NovaLate--;
        image_index = 0;
        return true;
    }
    switch (NovaDoes) {
        case NovaPartyDoes.Rides: NovaPartyFriends_Ride(); return true;
        case NovaPartyDoes.Flies:
            if (NovaFlight.launched != global.NovaParty.step) NovaPartyFriends_Fly();
            return true;
        case NovaPartyDoes.Floats: NovaPartyLight_Float(); return true;
        case NovaPartyDoes.Rests: NovaPartyDoors_Rest(); return true;
    }
    if (NovaFollows > 0) {
        NovaPartyDoors_Follow();
        return true;
    }
    if (NovaTent != noone && NovaPartyDoors_HasAnswered()) return true;
    if (NovaWaits != noone && NovaPartyDoors_HasLeft()) NovaPartyDoors_LeaveLine();
    if (NovaBreach != noone) {
        NovaPartyDoors_WalkIntoWall();
        return false;
    }
    NovaPartyLight_Raise();
    if (NovaPartyFriends_Carries()) {
        // Nobody goes through a door with a friend on his hands
        if (InDoor || InDoor_House || StairsAutoMove || oCamera.RoomTransition != NONE || State == LinkState.AutoMove || State == LinkState.Warping
            || State == LinkState.Descending || State == LinkState.Falling || State == LinkState.FallingOverEdge) NovaPartyFriends_LetGo();
    } else NovaPartyFriends_Push();
    NovaPartyFriends_MakeRoom();
    NovaPartyFriends_StepOut();
    return false;
}

// What the word stands over that says what he could do with his friend: over that one's head, or his crystal (NovaThing_Stand)
function NovaPartyFriends_BelowWord(friend) {
    if (NovaPartyLight_IsOne(friend)) return NovaPartyCrystal_Stand(friend);
    var carried = friend.NovaDoes == NovaPartyDoes.Rides, high = carried ? 46 : 26, top = friend;
    repeat (NovaPartyMost - 1) {
        top = NovaPartyFriends_Above(top);
        if (top == noone) break;
        high += NovaPartyHands;
    }
    if (!carried && high > 26) high += 12; // room for the stones over the highest cap
    return {x: friend.x, foot: carried ? oLink.y + 2 : friend.y + 2, wide: 18, high: high, looks: NovaThird_Seen(oLink.Facing), carried: carried, at_feet: false, friends: beyond_party_size() > 2};
}

function NovaPartyFriends_Carries() { return ItemHolding != noone && NovaParty_PlaceOf(ItemHolding) >= 0; }

// Which way that is, as [across, down]
function NovaPartyFriends_Ahead(facing) {
    switch (facing) {
        case LEFT: return [-1, 0];
        case RIGHT: return [1, 0];
        case UP: return [0, -1];
    }
    return [0, 1];
}

// Both ends of a hold have to agree. A pot, a departing friend and somebody in flight are never another step of the tower.
function NovaPartyFriends_Above(hero) {
    var rider = hero.ItemHolding;
    if (rider == noone || NovaParty_PlaceOf(rider) < 0 || rider.NovaDoes != NovaPartyDoes.Rides || rider.NovaHeldBy != hero) return noone;
    return rider;
}

// An ordinary pair may still have an item. Only a chain of friends can be lifted together.
function NovaPartyFriends_CanLift(friend) {
    var hero = friend;
    repeat (NovaPartyMost - 1) {
        if (hero == id || hero.NovaAway || hero.NovaParts || hero.NovaWaits != noone || hero.InDoor_House || hero.StairsAutoMove) return false;
        if (NovaParty_RoomOf(NovaParty_PlaceOf(hero)) != global.CurrentRoomIndex) return false;
        if (hero.ItemHolding == noone) return true;
        if (NovaParty_PlaceOf(hero.ItemHolding) < 0) return hero == friend;
        hero = NovaPartyFriends_Above(hero);
        if (hero == noone) return false;
    }
    return false;
}

// The nearest friend right before him. Whoever carries a friend may be lifted, but never pushed.
function NovaPartyFriends_Before(near, far, lift = false) {
    if (ItemHolding != noone || NovaDoes != NovaPartyDoes.Himself) return noone;
    var others = NovaParty_Others(), way = NovaPartyFriends_Ahead(Facing), found = noone, nearest = far;
    for (var i = 0; i < array_length(others); i++) {
        var friend = others[i];
        if (friend.NovaDoes != NovaPartyDoes.Himself || friend.State != LinkState.Standing || friend.FloorLevel != FloorLevel || friend.InDoor) continue;
        if (friend.NovaRaises > 0) continue;
        var across = friend.x - x, down = friend.y - y, ahead = across * way[0] + down * way[1], aside = abs(across * way[1]) + abs(down * way[0]);
        if (ahead <= near || ahead >= nearest || aside >= 10) continue;
        if (lift ? !NovaPartyFriends_CanLift(friend) : (friend.ItemHolding != noone && NovaParty_PlaceOf(friend.ItemHolding) >= 0)) continue;
        found = friend;
        nearest = ahead;
    }
    return found;
}

// ---- Push

// He walks half as fast as long as his friend can still be pushed, and past him otherwise. Whoever waits at a door keeps his place there
function NovaPartyFriends_Push() {
    if (State != LinkState.Walking || InDoor) return;
    var friend = NovaPartyFriends_Before(-2, 13);
    if (friend == noone) return;
    var way = NovaPartyFriends_Ahead(Facing), moved = false;
    with (friend) if (NovaWaits == noone && NovaPartyFriends_CanMove(x + way[0] * 2, y + way[1] * 2)) {
        x += way[0] * NovaPartyPush;
        y += way[1] * NovaPartyPush;
        moved = true;
    }
    if (!moved) return;
    x -= way[0] * NovaPartyPush;
    y -= way[1] * NovaPartyPush;
}

// Not into the opening of a door or a house: only his own steps take him through
function NovaPartyFriends_CanMove(px, py) {
    return NovaParty_CanStand(px, py, FloorLevel, true) && instance_place(px, py, oDoor) == noone && instance_place(px, py + 6, oHouseDoor) == noone;
}

// Two who are in one place step aside when both stand, and slowly drift apart when both walk or one of them strikes, until each of them can be seen. In a door
// and before it there is no room beside each other: there they go one behind the other
function NovaPartyFriends_MakeRoom() {
    var others = NovaParty_Others();
    for (var i = 0; i < array_length(others); i++) {
        var friend = others[i];
        if (friend.NovaDoes != NovaPartyDoes.Himself || friend.FloorLevel != FloorLevel) continue;
        if (!InDoor) NovaPartyFriends_MakeRoomFor(friend);
        else if (NovaPartyFriends_LetGoFirst(friend)) return; // half as fast is slow enough
    }
}
function NovaPartyFriends_MakeRoomFor(friend) {
    var mine = NovaPartyFriends_Moves(State), his = friend.State == LinkState.Idle ? 1 : NovaPartyFriends_Moves(friend.State);
    if (friend.InDoor || mine == 0 || his == 0 || mine + his == 3) return; // one walks past the other
    if (MoveAssistDir != NONE || friend.MoveAssistDir != NONE) return; // he is led into an opening. If each of them pushed the other one away from it neither would ever get in
    if (abs(friend.x - x) >= NovaPartyApart || abs(friend.y - y) >= 6) return;
    var side = friend.x == x ? (beyond_party_now() < NovaParty_PlaceOf(friend) ? -1 : 1) : sign(x - friend.x);
    if (NovaWaits != noone && (friend.NovaWaits != NovaWaits || abs(x + side - NovaWaitsAt[0]) > 6)) return; // at a door he makes room for those who wait there as well, and only a little
    if (NovaPartyFriends_CanMove(x + side * 2, y)) x += side * (mine + his == 2 ? NovaPartyPush : NovaPartyDrift);
}

// A chest comes out of the floor, blocks of the other colour rise, a stone is pushed: with two of us somebody may stand right there. He goes out of it on the
// shortest way
function NovaPartyFriends_StepOut() {
    var walks = (State == LinkState.Standing || State == LinkState.Walking || State == LinkState.Pushing || State == LinkState.Sword) && !global.Paused;
    if (!walks || InDoor || InDoor_House || InDoorPassage != 0 || StairsAutoMove || oCamera.RoomTransition != NONE || NovaParty_IsFree(x, y)) {
        NovaCaught = 0;
        return;
    }
    if (++NovaCaught < 4) return; // his own step takes him out if he only touches one
    var below = GetFloorLevelID(x, y) != FloorLevel; // a walkway
    for (var far = NovaPartyOut; far <= 32; far += NovaPartyOut) for (var i = 0; i < 8; i++) {
        var across = lengthdir_x(1, i * 45), down = lengthdir_y(1, i * 45);
        if (!NovaParty_CanStand(x + across * far, y + down * far, FloorLevel, below)) continue;
        x += across * NovaPartyOut;
        y += down * NovaPartyOut;
        return;
    }
}

// 1: he stands, 2: he walks, 3: he strikes, 0: anything else
function NovaPartyFriends_Moves(state) { return state == LinkState.Standing ? 1 : (state == LinkState.Walking ? 2 : (state == LinkState.Sword ? 3 : 0)); }

// Whoever is behind walks half as fast until his friend is far enough before him. Side by side the lower place goes first. True if he had to
function NovaPartyFriends_LetGoFirst(friend) {
    if (State != LinkState.Walking || !friend.InDoor || friend.LastDoorID != LastDoorID) return false;
    var across = PassageOrientation == LEFT_RIGHT ? sign(vx) : 0, down = PassageOrientation == TOP_BOTTOM ? sign(vy) : 0;
    if (across * sign(friend.vx) + down * sign(friend.vy) <= 0) return false; // one of them stands, or comes back
    var ahead = (friend.x - x) * across + (friend.y - y) * down;
    if (ahead < 0 || ahead >= NovaPartyApart || (ahead == 0 && beyond_party_now() < NovaParty_PlaceOf(friend))) return false;
    x -= across * NovaPartyPush;
    y -= down * NovaPartyPush;
    return true;
}

// ---- Lift and throw

// UpdateState(LinkState.PickUp, friend)
function NovaPartyFriends_Lift(friend) {
    audio_play_sound(Sound_Pickup, 1, false);
    with (friend) {
        UpdateState(LinkState.Idle);
        NovaDoes = NovaPartyDoes.Rides;
        NovaHeldBy = other.id;
        NovaRise = [x - other.x, y - other.y];
        y_base = y;
        NovaPartyFriends_Spare();
    }
}

// He goes with the hands of whoever lifts him, as those are in his pictures: gripped, pulled against his knee, a little lower because he weighs something, up as he
// stands up, and with both arms over his head
function NovaPartyFriends_GoUp() {
    var step = image_index * 3.75, near = NovaUI_Ease((step - 3) / 3), stands = NovaUI_Ease((step - 10) / 4), up = NovaUI_Ease((step - 12) / 5.5);
    var way = NovaPartyFriends_Ahead(Facing), knee = way[0] != 0 ? 12 : (way[1] > 0 ? 9 : 6), friend = ItemHolding;
    var across = lerp(friend.NovaRise[0], way[0] * knee, near), down = lerp(friend.NovaRise[1], way[1] * knee, near), high = lerp(2 * near, 7, stands);
    high += sin(pi * clamp((step - 15) / 4, 0, 1)) * 1.5 - sin(pi * clamp((step - 5.5) / 6, 0, 1));
    friend.x = x + lerp(across, 0, up);
    friend.y_base = y + lerp(down, 0.5, up);
    friend.y = friend.y_base - lerp(high, NovaPartyHands + 0.5, up);
    NovaPartyFriends_CarryAbove(friend);
}

// Only the one whose feet move places the whole tower, from the bottom up. The walking bob belongs to the first pair alone.
// The ground stays under all of them. A fraction of a pixel puts each pair of boots in front of the hands below.
function NovaPartyFriends_CarryAbove(hero) {
    // Stay on the same side as they cross the middle of the room, even in flight.
    var left = hero.x - global.CurrentRoomX, right = global.CurrentRoomW - left;
    if (hero.NovaLean == 0 || hero.y > global.CurrentRoomY + 90) hero.NovaLean = left < right ? 1 : -1;
    repeat (NovaPartyMost - 1) {
        var rider = NovaPartyFriends_Above(hero);
        if (rider == noone) return;
        rider.NovaLean = hero.NovaLean;
        rider.x = hero.x;
        rider.y = hero.y - NovaPartyHands;
        rider.y_base = (hero.y_base ?? hero.y) + 0.25;
        rider.FloorLevel = hero.FloorLevel;
        rider.layer = hero.layer;
        hero = rider;
    }
}

// Only in the picture. Along the north wall there is room above the hands for one friend. The others lean out, each a little further.
// The one at the foot of the flying tower stays right above his shadow.
function NovaPartyFriends_Lean(hero) {
    var near = global.CurrentRoomY + 54 - hero.y;
    if (near <= 0 || (hero.NovaDoes != NovaPartyDoes.Rides && hero.NovaDoes != NovaPartyDoes.Flies)) return undefined;
    var below = hero, seats = 0;
    repeat (NovaPartyMost - 1) {
        if (below.NovaDoes != NovaPartyDoes.Rides) break;
        below = below.NovaHeldBy;
        if (NovaParty_PlaceOf(below) < 0) return undefined;
        if (below.NovaDoes == NovaPartyDoes.Himself) break;
        seats++;
    }
    if (seats == 0 && NovaPartyFriends_Above(hero) == noone) return undefined;
    // By the time the lowest one lands, the next pair of feet is over his hands again.
    var flies = below.NovaDoes == NovaPartyDoes.Flies, lands = flies ? NovaUI_Ease((below.NovaFlight.age / below.NovaFlight.steps - 0.6) / 0.4) : 1;
    if (seats > 0 && flies) seats -= lands;
    var left = hero.x - global.CurrentRoomX, room = hero.NovaLean > 0 ? global.CurrentRoomW - left : left;
    var step = clamp((room - 28) / 2, 9, 14), across = min(seats * step + (hero == below ? 0 : 6 * lands), near * 0.76);
    var down = near < 24 ? near * near / 48 : near - 12;
    return [hero.x + hero.NovaLean * across, hero.y + down];
}

// He can still be on somebody else's hands, or in the air, when his own rider gets off or leaves.
function NovaPartyFriends_FreeHands() {
    ItemHolding = noone;
    if (State == LinkState.PickUp) UpdateState(LinkState.Standing);
    else UpdateSprites();
}

// Nothing hurts him from now on or throws him back, and he pushes nothing any more
function NovaPartyFriends_Spare() {
    Invincible = true;
    HitFlashingStatus = false;
    BounceBack = false;
    alarm[1] = -1;
    alarm[2] = -1;
    NovaRoomStairs_Open();
    alarm[4] = -1;
    alarm[5] = -1;
}

// On his friend's hands, who moves him along (UpdateCarryItem)
function NovaPartyFriends_Ride() {
    var friend = NovaHeldBy;
    if (NovaParty_PlaceOf(friend) < 0) return NovaPartyFriends_Leap(x, y_base ?? y, [0, 0], 0);
    if (friend.ItemHolding != id) return NovaPartyFriends_Leap(friend.x, friend.y_base ?? friend.y, [0, 0], 0);
    var facing = input_check("up") ? UP : (input_check("down") ? DOWN : (input_check("left") ? LEFT : (input_check("right") ? RIGHT : Facing)));
    if (facing != Facing) {
        Facing = facing;
        UpdateSprites();
    }
    if (!input_check_pressed("action")) return;
    // Until the lift or throw ends they go together. If several press at once the lowest one takes those above along, in either seat order.
    var base = friend;
    repeat (NovaPartyMost - 1) {
        if (base.State == LinkState.PickUp || base.NovaDoes == NovaPartyDoes.Flies) return;
        if (beyond_party_size() > 2) {
            var before = beyond_party_turn(NovaParty_PlaceOf(base)), pressed = input_check_pressed("action");
            beyond_party_turn(before);
            if (pressed) return;
        }
        if (base.NovaDoes != NovaPartyDoes.Rides) break;
        base = base.NovaHeldBy;
        if (NovaParty_PlaceOf(base) < 0) return;
    }
    with (friend) NovaPartyFriends_FreeHands();
    NovaPartyFriends_Leap(base.x, base.y, NovaPartyFriends_Ahead(Facing), NovaPartyHop, 12, 7, base == friend ? NovaPartyHands : base.y - y);
}

// LinkThrow: he throws his friend, or lets go of him when he is hit himself or loses the ground
function NovaPartyFriends_Throw(friend) {
    var way = NovaPartyFriends_Ahead(Facing), from_x = x, from_y = y_base ?? y, thrown = State == LinkState.Throwing;
    with (friend) {
        if (thrown) NovaPartyFriends_Leap(from_x, from_y, way, NovaPartyThrow, 22, 15);
        else NovaPartyFriends_Leap(from_x, from_y, [-way[0], -way[1]], NovaPartyHop);
    }
    audio_play_sound(Sound_Throw, 1, false);
}

function NovaPartyFriends_LetGo() {
    var friend = ItemHolding;
    ItemHolding = noone;
    NovaPartyFriends_Throw(friend);
}

// ---- Through the air

// From his friend's hands so far that way, in so many steps, and so much higher in between
function NovaPartyFriends_Leap(from_x, from_y, way, far, steps = 12, high = 7, from = NovaPartyHands) {
    NovaDoes = NovaPartyDoes.Flies;
    NovaHeldBy = noone;
    // The first step happens here. A tower must not move again if its new base still has a turn this step.
    var launched = NovaPartyFriends_Carries() ? global.NovaParty.step : -1;
    NovaFlight = {launched: launched, x: from_x, y: from_y, across: way[0] * far / steps, down: way[1] * far / steps, way: way, age: 0, steps: steps, high: high, from: from, free: [from_x, from_y], again: from < NovaPartyHands};
    NovaPartyFriends_Spare();
    NovaPartyFriends_Fly();
}

function NovaPartyFriends_Fly() {
    var flight = NovaFlight, part = ++flight.age / flight.steps;
    if (NovaPartyFriends_IsWall(flight.x + flight.across, flight.y + flight.down)) {
        flight.across = 0;
        flight.down = 0;
    }
    flight.x += flight.across;
    flight.y += flight.down;
    if (NovaPartyFriends_CanLand(flight.x, flight.y)) flight.free = [flight.x, flight.y];
    x = flight.x;
    y_base = flight.y;
    y = flight.y - flight.from * (1 - part) - flight.high * 4 * part * (1 - part);
    if (part >= 1) NovaPartyFriends_ComeDown();
    else NovaPartyFriends_CarryAbove(id);
}

// Something that stops whatever flies, a door, or the edge of the room
function NovaPartyFriends_IsWall(px, py) {
    var room_x = global.CurrentRoomX, room_y = global.CurrentRoomY;
    if (px < room_x + 14 || px > room_x + global.CurrentRoomW - 14 || py < room_y + 24 || py > room_y + global.CurrentRoomH - 26) return true;
    if (instance_place(px, py, oDoor) != noone) return true;
    var walls = ds_list_create(), count = instance_place_list(px, py, oWall, walls, false), stops = false;
    for (var i = 0; i < count; i++) {
        var wall = walls[| i];
        if (wall.BlockItems && (wall.FloorLevel == FloorLevel || (FloorLevel == LOWER && wall.FloorLevel == UPPER) || wall.FloorLevel == UPPERLOWER)) stops = true;
    }
    ds_list_destroy(walls);
    return stops;
}

// From the upper floor he may come down on the lower one. From that one nobody comes up, and below a walkway he stays there
function NovaPartyFriends_Below(px, py) { return FloorLevel == LOWER ? LOWER : GetFloorLevelID(px, py); }
function NovaPartyFriends_CanLand(px, py) { return NovaParty_CanStand(px, py, NovaPartyFriends_Below(px, py), true); }

// Into a pit, on his feet, or once more a little further if there is something on which nobody can stand. If that doesn't help, back to where he could.
// Whoever comes back from a wall onto his friend, or down on another one, hops to that one's side
function NovaPartyFriends_ComeDown() {
    var flight = NovaFlight;
    if (NovaParty_IsPit(flight.x, flight.y, NovaPartyFriends_Below(flight.x, flight.y))) {
        // The lowest one falls as usual. The others get off at the last safe place, without a second throw.
        var rider = NovaPartyFriends_Above(id);
        if (rider != noone) ItemHolding = noone;
        repeat (NovaPartyMost - 1) {
            if (rider == noone) break;
            var above = NovaPartyFriends_Above(rider);
            rider.ItemHolding = noone;
            with (rider) NovaPartyFriends_Stand(flight.free[0], flight.free[1]);
            rider = above;
        }
        NovaThrown = true;
        return NovaPartyFriends_Stand(flight.x, flight.y);
    }
    if (NovaPartyFriends_CanLand(flight.x, flight.y)) {
        var others = NovaParty_Others(), way = undefined;
        // The feet on somebody's hands above the landing place leave the ground there free.
        for (var i = 0; !flight.again && way == undefined && i < array_length(others); i++) {
            if (others[i].NovaDoes != NovaPartyDoes.Rides && point_distance(flight.x, flight.y, others[i].x, others[i].y) <= 8) way = NovaParty_WayOut(others[i]);
        }
        if (way == undefined) return NovaPartyFriends_Stand(flight.x, flight.y);
        return NovaPartyFriends_Leap(flight.x, flight.y, way, NovaPartyBeside, 8, 5, 4);
    }
    if (flight.again) return NovaPartyFriends_Stand(flight.free[0], flight.free[1]);
    var to = flight.free, from_x = flight.x, from_y = flight.y;
    for (var far = 2; far <= 26; far += 2) {
        var px = from_x + flight.way[0] * far, py = from_y + flight.way[1] * far;
        if (NovaPartyFriends_IsWall(px, py)) break;
        if (!NovaPartyFriends_CanLand(px, py)) continue;
        to = [px, py];
        break;
    }
    var distance = point_distance(from_x, from_y, to[0], to[1]), free = flight.free;
    NovaPartyFriends_Leap(from_x, from_y, distance == 0 ? [0, 0] : [(to[0] - from_x) / distance, (to[1] - from_y) / distance], distance, max(5, ceil(distance / 3)), 7, 4);
    NovaFlight.free = free;
}

// He is himself again, and nothing can hurt him for a moment
function NovaPartyFriends_Stand(px, py) {
    NovaDoes = NovaPartyDoes.Himself;
    NovaHeldBy = noone;
    NovaFlight = undefined;
    x = px;
    y = py;
    y_base = undefined;
    FloorLevel = NovaPartyFriends_Below(x, y);
    FloorLevelStr = GetFloorLevelString(FloorLevel);
    LampDim = FloorLevel;
    HitBox.x = x;
    HitBox.y = y;
    UpdateState(LinkState.Standing);
    Invincible = true;
    HitFlashingStatus = false;
    alarm[4] = 24;
    if (NovaPartyFriends_Carries()) UpdateCarryItem();
}
