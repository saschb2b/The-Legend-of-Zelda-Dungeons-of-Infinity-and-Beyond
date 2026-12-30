// Walking with the left stick and striking with the right one, while the camera is above Link.
//
// Left stick (always on, only for a stick, only from above):
//   - Eight even directions: an axis counts when it has more than 0.383 of the stick's length, from 0.3 on.
//   - He looks to the side the stick points to most, keeping his current side until another is past 51 degrees.
//   - A cross and keys keep the original SNES rules.
//
// Right stick (from above, Options > Controls > Right stick):
//   - Must rest below 0.5 once before it can strike (guards against mis-mapped axes stuck at -1/-1).
//   - Past 0.7: turns to the nearest of four sides and strikes while walking on at CarryingSpeed (13/20 on a
//     diagonal), ignoring Run. In the first three steps a flick past 55 degrees redirects sword and beam cleanly.
//   - Held at or past 0.5: keeps that side and pace (also between strokes). Held past 0.7: strikes again after
//     a 3-step pause, or at once when rolled past 55 degrees to another side.
//   - Never charges: charge, poke and spin stay on B; touching the stick never interrupts a B charge.
//   - Stands still for the stroke in doors, passages, stairs, room edges and BounceBack.
//   - Click on that stick opens Status, mutes strikes for that step and the ten after it, and uses up the push.
//
// Over the wire: the sending device zeroes right_x/right_y when the option is off or muted by a click, so both
// devices simulate every hero identically without asking local options.

global.NovaRightStick = 0; // 0: Sword (first choice), 1: Nothing
global.NovaHandsWireClick = 0; // click-mute countdown on this device when sending over the wire
global.NovaHandsWireWaitRest = false; // a click or small game uses up the push until rested below 0.5

// Where a stick of the controller is, without the dead zone of the input library.
function NovaHands_Axes(_device, _across, _down) {
    if (_device < 0) return {x: 0, y: 0};
    var zone = gamepad_get_axis_deadzone(_device);
    gamepad_set_axis_deadzone(_device, 0);
    var place = {x: gamepad_axis_value(_device, _across), y: gamepad_axis_value(_device, _down)};
    gamepad_set_axis_deadzone(_device, zone);
    return place;
}

// Whether the camera is above the hero (flat view, above in HD-2D, or multiplayer which keeps the camera above).
function NovaHands_CameraAbove() {
    return !(global.NovaHDView && global.NovaCamera == 1 && NovaThird_Fits() && !NovaThird_IsForTwo());
}

// Whether the controller in hand has a right stick.
function NovaHands_HasStick() {
    return NovaPad_Has(gp_axisrh) && NovaPad_Has(gp_axisrv);
}

// Whether the "Right stick" row is shown in Options > Controls.
function NovaHands_OptionShown() {
    return NovaHands_CameraAbove() && NovaHands_HasStick();
}

// Whether the right stick strikes for the local controller (for menus and controller drawings).
function NovaHands_RightOn() {
    return global.NovaRightStick == 0 && NovaHands_OptionShown();
}

// Nearest of the four sides. Vertical wins exact 45-degree ties, matching SNES rules for D-pad/keys over the wire.
function NovaHands_Side(_across, _down) {
    if (abs(_down) >= abs(_across)) return _down < 0 ? UP : DOWN;
    return _across < 0 ? LEFT : RIGHT;
}

// Per-hero state, stored on each oLink instance so couch and wire heroes stay independent.
// `armed` starts false so a controller whose right stick reads stuck at -1/-1 at rest never strikes until it rests below 0.5 once.
function NovaHands_State() {
    if (!variable_instance_exists(id, "NovaHands")) {
        NovaHands = {
            left_active: false, left_x: 0, left_y: 0, left_way: 0,
            armed: false, held: false, side: NONE,
            from_stick: false, stroke_step: 0, had_beam: false, rest: 0,
            click_wait: 0, muted: false
        };
    }
    return NovaHands;
}

