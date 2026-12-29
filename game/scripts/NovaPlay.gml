// Games that one can join and leave at any time. One invisible child of oNovaPlay for each kind, only while somebody plays or walks back.
// In Create call NovaPlay_Start with the middle and half size of the area that fits into one picture, in room pixels.
// From oLink call NovaPlay_Join with the furniture and kind. It stops this hero and adds him to Players. Extend the returned player as needed.
// In Step call NovaPlay_Listen(listen, left). In the player's moment listen(player) reads the buttons and returns true to leave.
// For a finger use NovaPlay_Pull. For a turn that can expire use NovaPlay_WaitsTooLong and clear Idle when the player moves.
// left(player, index) runs after removal, even when a controller or its hero is gone. It can pass the turn or end the round.
// Move each player towards GoalX/Y with NovaPlay_Walk and put him in the picture with NovaPlay_ShowPlayer.
// NovaPlay_Back() walks those in Leaving home, or takes a function for the game's own path. It releases each hero in his moment.
// Call NovaPlay_Hush() for the song to step back. The game may end when Players and Leaving are empty and Hushed is zero.
// Only the picture asks NovaPlay_Sees and NovaPlay_PlaysFor. A game reads its own buttons even when somebody else shares its picture.

function NovaPlay_Start(middle_x, middle_y, half_w, half_h) {
    Players = [];
    Leaving = [];
    Idle = 0;
    Hushed = 0;
    PlayArea = [middle_x, middle_y, half_w, half_h];
}

function NovaPlay_Join(table, kind) {
    global.Paused = true;
    input_clear_momentary(true);
    UpdateState(LinkState.Idle);
    if (!instance_exists(kind)) instance_create_layer(table.x, table.y, table.layer, kind, {Table: table.id});
    var player = {Place: NovaParty_IsOn() ? beyond_party_now() : 0, Hero: id, Since: 0, Leaves: 0, FromX: x, FromY: y, ShownX: x, ShownY: y,
        AsideX: x, AsideY: y, GoalX: x, GoalY: y, IsThere: false, Walked: 0, Pace: 0};
    with (kind) array_push(Players, player);
    return player;
}

function NovaPlay_Plays(kind = oNovaPlay) {
    var place = NovaParty_IsOn() ? beyond_party_now() : 0;
    with (kind) if (NovaPlay_Find(place) >= 0) return true;
    return false;
}

// The game he plays, its negative when he stands close enough to watch, or zero. Two games may share a room.
function NovaPlay_Sees(sees) {
    var place = NovaParty_IsOn() ? beyond_party_now() : 0, watches = 0;
    with (oNovaPlay) {
        if (NovaPlay_Find(place) >= 0) return id;
        var more = abs(sees) == id ? 6 : 0;
        if (NovaHD_On() && abs(oLink.x - PlayArea[0]) < PlayArea[2] + more && abs(oLink.y - PlayArea[1]) < PlayArea[3] + more) watches = -id;
    }
    return watches;
}

function NovaPlay_PlaysFor() {
    var place = NovaParty_IsOn() ? beyond_party_now() : 0;
    with (oNovaPlay) {
        var index = NovaPlay_Find(place);
        if (index >= 0) return Players[index].Since;
    }
    return -1;
}

function NovaPlay_Find(place) {
    for (var i = 0; i < array_length(Players); i++) if (Players[i].Place == place) return i;
    return -1;
}

// Calls `run` with this player, in his moment
function NovaPlay_In(player, run) {
    if (!NovaParty_IsOn()) return run(player);
    var before = beyond_party_turn(player.Place), answer = run(player);
    beyond_party_turn(before);
    return answer;
}

function NovaPlay_Listen(listen, left) {
    for (var i = array_length(Players) - 1; i >= 0; i--) {
        var player = Players[i];
        player.Since++;
        var gone = NovaPlay_In(player, NovaPlay_IsGone);
        if (gone || NovaPlay_In(player, listen)) NovaPlay_Leave(player, i, gone, left);
    }
}

function NovaPlay_Leave(player, index, at_once, left) {
    array_delete(Players, index, 1);
    player.Leaves = at_once ? 1000 : 1;
    array_push(Leaving, player);
    left(player, index);
}

function NovaPlay_WaitsTooLong(patience) { return ++Idle >= patience && array_length(Players) >= 2; }

// Somebody whom no controller moves any more, who has gone home, or whom something else has taken away. In his moment
function NovaPlay_IsGone(player) {
    if (!instance_exists(player.Hero) || !NovaPlay_IsHere(player)) return true;
    if (!NovaParty_IsOn()) return !global.Paused;
    with (player.Hero) return NovaParts || NovaDoes != NovaPartyDoes.Himself || NovaPartyLight_IsAway() || !global.Paused;
}

// Whether he still stands where this has put him, or something has taken him elsewhere
function NovaPlay_IsHere(player) { return abs(player.Hero.x - player.ShownX) + abs(player.Hero.y - player.ShownY) < 8; }

// While somebody plays or walks back his hands are full. A function of oLink.
function NovaPlay_HandsFull() {
    var hero = id;
    with (oNovaPlay) {
        for (var i = 0; i < array_length(Players); i++) if (Players[i].Hero == hero) return true;
        for (var i = 0; i < array_length(Leaving); i++) if (Leaving[i].Hero == hero) return true;
    }
    return false;
}

function NovaPlay_Walk(player, pace = 1.4) {
    var dx = player.GoalX - player.AsideX, dy = player.GoalY - player.AsideY, far = sqrt(dx * dx + dy * dy);
    if (far > pace) {
        dx *= pace / far;
        dy *= pace / far;
    }
    player.AsideX += dx;
    player.AsideY += dy;
    player.IsThere = far <= pace;
}

