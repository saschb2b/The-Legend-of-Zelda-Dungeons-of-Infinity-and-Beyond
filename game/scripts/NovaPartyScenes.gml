// What has to do with one of them while the others go on: somebody who talks with him, a thing that he looks at, a chest that he opens, a scene that holds him.
//
// All of these ask for "the" hero in each step: whether his page is still open, what he has answered, where he stands. So such a thing is his from the moment in
// which he turns to it until it has let go of him, and nobody else can turn to it for as long.
//
// The scenes that tell something, the crystals at the gate, Agahnim and the end, are for all: they begin when everybody is there and hold everybody.
//
// Then there is what all of them notice: a floor that shakes, and the music, which is that of the room where the first one is.

#macro NovaPartyAfter 6      // steps in which a thing that has let go of him still looks at what he has answered
#macro NovaPartySoft 0.65    // so loud is the music while somebody is in another room than the first one
#macro NovaPartySofter 0.15  // and so much of it is left while the fairies' song is there for whoever gets up

// In each step, in the moment of each hero
function NovaPartyScene_Step() {
    if (!NovaParty_IsOn()) return;
    with (oLink) {
        NovaFree = NovaDoes == NovaPartyDoes.Himself && (global.Paused || global.ArcadeVP_Show || NovaPartyScene_IsHeld(State)) ? 0 : NovaFree + 1;
        if (NovaFree == NovaPartyAfter) beyond_party_engage(noone);
        // Whoever was in the air when such a scene began comes to it now
        if (NovaDoes == NovaPartyDoes.Himself && (State == LinkState.Standing || State == LinkState.Walking) && NovaPartyScene_HoldsFriend()) UpdateState(LinkState.Idle);
    }
    if (beyond_party_now() > 0) return;
    NovaPartyScene_ShareShaking();
    NovaPartyLight_GoOnSinging();
    NovaPartyScene_SetLoudness();
}

// ---- What holds one of them. Functions of oLink

function NovaPartyScene_IsHeld(state) {
    return state == LinkState.Idle || state == LinkState.Dialogue || state == LinkState.VideoGame || state == LinkState.TreasureOpening || state == LinkState.HoldingItem || state == LinkState.Powder;
}

// Interact: whether he can turn to this one. `looks`: he only asks. Otherwise it is his from here on
function NovaPartyScene_IsFree(thing, looks = false) {
    if (!NovaParty_IsOn()) return true;
    var who = beyond_party_engaged(thing);
    if (who >= 0 && who != beyond_party_now()) return false;
    if (!looks) NovaPartyScene_Begin(thing);
    return true;
}

// UpdateState: whatever makes him stand still goes on with him
function NovaPartyScene_Holds(state, thing) {
    if (!NovaParty_IsOn() || !instance_exists(thing) || thing.id == id) return;
    if (NovaPartyScene_Tells(thing) && (state == LinkState.Idle || state == LinkState.Standing)) {
        var facing = Facing, others = NovaParty_Others();
        for (var i = 0; i < array_length(others); i++) if (others[i].NovaDoes == NovaPartyDoes.Himself) with (others[i]) {
            Facing = facing;
            UpdateState(state);
        }
    }
    if ((state == LinkState.Idle || state == LinkState.VideoGame) && beyond_party_whose(thing.id) < 0) NovaPartyScene_Begin(thing.id);
}

// Whether it goes on with the hero of this moment and not with a friend, for what the picture says about it
function NovaPartyScene_IsMine(thing) {
    if (!NovaParty_IsOn()) return true;
    var who = beyond_party_engaged(thing);
    return who < 0 || who == beyond_party_now();
}

function NovaPartyScene_Begin(thing) {
    if (!NovaParty_IsOn()) return;
    beyond_party_engage(thing);
    oLink.NovaFree = 0;
}

// Of a machine: whether its game is drawn now. Two who play at two machines each see their own
function NovaPartyScene_DrawsGame() {
    if (State == ArcadeState.UnUsed) return false;
    return !NovaParty_IsOn() || (instance_exists(global.Arcade_ActiveInst) && global.Arcade_ActiveInst.id == id);
}

// Whether another one is still playing at one
function NovaPartyScene_IsPlayed() {
    var before = beyond_party_now(), played = false;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        played = played || (global.ArcadeVP_Show && oLink.State == LinkState.VideoGame);
    }
    beyond_party_turn(before);
    return played;
}

// ---- The scenes that tell something

#macro NovaPartyTales [oCrystalEnd, oBoss_Aghanim, oAghanim_End]

function NovaPartyScene_Tells(thing) { return array_contains(NovaPartyTales, thing.object_index); }

// Whether one of them goes on with the hero of this moment. Its words are for all then, and there is one picture
function NovaPartyScene_IsTold() {
    var tales = NovaPartyTales, told = false;
    for (var i = 0; i < array_length(tales); i++) with (tales[i]) if (beyond_party_engaged(id) == beyond_party_now()) told = true;
    return told;
}