// Local controller slot for the hero of this moment (outside wire mode), or -1.
function NovaHands_Device() {
    var slot = input_player_get_gamepad();
    if (slot >= 0) return slot;
    var seat = beyond_party_slot();
    if (seat >= 0 && seat < gamepad_get_device_count() && gamepad_is_connected(seat)) return seat;
    if (!NovaParty_IsOn()) return NovaHands_LocalDevice();
    return -1;
}

// Local controller slot while listening for this device (wire sending).
function NovaHands_LocalDevice() {
    var slot = input_player_get_gamepad();
    if (slot >= 0 && gamepad_is_connected(slot)) return slot;
    for (var i = 0; i < gamepad_get_device_count(); i++) {
        if (gamepad_is_connected(i)) return i;
    }
    return -1;
}

// Left stick to send over the wire: digital directions first, otherwise raw stick past 0.3, or zero inside the dead zone.
function NovaHands_WireLeft(_pushes, _digital = false) {
    var across = _pushes[3] - _pushes[2], low = _pushes[1] - _pushes[0];
    if (_digital) return [across, low];
    if (!instance_exists(oNovaPlay)) {
        var device = NovaHands_LocalDevice();
        if (device >= 0) {
            var stick = NovaHands_Axes(device, gp_axislh, gp_axislv);
            if (point_distance(0, 0, stick.x, stick.y) > INPUT_DEFAULT_AXIS_MIN_THRESHOLD) return [stick.x, stick.y];
        }
    }
    return point_distance(0, 0, across, low) > INPUT_DEFAULT_AXIS_MIN_THRESHOLD ? [across, low] : [0, 0];
}

// Right stick to send over the wire: mini-game finger pull in oNovaPlay (muting after it closes), otherwise right stick past 0.5 (zeroed inside rest, if off or muted).
function NovaHands_WireRight(_pull) {
    if (instance_exists(oNovaPlay)) {
        global.NovaHandsWireClick = 11;
        global.NovaHandsWireWaitRest = true;
        return _pull;
    }
    var device = NovaHands_LocalDevice();
    if (device >= 0 && gamepad_button_check_pressed(device, gp_stickr)) global.NovaHandsWireClick = 11;
    var muted = global.NovaHandsWireClick > 0;
    if (global.NovaHandsWireClick > 0) global.NovaHandsWireClick--;
    if (device < 0) {
        global.NovaHandsWireWaitRest = false;
        return [0, 0];
    }
    var stick = NovaHands_Axes(device, gp_axisrh, gp_axisrv);
    var len = point_distance(0, 0, stick.x, stick.y);
    if (len < 0.5) {
        global.NovaHandsWireWaitRest = false;
        return [0, 0];
    }
    if (muted) global.NovaHandsWireWaitRest = true;
    if (global.NovaRightStick != 0 || muted || global.NovaHandsWireWaitRest) return [0, 0];
    return [stick.x, stick.y];
}

function NovaHands_LeftStick() {
    if (beyond_party_apart()) return {x: beyond_party_held(1), y: beyond_party_held(2)};
    return NovaHands_Axes(NovaHands_Device(), gp_axislh, gp_axislv);
}

function NovaHands_RightStick() {
    if (NovaThird_On() || instance_exists(oNovaPlay)) return {x: 0, y: 0};
    if (beyond_party_apart()) return {x: beyond_party_held(3), y: beyond_party_held(4)};
    if (global.NovaRightStick != 0) return {x: 0, y: 0};
    return NovaHands_Axes(NovaHands_Device(), gp_axisrh, gp_axisrv);
}