function NovaPlay_ShowPlayer(player, new_x, new_y, looks, plays = false, leans = 0, wins = false) {
    var hero = player.Hero;
    if (!instance_exists(hero)) return;
    var dx = new_x - hero.x, dy = new_y - hero.y, pace = sqrt(dx * dx + dy * dy);
    player.ShownX = new_x;
    player.ShownY = new_y;
    player.Pace += (pace - player.Pace) * 0.3;
    player.Walked += pace;
    with (hero) {
        x = new_x;
        y = new_y;
        if (player.Pace > 0.9 && !plays) {
            Facing = abs(dx) > abs(dy) ? (dx > 0 ? RIGHT : LEFT) : (dy > 0 ? DOWN : UP);
            sprite_index = Facing == LEFT ? global.LinkSpr_Walk_Left : Facing == RIGHT ? global.LinkSpr_Walk_Right : Facing == UP ? global.LinkSpr_Walk_Up : global.LinkSpr_Walk_Down;
            image_index = floor(player.Walked / 4.2) mod image_number;
        } else if (wins) {
            Facing = DOWN;
            sprite_index = global.LinkSpr_HoldingItem;
            image_index = 0;
        } else {
            Facing = looks;
            if (plays) sprite_index = looks == LEFT ? global.LinkSpr_Push_Left : looks == RIGHT ? global.LinkSpr_Push_Right : looks == UP ? global.LinkSpr_Push_Up : global.LinkSpr_Push_Down;
            else sprite_index = looks == LEFT ? global.LinkSpr_Stand_Left : looks == RIGHT ? global.LinkSpr_Stand_Right : looks == UP ? global.LinkSpr_Stand_Up : global.LinkSpr_Stand_Down;
            image_index = plays ? leans : 0;
        }
    }
}

function NovaPlay_Back(walk = undefined) {
    for (var i = array_length(Leaving) - 1; i >= 0; i--) {
        var player = Leaving[i];
        if (player.Leaves++ < 90 && instance_exists(player.Hero)) {
            if (walk != undefined) walk(player);
            else {
                player.GoalX = player.FromX;
                player.GoalY = player.FromY;
                NovaPlay_Walk(player);
                if (!player.IsThere) NovaPlay_ShowPlayer(player, player.AsideX, player.AsideY, DOWN);
            }
            if (!player.IsThere) continue;
        }
        array_delete(Leaving, i, 1);
        NovaPlay_In(player, NovaPlay_Release);
    }
}

// He is back where he came from, and does what he likes. In his moment
function NovaPlay_Release(player) {
    if (!instance_exists(player.Hero)) return;
    var is_here = NovaPlay_IsHere(player);
    with (player.Hero) {
        if (!global.Paused) return; // something else has him already
        if (is_here) {
            x = player.FromX;
            y = player.FromY;
        }
        UpdateState(LinkState.Standing);
        image_index = 0; // that of his walk is not one of his shield's
    }
    global.Paused = false;
    input_clear_momentary(true);
}

// The song is softer as long as all who are in this adventure are there
function NovaPlay_Hush() {
    static takes = 40;
    var to = array_length(Players) > 0 && (!NovaParty_IsOn() || NovaPartyScene_AreAllWithFirst()) ? 1 : 0;
    if (Hushed == to) return;
    Hushed = Hushed < to ? min(Hushed + 1 / takes, 1) : max(Hushed - 1 / takes, 0);
    if (oMusic.State == MusicState.Playing) _Music_SetGain(oMusic.SongPlaying_Gain);
}

function NovaPlay_SongIs(kind = oNovaPlay) {
    var hush = 0;
    with (kind) hush = max(hush, Hushed);
    return 1 - 0.6 * hush;
}

#macro NovaPlayFinger 0.27  // of the height of a window: so far a finger draws the cue all the way back

// ---- What is pressed

// How far whoever plays has pulled with his finger, 1 for all of the way, to the east and to the south, or undefined. In his moment
function NovaPlay_Pull() {
    var pull = beyond_party_apart() ? [beyond_party_held(3), beyond_party_held(4)] : NovaParty_IsOn() && beyond_party_now() != 0 ? [0, 0] : NovaPlay_Finger();
    return pull[0] == 0 && pull[1] == 0 ? undefined : pull;
}

// Only the outline under the finger needs the pointer itself.
function NovaPlay_FingerState() {
    static finger = {pointer: -1, x: 0, y: 0};
    return finger;
}

// The same of whoever sits at this device, or zero. A finger, or the mouse with its left button, may come down everywhere but on a button of the glass
function NovaPlay_Finger() {
    static none = [0, 0];
    var finger = NovaPlay_FingerState();
    if (!instance_exists(oNovaPlay)) {
        finger.pointer = -1;
        return none;
    }
    var high = display_get_gui_height();
    if (finger.pointer < 0) {
        finger.pointer = NovaTap_Catch(0, 0, display_get_gui_width(), high);
        if (finger.pointer < 0) return none;
        finger.x = device_mouse_x_to_gui(finger.pointer);
        finger.y = device_mouse_y_to_gui(finger.pointer);
    }
    if (!device_mouse_check_button(finger.pointer, mb_left)) {
        finger.pointer = -1;
        return none;
    }
    with (oNovaDance) if (NovaPlay_Find(max(0, beyond_party_only())) >= 0) return NovaDance_Finger(finger.pointer);
    var across = (device_mouse_x_to_gui(finger.pointer) - finger.x) / (NovaPlayFinger * high), down = (device_mouse_y_to_gui(finger.pointer) - finger.y) / (NovaPlayFinger * high);
    if (NovaHD_On()) down /= 0.829; // that view looks at the table from the side, and this is the way on its cloth
    var far = sqrt(across * across + down * down);
    return far > 1 ? [across / far, down / far] : [across, down];
}