// Whoever of them presses goes on through words that are for all. Asked in the moment of the one with whom the scene goes on
function NovaPartyScene_FriendGoesOn() { return NovaParty_IsOn() && NovaPartyScene_IsTold() && NovaPartyPads_FriendPresses("action", "sword"); }

// Of oLink: whether one of them holds another one right now
function NovaPartyScene_HoldsFriend() {
    if (!instance_exists(oCrystalEnd) && !instance_exists(oBoss_Aghanim) && !instance_exists(oAghanim_End)) return false;
    var before = beyond_party_now(), holds = false;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) if (i != before) {
        beyond_party_turn(i);
        holds = holds || ((oLink.State == LinkState.Idle || oLink.State == LinkState.Dialogue) && NovaPartyScene_IsTold());
    }
    beyond_party_turn(before);
    return holds;
}

// They wait for whoever is still on his way into this room, or reads something
function NovaPartyScene_IsEverybodyHere() {
    if (!NovaParty_IsOn()) return true;
    var before = beyond_party_now(), room = global.CurrentRoomIndex, here = true;
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if (global.CurrentRoomIndex != room || oCamera.RoomTransition != NONE || global.Paused || oLink.NovaDoes == NovaPartyDoes.Flies) here = false;
    }
    beyond_party_turn(before);
    return here;
}

// What happens to all of them there, in the moment of each
function NovaPartyScene_ForEach(run) {
    if (!NovaParty_IsOn()) return run();
    var before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        run();
    }
    beyond_party_turn(before);
}

// ---- What all of them notice

// The camera of each of them shakes for itself. In one room it is the same floor
function NovaPartyScene_ShareShaking() {
    var cameras = [], before = beyond_party_now();
    for (var i = 0; i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        array_push(cameras, {id: oCamera.id, room: global.CurrentRoomIndex, steps: oCamera.alarm[0], amount: oCamera.ShakeAmount});
    }
    beyond_party_turn(before);
    for (var i = 0; i < array_length(cameras); i++) {
        var to = cameras[i], from = to;
        for (var n = 0; n < array_length(cameras); n++) if (cameras[n].room == to.room && cameras[n].steps > from.steps) from = cameras[n];
        if (from != to) with (to.id) {
            alarm[0] = from.steps;
            ShakeAmount = from.amount;
        }
    }
}

// Whether the hero of this moment says what is played: the first one does, and each other one while he is in the same room and doesn't leave it, or makes the next
// floor for all
function NovaPartyScene_LeadsMusic() {
    if (!NovaParty_IsOn() || beyond_party_now() == 0 || global.NovaParty.descends) return true;
    return NovaPartyScene_IsWithFirst(beyond_party_now()) && global.TransitionRoomIndex == -1 && !oLink.House_Entering && !oLink.House_Leaving && oLink.State != LinkState.Warping;
}

// Whether the first one is in the room of this one, or on his way there
function NovaPartyScene_IsWithFirst(who) {
    var before = beyond_party_turn(who), index = global.CurrentRoomIndex;
    beyond_party_turn(0);
    var is_with = global.CurrentRoomIndex == index || global.TransitionRoomIndex == index;
    beyond_party_turn(before);
    return is_with;
}

// Whether all others are in the room of the first one, or on their way there
function NovaPartyScene_AreAllWithFirst() {
    var before = beyond_party_turn(0), index = global.CurrentRoomIndex, are = true;
    for (var i = beyond_party_next(0); i >= 0; i = beyond_party_next(i)) {
        beyond_party_turn(i);
        if (global.CurrentRoomIndex != index && global.TransitionRoomIndex != index) are = false;
    }
    beyond_party_turn(before);
    return are;
}

// What is played instead of a song that somebody wishes who doesn't say so: nothing else than now, but the song of a star ends with the star. -1: no other one
function NovaPartyScene_SongInstead() {
    var before = beyond_party_turn(0), song = -1;
    if (oMusic.SongPlaying_Index == SongIndex.Star && !oLink.StarActive) song = global.Level.Rooms[global.TransitionRoomIndex != -1 ? global.TransitionRoomIndex : global.CurrentRoomIndex].RoomSongIndex;
    beyond_party_turn(before);
    return song;
}

function NovaPartyScene_SetLoudness() {
    var party = global.NovaParty, to = NovaPartyScene_AreAllWithFirst() ? 1 : NovaPartySoft, sings = party.sings > NovaPartySongFades;
    if (sings) to *= NovaPartySofter;
    if (party.loud == to) return;
    party.loud = party.loud < to ? min(party.loud + 0.01, to) : max(party.loud - (sings ? 0.05 : 0.01), to);
    if (oMusic.State == MusicState.Playing) _Music_SetGain(oMusic.SongPlaying_Gain);
}