// Once per step of oLink, before any early exit, so click cooldown, re-arm and flick redirection stay accurate.
function NovaHands_Step() {
    static release = 0.5, strike = 0.7, window = 3, roll_keep = 55;
    var hands = NovaHands_State();
    if (!beyond_party_apart()) {
        var device = NovaHands_Device();
        if (device >= 0 && gamepad_button_check_pressed(device, gp_stickr)) hands.click_wait = 11;
    }
    if (instance_exists(oNovaPlay)) {
        hands.click_wait = max(hands.click_wait, 11);
        hands.muted = true;
        hands.armed = false;
        hands.held = false;
        hands.side = NONE;
        hands.from_stick = false;
        hands.had_beam = false;
        return;
    }
    hands.muted = hands.click_wait > 0;
    if (hands.click_wait > 0) hands.click_wait--;

    var right = NovaHands_RightStick();
    var len = point_distance(0, 0, right.x, right.y);
    if (len < release) {
        hands.armed = true;
        hands.held = false;
        hands.side = NONE;
    } else if (hands.muted) {
        hands.armed = false;
    }

    if (State == LinkState.Sword && hands.from_stick) {
        hands.stroke_step++;
        if (hands.stroke_step < window && !hands.muted && len > strike && SwordChargeAllowed) {
            var way = NovaThird_WayTo(right.x, right.y);
            if (abs(angle_difference(way, NovaThird_WayOf(Facing))) > roll_keep) {
                var side = NovaHands_Side(right.x, right.y);
                if (side != Facing) NovaHands_Redirect(hands, side);
            }
        }
        hands.rest = 0;
    } else {
        hands.from_stick = false;
        hands.had_beam = false;
        hands.rest++;
    }
}

// Redirects a right-stick stroke within its first three steps so a flick never fires on a transient direction.
function NovaHands_Redirect(_hands, _side) {
    Facing = _side;
    _hands.side = _side;
    UpdateSprites();
    with (oSword) {
        switch (oLink.Facing) {
            case DOWN: SwordSpinSparkle_Dir = 240; break;
            case UP: SwordSpinSparkle_Dir = 60; break;
            case RIGHT: SwordSpinSparkle_Dir = 330; break;
            case LEFT: SwordSpinSparkle_Dir = 150; break;
        }
    }
    if (_hands.had_beam && !instance_exists(oSwordBeam)) {
        var floor_str = GetFloorLevelString(FloorLevel);
        instance_create_layer(x, y, "ObjsHigher_" + floor_str, oSwordBeam, {FloorLevel: FloorLevel});
        return;
    }
    with (oSwordBeam) {
        if (AllowCollision) continue;
        var moved = max(0, 4 - alarm[0]);
        vx = 0;
        vy = 0;
        switch (oLink.Facing) {
            case UP: vy = -Speed; break;
            case DOWN: vy = Speed; break;
            case LEFT: vx = -Speed; break;
            case RIGHT: vx = Speed; break;
        }
        x = oLink.x + vx * moved;
        ObjSetY(oLink.y - 6 + vy * moved);
        if (instance_exists(BeamEffectInst)) {
            var bx = x, by = y, bvx = vx, bvy = vy;
            with (BeamEffectInst) {
                x = bx;
                y = by;
                vx = bvx;
                vy = bvy;
                RotDir = oLink.Facing == RIGHT ? -1 : 1;
                var base = oLink.Facing == DOWN ? 180 : (oLink.Facing == LEFT || oLink.Facing == RIGHT ? 90 : 0);
                RotAngle = (base + RotDir * RotSpeed * moved + 3600) mod 360;
                for (var i = 0; i < 4; i++) {
                    BeamPosX[i] = x + lengthdir_x(RotDist, RotAngle + i * 15);
                    BeamPosY[i] = y + lengthdir_y(RotDist, RotAngle + i * 15);
                }
            }
        }
    }
}

// Left stick steering from above: eight even directions from 0.3 on, leaving cross and keys untouched.
function NovaHands_Steer() {
    static dead = 0.3, half = 0.383;
    var hands = NovaHands_State();
    hands.left_active = false;
    if (NovaThird_On()) return;
    var stick = NovaHands_LeftStick();
    var len = point_distance(0, 0, stick.x, stick.y);
    if (len <= dead) return;
    hands.left_active = true;
    hands.left_x = stick.x;
    hands.left_y = stick.y;
    hands.left_way = NovaThird_WayTo(stick.x, stick.y);
    var nx = stick.x / len, ny = stick.y / len;
    keyUp = ny < -half;
    keyDown = ny > half;
    keyLeft = nx < -half;
    keyRight = nx > half;
}

// Left stick facing from above: looks to the side the stick points to most, keeping the current side up to 51 degrees.
function NovaHands_Faces() {
    static keeps = 51;
    if (NovaThird_On()) return false;
    if (NovaHands_Leads()) return true;
    var hands = NovaHands_State();
    if (!hands.left_active) return false;
    if (abs(angle_difference(hands.left_way, NovaThird_WayOf(Facing))) > keeps) {
        Facing = NovaHands_Side(hands.left_x, hands.left_y);
    }
    return true;
}

// Whether Link may start a sword stroke right now (only where the sword button would strike, never interrupting a B charge).
function NovaHands_CanStrike() {
    return !NovaThird_On() && !global.Paused && !global.ArcadeVP_Show && !instance_exists(oNovaPlay)
        && !instance_exists(oDialogueBox) && !instance_exists(oInventory) && !instance_exists(oMap) && !instance_exists(oMenu_Game)
        && oCamera.RoomTransition == NONE && !StairsAutoMove && !BounceBack && SwordCharge == 0
        && ItemHolding == noone && global.Inventory.ItemData[ItemClass.Sword].Index != -1
        && (State == LinkState.Standing || State == LinkState.Walking || State == LinkState.Pushing);
}

// Right stick strike initiation. Sets Facing and returns true when a new stroke begins in this step.
function NovaHands_Strikes() {
    static strike = 0.7, roll_keep = 55;
    var hands = NovaHands_State();
    if (hands.muted || !NovaHands_CanStrike()) return false;
    var right = NovaHands_RightStick();
    var len = point_distance(0, 0, right.x, right.y);
    if (len <= strike) return false;
    var way = NovaThird_WayTo(right.x, right.y);
    var side = NovaHands_Side(right.x, right.y);
    var rolled = hands.held && hands.side != NONE && abs(angle_difference(way, NovaThird_WayOf(hands.side))) > roll_keep;
    var again = hands.held && hands.rest > 3;
    if (!hands.armed && !rolled && !again) return false;
    if (again && !rolled && hands.side != NONE) side = hands.side;
    hands.armed = false;
    hands.held = true;
    hands.side = side;
    hands.from_stick = true;
    hands.stroke_step = 0;
    hands.rest = 0;
    hands.had_beam = SwordLevel(Swords.Master) && LinkHealth == global.Inventory.ItemData[ItemClass.HeartPiece].Amount && !instance_exists(oSwordBeam);
    Facing = side;
    return true;
}

// Whether walking during a right-stick stroke must stop here so doors, passages, stairs and room edges are never bypassed.
function NovaHands_StopsAt(_x, _y) {
    if (InDoor || InDoor_House || InDoorPassage != 0 || StairsAutoMove || oCamera.RoomTransition != NONE) return true;
    if (NovaDoorway_Here() != noone) return true;
    if (instance_place(_x, _y, oDoor) != noone) return true;
    if (instance_place(_x, _y + 6, oHouseDoor) != noone) return true;
    if (instance_place(_x, _y + 6 - NovaPartyDoors_BeforeWall(), oCastleWallDoor) != noone) return true;
    if (OnStairs(_x, _y) != NONE) return true;
    if (is_struct(global.CurrentRoom)) {
        var r = global.CurrentRoom;
        if (_x <= r.x + 16 || _x >= r.x + r.width - 16 || _y <= r.y + 28 || _y >= r.y + r.height - 28) return true;
    }
    return false;
}

// Whether Link keeps walking during a stroke begun with the right stick.
function NovaHands_WalksOn() {
    return State == LinkState.Sword && NovaHands_State().from_stick && !BounceBack && !NovaHands_StopsAt(x, y);
}

// While the right stick is held he keeps its side and pace, also between strokes.
function NovaHands_Leads() {
    return !NovaThird_On() && SwordCharge == 0 && NovaHands_State().held;
}
