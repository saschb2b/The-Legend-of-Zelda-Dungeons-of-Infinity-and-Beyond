// Options > Display > Camera: Behind. The eye of the HD-2D view goes behind Link, who walks where the stick points as seen from there. What the engine asks for
// of all this are the globals NovaThird... (engine/view/hd_view.cpp). What its picture has to show is in NovaThirdSees.gml, and whom he holds on to
// in NovaThirdHold.gml.

global.NovaCamera = 0; // what is chosen: 0 above him, 1 behind him,
global.NovaLookSpeed = 5; // how quickly one looks around there, from 0 to 10,
global.NovaLookInvert = false; // and whether up is down then
global.NovaThird = false; // whether the picture is that of the eye behind him, also while it flies
global.NovaThirdTurn = 0; // the way in which it looks: 0 to the north, 90 to the east,
global.NovaThirdDown = 12; // and how far down
global.NovaThirdAway = 88; // from so far behind him
global.NovaThirdDoor = -1; // the way in which it looks when he goes through a door, and below 0 when he does not
global.NovaThirdHolds = 0; // how far away the one is that he holds on to, and 0 when he does not
global.NovaThirdTalks = 0; // and how far before the eye who talks with him
global.NovaThirdOff = 0; // how far north of his place he is drawn, before something solid
global.NovaThirdEye = undefined; // what NovaThird_Step knows of it
global.NovaThirdFlight = 1; // how far it has flown to him from where today's view has it,
global.NovaThirdLeaves = false; // and whether it flies back there
global.NovaThirdPlacing = false;
// Hands on the two sticks and a finger on ZL that only a scene or a test has. For whoever plays by himself the keys mean the sides of the room.
global.NovaThirdWalkX = 0;
global.NovaThirdWalkY = 0;
global.NovaThirdHandX = 0;
global.NovaThirdHandY = 0;
global.NovaThirdHold = false;
global.NovaThirdKeysOfRoom = false;

function NovaThird_On() { return global.NovaThird && NovaHD_On() && instance_exists(oLink); }

// --- Which side of him the eye sees ---------------------------------------------------------------------------------------------------------------------

// He looks that way in the room and shows this side to the eye: UP is his back. While he walks between two of the four ways he shows the one that is nearest
// to where he goes, and keeps it for a while beyond the middle between two.
function NovaThird_Seen(_way) {
    static ways = [UP, RIGHT, DOWN, LEFT];
    if (!NovaThird_On()) return _way;
    with (oLink) {
        var heading = NovaThird_Heading(_way), off = angle_difference(heading, global.NovaThirdTurn);
        if (!variable_instance_exists(id, "NovaSide")) NovaSide = 0;
        if (abs(angle_difference(off, NovaSide * 90)) > 56) NovaSide = (round(off / 90) + 4) mod 4;
        return ways[NovaSide];
    }
    return _way;
}

// Where he looks: 0 to the north, 90 to the east. The game knows only four ways.
function NovaThird_Heading(_facing) {
    var facing = NovaThird_WayOf(_facing);
    if (!variable_instance_exists(id, "NovaHeading") || abs(angle_difference(NovaHeading, facing)) > 62) return facing;
    return NovaHeading;
}

// For the time of his Draw event he looks that way, and holds everything as he does then. NovaThird_TurnBack ends it with what this gives.
function NovaThird_Turn() {
    if (!NovaThird_On()) return undefined;
    switch (State) {
        case LinkState.Descending: return NovaThird_TurnOnStairs();
        case LinkState.Falling:
        case LinkState.HoldingItem:
        case LinkState.Shocked:
        case LinkState.Star:
        case LinkState.Dead:
            return undefined;
    }
    var own = {facing: Facing, shield: ShieldDir, picture: sprite_index, image: image_index, pace: image_speed};
    var seen = NovaThird_Seen(Facing);
    if (seen == Facing) return own;
    Facing = seen;
    UpdateSprites();
    // A few of his ways have fewer pictures on the sides.
    image_index = min(own.image * sprite_get_number(sprite_index) / max(sprite_get_number(own.picture), 1), sprite_get_number(sprite_index) - 0.01);
    ShieldDir = NovaThird_ShieldSide();
    return own;
}

// The game's pictures for this are those from its own side, where the lintel hides his head. The eye sees his back or his face there, and him walk. Who goes down
// sinks behind the edge of the floor (NovaThird_Sinks), and who comes out of the wall is before the eye, where nothing hides him.
function NovaThird_TurnOnStairs() {
    var own = {facing: Facing, shield: ShieldDir, picture: sprite_index, image: image_index, pace: image_speed};
    Facing = NovaThird_Seen(DescendingPhase == 1 ? Facing : Dungeon_StartDir(global.Level.Index));
    State = LinkState.Walking;
    UpdateSprites();
    State = LinkState.Descending;
    image_index = own.image mod sprite_get_number(sprite_index);
    return own;
}

// So many pixels of him are below the floor by then, on his way down the stairs. For the game's own eye he sinks in its pictures.
function NovaThird_Sinks(_own) {
    static deep = 18;
    return is_undefined(_own) || DescendingPhase != 1 ? 0 : deep * clamp(_own.image / max(sprite_get_number(_own.picture) - 1, 1), 0, 1);
}

// There his lantern hangs as on somebody who walks, and goes down with him. Answers whether an eye behind him sees him.
function NovaThird_DrawLantern(_own, _is_first) {
    if (is_undefined(_own)) return false;
    var was = y, sinks = NovaThird_Sinks(_own);
    y += sinks;
    if (NovaLantern_Draw(_is_first, LinkState.Walking, Facing, floor(image_index))) LanternPlace[1] += sinks;
    y = was;
    return true;
}

// A way in the room, to the right and down, as that eye sees it
function NovaThird_SeenWay(_across, _down) {
    if (!NovaThird_On()) return [_across, _down];
    var turned_x = dcos(global.NovaThirdTurn), turned_y = dsin(global.NovaThirdTurn);
    return [_across * turned_x + _down * turned_y, _down * turned_x - _across * turned_y];
}

// To which side he holds his shield then, as Shield_Draw has it
function NovaThird_ShieldSide() {
    switch (State) {
        case LinkState.Standing:
        case LinkState.Walking:
        case LinkState.AutoMove:
            if (SwordCharge == 0) return Facing;
        case LinkState.Sword:
        case LinkState.SwordPoke:
        case LinkState.Hookshot:
        case LinkState.Rod:
            return Facing == UP ? RIGHT : (Facing == DOWN ? LEFT : UP);
        case LinkState.Boomerang:
            if (floor(image_index) == 0 && (Facing == UP || Facing == DOWN)) return Facing;
            return Facing == UP ? RIGHT : (Facing == DOWN ? LEFT : UP);
    }
    return Facing;
}

function NovaThird_TurnBack(_own) {
    if (is_undefined(_own)) return;
    Facing = _own.facing;
    ShieldDir = _own.shield;
    sprite_index = _own.picture;
    image_index = _own.image;
    image_speed = _own.pace;
}

// --- His sword ------------------------------------------------------------------------------------------------------------------------------------------

// The game works out for one side where the sword lies in his hand. In every step of it this lets it do so once for each of the four (oSword).
function NovaThird_IsPlacing() { return global.NovaThirdPlacing; }

// The renderer already turns a soldier and the weapon sprite. Choose the hand
// and drawing order on the side that the eye sees. Leave the hit object in place.
function NovaThird_SoldierSide() {
    if (!NovaThird_On()) return Dir;
    return NovaThird_SideOf(NovaThird_WayOf(Dir) - 90 * NovaHD_Quarter(x, y));
}

function NovaThird_SoldierWeapon(_side) {
    if (!NovaThird_On()) {
        with (WeaponInst) event_perform(ev_draw, 0);
        return;
    }
    if (global.LinkDead || !instance_exists(WeaponInst)) return;
    var slash = object_index == oEnemy_Soldier_Slasher;
    var frame = floor(image_index) mod 4;
    var across = 0, high = 0, squish = 1, angle = 0;
    switch (_side) {
        case UP:
            across = slash ? -9 : 7;
            high = slash ? 14 : (frame == 3 ? 14 : 8);
            squish = 0.54;
            angle = slash ? 25 : -25;
            break;
        case DOWN:
            across = slash ? 7 : (frame == 0 ? -8 : -9);
            high = slash ? 14 : (frame == 3 ? 6 : (frame == 2 ? 8 : 7));
            squish = slash ? 0.65 : 0.49;
            angle = slash ? 29 : -21;
            break;
        default:
            across = slash ? 0 : (_side == LEFT ? -1 : 1) * (frame == 3 ? 7 : 4);
            high = slash ? 11 : (frame == 3 ? 4 : (frame == 1 ? 3 : 2));
            break;
    }
    static suffix = ["", "_Up", "_Down", "_Left", "_Right"];
    var blade = asset_get_index("sSoldierWeapon_" + global.SoldierWeaponStr[Weapon] + suffix[_side]);
    if (blade < 0) return;
    var tall = sprite_get_height(blade), wide = sprite_get_width(blade);
    var ox = sprite_get_xoffset(blade), oy = sprite_get_yoffset(blade);
    var left = x + across - ox, top = y - high;
    if (_side == LEFT || _side == RIGHT) {
        draw_sprite_part_ext(blade, WeaponInst.image_index, 0, 0, wide, tall, left, top - oy, 1, 1, c_white, 1);
        return;
    }
    // Project the point a little toward the edge of the picture as it comes closer.
    var lean = dsin(angle) * squish;
    for (var row = 0; row < tall; row++) {
        draw_sprite_part_ext(blade, WeaponInst.image_index, 0, row, wide, 1, left + (row - oy) * lean, top + (row - oy) * squish, 1, squish, c_white, 1);
    }
}

function NovaThird_PlaceSword() {
    if (NovaThird_IsPlacing() || !NovaThird_On()) return;
    var facing = oLink.Facing, spin = SwordSpinSparkle_Dir, sparkle = CreateSparkle;
    global.NovaThirdPlacing = true;
    CreateSparkle = false;
    NovaPoses = [];
    for (var side = UP; side <= RIGHT; side++) {
        oLink.Facing = side;
        event_perform(ev_step, ev_step_end);
        NovaPoses[side] = {left: x - oLink.x, top: y - oLink.y, image: image_index, wide: image_xscale, high: image_yscale, turned: image_angle, deep: depth};
    }
    oLink.Facing = facing;
    SwordSpinSparkle_Dir = spin;
    CreateSparkle = sparkle;
    global.NovaThirdPlacing = false;
}

// Before him or behind him, as the eye sees it
function NovaThird_LaySword() {
    if (NovaThird_On() && variable_instance_exists(id, "NovaPoses")) depth = NovaPoses[NovaThird_Seen(oLink.Facing)].deep;
}

function NovaThird_DrawSword() {
    if (!NovaThird_On() || !variable_instance_exists(id, "NovaPoses")) return false;
    // A regular slash passes across the floor in front of him.
    // Keep the original poses, sword instance, collision frames and depths for the game.
    if (oLink.State == LinkState.Sword && NovaThird_Seen(oLink.Facing) == UP) {
        var phase = clamp(oLink.image_index, 0, 11);
        var sweep = phase < 5 ? lerp(87, 0, phase / 5) : -clamp((phase - 8) / 3, 0, 1) * 86;
        var reach = dcos(sweep), sideways = dsin(sweep) * (oLink.Facing == RIGHT ? -1 : 1);
        // Perspective makes an outstretched blade shorter and draws its point toward the vanishing point.
        var projection = 1 / (1 + 0.35 * reach);
        var dx = (sideways + 0.40 * reach) * projection;
        var dy = 0.34 * reach * projection;
        var grip = clamp(sideways * 7 + reach * 5.5, -7, 6.0);
        draw_sprite_ext(sprite_index, 0, oLink.x + grip, oLink.y - 9 - 2 * reach, 1, point_distance(0, 0, dx, dy),
            point_direction(0, 0, dx, -dy) - 90, image_blend, image_alpha);
        return true;
    }
    var pose = NovaPoses[NovaThird_Seen(oLink.Facing)];
    draw_sprite_ext(sprite_index, pose.image, oLink.x + pose.left, oLink.y + pose.top, pose.wide, pose.high, pose.turned, image_blend, image_alpha);
    return true;
}

// --- Walking --------------------------------------------------------------------------------------------------------------------------------------------

// Where the left stick points, as one sees it, is where he goes. The game goes on asking for its four keys, and gets those that are nearest to that way.
// For whoever plays by himself the keys mean the sides of the room.
function NovaThird_Steer() {
    static dead = 0.3, straight = 8, leans = 30, half = 0.383, least = 0.001;
    NovaThirdGoes = undefined;
    if (!NovaThird_On()) return;
    if (global.NovaThirdEye != undefined && global.NovaThirdEye.held) NovaThird_LookAt(global.NovaThirdEye.heading);
    var across = keyRight - keyLeft, down = keyDown - keyUp, turn = NovaThird_PictureTurn(), device = input_player_get_gamepad();
    if (global.NovaThirdKeysOfRoom) turn = 0;
    if (device >= 0) {
        var stick = NovaThird_Axes(device, gp_axislh, gp_axislv);
        if (point_distance(0, 0, stick.x, stick.y) > dead) {
            across = stick.x;
            down = stick.y;
        }
    }
    if (point_distance(0, 0, global.NovaThirdWalkX, global.NovaThirdWalkY) > dead) {
        across = global.NovaThirdWalkX;
        down = global.NovaThirdWalkY;
        turn = NovaThird_PictureTurn();
    }
    keyUp = false;
    keyDown = false;
    keyLeft = false;
    keyRight = false;
    if (!global.NovaThirdKeysOfRoom || global.NovaThirdWalkX != 0 || global.NovaThirdWalkY != 0) turn += NovaThird_Steady(across, down);
    if (across == 0 && down == 0) return;
    // Straight on where he nearly goes that way, in a doorway, and where he leans against something.
    var way = NovaThird_WayTo(across, down) + turn, side = round(way / 90) * 90, off = abs(angle_difference(way, side));
    if (off < straight || InDoorPassage || InDoor_Full || (off < leans && (PushingWall || State == LinkState.Pushing))) way = side;
    // What a sine leaves over on the way along a wall is not nothing: the game would ask the wall beside him, and push him out of it, step by step.
    var goes_x = dsin(way), goes_y = -dcos(way);
    NovaThirdGoes = {turn: (way + 720) mod 360, x: abs(goes_x) < least ? 0 : goes_x, y: abs(goes_y) < least ? 0 : goes_y};
    keyUp = NovaThirdGoes.y < -half;
    keyDown = NovaThirdGoes.y > half;
    keyLeft = NovaThirdGoes.x < -half;
    keyRight = NovaThirdGoes.x > half;
}

// An eye that turns by itself before a door does not turn him around: as long as nobody lets the stick go or points it elsewhere he goes on the same way.
// Behind the door that slowly becomes what one sees again, unless the eye has gone nearly all around him. Gives by how much he goes beside that.
function NovaThird_Steady(_across, _down) {
    static other = 35, back = 1.5, most = 100;
    var eye = global.NovaThirdEye;
    if (eye == undefined) return 0;
    var points = _across != 0 || _down != 0, aim = points ? NovaThird_WayTo(_across, _down) : 0;
    var turns = eye.door >= 0 || eye.swings >= 0;
    if (!points || (!turns && eye.beside == 0) || (eye.beside != 0 && abs(angle_difference(aim, eye.aim)) > other)) eye.beside = 0;
    else if (!turns && abs(eye.beside) < most) eye.beside -= clamp(eye.beside, -back, back);
    if (eye.beside == 0) eye.aim = aim;
    return eye.beside;
}

// As fast in every direction as the game lets him walk straight and across, in the middle
function NovaThird_Walk() {
    if (NovaThirdGoes == undefined || MoveAssistDir != NONE) return;
    var pace = 0.97 * (ItemHolding == noone && SwordCharge == 0 ? (Action[ActionKey.Run] && !InDoorPassage ? RunSpeed : WalkSpeed) : CarryingSpeed);
    vx = NovaThirdGoes.x * pace;
    vy = NovaThirdGoes.y * pace;
}

// He looks where he goes, or at whom he holds on to.
function NovaThird_Faces() {
    if (NovaThirdGoes == undefined || !NovaThird_On()) return NovaThird_On();
    if (global.NovaThirdEye == undefined || !global.NovaThirdEye.held) NovaThird_LookAt(NovaThirdGoes.turn);
    return true;
}

// The nearest of the four sides, and the one he has a little longer
function NovaThird_LookAt(_way) {
    static keeps = 56;
    NovaHeading = _way;
    if (abs(angle_difference(_way, NovaThird_WayOf(Facing))) <= keeps) return;
    Facing = NovaThird_SideOf(_way);
    if (State == LinkState.Standing) UpdateSprites();
}

// --- Where the eye is -----------------------------------------------------------------------------------------------------------------------------------

// The way of one of the four sides as the eye counts them: 0 to the north, 90 to the east
function NovaThird_WayOf(_side) { return _side == RIGHT ? 90 : (_side == DOWN ? 180 : (_side == LEFT ? 270 : 0)); }
function NovaThird_SideOf(_way) {
    static sides = [UP, RIGHT, DOWN, LEFT];
    return sides[(round(_way / 90) + 4) mod 4];
}

// The way to what is so far to the east and to the south. Where he goes depends on it, so it has to be the same number on every device: point_direction is, and an
// arc tangent is not.
function NovaThird_WayTo(_across, _down) { return (450 - point_direction(0, 0, _across, _down)) mod 360; }

// Which way the picture looks now, also while the eye flies
function NovaThird_PictureTurn() {
    var part = global.NovaThirdFlight;
    return angle_difference(global.NovaThirdTurn, 0) * part * part * (3 - 2 * part);
}

// Where a stick of the controller is. Between its own steps the game has it so that nothing counts up to half of the way, on each of its two axes.
function NovaThird_Axes(_device, _across, _down) { return NovaHands_Axes(_device, _across, _down); }

// What turns the eye: the right stick says how fast, from -1 to 1 to the right and down and soft in its middle (across, down). The mouse and a finger say how far, in
// degrees (turns, sinks). `flick` is how hard it is pushed aside, whatever speed one has chosen. A scene can lay a hand of its own on the stick.
function NovaThird_Look(_eye) {
    static soften = function(_value) {
        var much = clamp((abs(_value) - 0.18) / 0.78, 0, 1);
        return sign(_value) * much * much * (1.5 - 0.5 * much);
    };
    static mouse = 0.12, finger = 260, throws = 6, speeds = [0.315, 0.397, 0.5, 0.63, 0.794, 1, 1.26, 1.587, 2, 2.52, 3.175];
    var across = global.NovaThirdHandX, down = global.NovaThirdHandY, turns = 0, sinks = 0, device = input_player_get_gamepad();
    var quick = speeds[clamp(round(global.NovaLookSpeed), 0, array_length(speeds) - 1)], way = global.NovaLookInvert ? -1 : 1, plays = NovaThird_Plays();
    if (plays && device >= 0) {
        var stick = NovaThird_Axes(device, gp_axisrh, gp_axisrv);
        across += stick.x;
        down += stick.y;
    } else if (plays) {
        // Steam moves the mouse with the trackpads of a controller, so it only counts for whoever has none in their hands.
        var moved = NovaLook_Take();
        turns = moved[0] * mouse;
        sinks = moved[1] * mouse;
    }
    var drawn = NovaThird_Finger(_eye);
    turns += drawn.x * finger;
    sinks += drawn.y * finger;
    return {across: clamp(soften(across) * quick, -2, 2), down: clamp(soften(down) * quick, -2, 2) * way, turns: turns * quick, sinks: sinks * quick * way, flick: soften(across) + turns / throws};
}

// As long as the mouse turns the eye its left button is his sword.
function NovaThird_Strikes(_begins = false) {
    if (!NovaThird_On() || input_player_get_gamepad() >= 0 || !NovaThird_Plays()) return false;
    return _begins ? device_mouse_check_button_pressed(0, mb_left) : device_mouse_check_button(0, mb_left);
}

// Whether he can be walked around now, and nothing else asks for the mouse
function NovaThird_Plays() { return !global.Paused && !instance_exists(oMap) && !instance_exists(oInventory) && !instance_exists(oMenu_Game); }

// How far the finger has gone that came down on the right half of the picture, beside the buttons, in parts of the picture's width
function NovaThird_Finger(_eye) {
    static fingers = 11;
    var none = {x: 0, y: 0}, wide = display_get_gui_width();
    if (NovaTouch_Finger() <= 0 || !NovaThird_Plays()) _eye.finger = -1;
    else if (_eye.finger < 0) {
        for (var i = 0; i < fingers && _eye.finger < 0; i++) {
            if (device_mouse_check_button_pressed(i, mb_left) && device_mouse_x_to_gui(i) > wide / 2) _eye.finger = i;
        }
        if (_eye.finger < 0) return none;
        _eye.finger_x = device_mouse_x_to_gui(_eye.finger);
        _eye.finger_y = device_mouse_y_to_gui(_eye.finger);
    } else if (!device_mouse_check_button(_eye.finger, mb_left)) _eye.finger = -1;
    if (_eye.finger < 0) return none;
    var now_x = device_mouse_x_to_gui(_eye.finger), now_y = device_mouse_y_to_gui(_eye.finger), gone = {x: (now_x - _eye.finger_x) / wide, y: (now_y - _eye.finger_y) / wide};
    _eye.finger_x = now_x;
    _eye.finger_y = now_y;
    return gone;
}

function NovaThird_IsOpen() { return global.Level.Index == DungeonLevel.Start || (global.Level.Index == DungeonLevel.Village && !oLink.House_Inside); }

// Whoever talks with him now, or noone. In a shop these are the goods that he looks at.
function NovaThird_Speaker() {
    if (!instance_exists(oRender)) return noone;
    var message = oRender.Message;
    if (message.box == noone || !instance_exists(message.speaker)) return noone;
    if (message.speaker.object_index != oShop) return message.speaker;
    return instance_exists(oLink.ShopItemLook) ? oLink.ShopItemLook : noone;
}

// Once in a step, after he has walked. The eye hangs on him by a rope: who walks across the picture swings it around, who walks away draws it along once the
// rope is tight, and when he comes towards it, it gives way and does not turn. The right stick turns it, and then it stays so until he has walked three
// steps. Only a door is stronger than that: there it goes right behind him.
function NovaThird_Step() {
    static quick = 3, rises = 1.5, lowest = 5, highest = 45, stays = 26, comes = 40, slack = 5;
    var was_behind = global.NovaThird;
    NovaThird_Switch();
    // The view asks before Draw. A step with the old size would stretch the forest or leave black bars.
    if (was_behind != global.NovaThird && !NovaThird_IsForTwo()) NovaPicture_PlaceView(NovaHUDLayout(display_get_gui_width(), display_get_gui_height()));
    if (!NovaThird_On()) return;
    var eye = global.NovaThirdEye;
    if (eye == undefined) {
        eye = {turn: 0, goes: 0, down: 0, own: 0, sinks: 0, free: 1000, x: -1000, y: -1000, put_turn: global.NovaThirdTurn, put_down: global.NovaThirdDown, held: false, heading: 0,
            target: noone, lanmola: false, side: 1, mark: 0, flick: 0, swings: -1, around: 0, put_away: global.NovaThirdAway, back: 0, slack: 0, door: -1, beside: 0, aim: 0, listens: true,
            finger: -1, finger_x: 0, finger_y: 0, status: NovaThird_ShowStatus(false),
            // What it wants by itself (NovaThirdSees.gml): so far down and away, how quickly these change, and to where they go
            usual: 0, far: 0, tilts: 0, leaves: 0, wants: {down: 0, away: 0}, foes: 0, fights: 0, near_foes: [], wide: 0, paces: [], off: 0,
            asks: 0, row: 100, hole: 1000, blocks: 0, found_hole: 1000, found_blocks: 0};
        global.NovaThirdEye = eye;
    }
    var look = NovaThird_Look(eye), by_hand = look.across != 0 || look.down != 0 || look.turns != 0 || look.sinks != 0;
    var walked_x = oLink.x - eye.x, walked_y = oLink.y - eye.y, walked = point_distance(0, 0, walked_x, walked_y);
    eye.x = oLink.x;
    eye.y = oLink.y;
    if (walked > 40) {
        // On another floor, in a house, or beyond a mirror
        eye.turn = NovaThird_WayOf(oLink.Facing);
        eye.lanmola = false;
        eye.foes = 0;
        eye.fights = 0;
        eye.asks = 0;
        eye.hole = 1000;
        eye.blocks = 0;
        eye.row = 100;
        NovaThird_Breathe(eye, false, true);
        eye.own = 0;
        eye.goes = 0;
        eye.sinks = 0;
        eye.free = 1000;
        eye.back = 0;
        eye.slack = 0;
        eye.beside = 0;
        eye.swings = -1;
        walked = 0;
    } else {
        NovaThird_Breathe(eye, by_hand);
    }
    var talks = NovaThird_Speaker();
    // Somebody else may have turned it.
    if (global.NovaThirdTurn != eye.put_turn) {
        eye.turn = global.NovaThirdTurn;
        eye.goes = 0;
        eye.free = 0;
    }
    if (global.NovaThirdDown != eye.put_down) {
        eye.own = global.NovaThirdDown - eye.usual;
        eye.sinks = 0;
        eye.free = 0;
    }
    // Both of them have to be in the picture when he holds on to somebody. The rope has some slack before it is tight, and before the eye gives way.
    if (global.NovaThirdAway == eye.put_away) {
        var along = walked > 0 ? walked_x * dsin(eye.turn) - walked_y * dcos(eye.turn) : 0;
        eye.slack = clamp(eye.slack + along * (1 - sqr(clamp(eye.slack * sign(along) / slack, 0, 1))), -slack, slack);
        eye.back += ((eye.target == noone ? 0 : 10) - eye.back) * 0.05;
        eye.put_away = eye.far + eye.back + eye.slack;
        global.NovaThirdAway = eye.put_away;
    }
    NovaThird_Hold(eye, look);
    // Keep the same view through a dive, until he lets go or the fight ends.
    eye.lanmola = eye.held && (eye.target == noone ? eye.lanmola && instance_exists(oBoss_Lanmola_C) && oBoss_Lanmola_C.BossCount > 0 : eye.target.object_index == oBoss_Lanmola);
    // If he stops with just a toe on the threshold, let him look around again.
    // The automatic view still takes him through an actual passage.
    var looks_around = look.across != 0 || look.turns != 0;
    var at_edge = oLink.InDoor && !oLink.InDoor_Full && !oLink.InDoorPassage && oCamera.RoomTransition == NONE;
    eye.door = looks_around && at_edge && oLink.State == LinkState.Standing && !eye.held ? -1 : NovaThird_Door(eye);
    global.NovaThirdDoor = eye.door;
    var before = eye.turn;
    eye.free = by_hand ? 0 : eye.free + walked;
    // Whoever looks around while somebody talks with him goes on doing so.
    eye.listens = talks == noone || (eye.listens && !by_hand);
    var goes = look.across * quick, sinks = look.down * rises, soft = 0.22, heading = NovaThird_WayTo(walked_x, walked_y);
    if (by_hand || eye.held) eye.swings = -1;
    if (eye.door >= 0) {
        goes = clamp(angle_difference(eye.door, eye.turn) * 0.16, -6, 6);
        sinks = clamp(-eye.own * 0.05, -1, 1);
        soft = 0.3;
        eye.free = 1000;
        if (walked > 0.2) eye.swings = abs(angle_difference(heading, eye.door)) > 120 ? (eye.door + 180) mod 360 : -1;
        eye.around = 0;
    } else if (eye.lanmola) {
        // Link faces the head at once. Let it cross him before turning the view. When it dives there is nothing to follow.
        var follow = clamp((global.NovaThirdHolds - 24) / 28, 0, 1);
        goes = clamp(angle_difference(eye.heading, eye.turn) * 0.055, -2.2, 2.2) * follow;
        if (look.down == 0) sinks = clamp(-eye.own * 0.06, -1, 1);
        soft = 0.2;
        eye.free = 1000;
    } else if (eye.held) {
        // A little beside him, or he would hide the one that he holds on to, and where the room is
        var off = angle_difference(eye.turn, eye.heading), holds = instance_exists(eye.target);
        var from_x = oLink.x - global.CurrentRoomX - global.CurrentRoomW / 2, from_y = oLink.y - global.CurrentRoomY - global.CurrentRoomH / 2;
        var outside = from_x * dcos(eye.heading) + from_y * dsin(eye.heading);
        if (abs(outside) > 30) eye.side = sign(outside);
        else if (abs(off) > 6) eye.side = sign(off);
        // A quarter of a second from the side of him to behind him
        goes = holds ? clamp(angle_difference(eye.heading + 17 * eye.side, eye.turn) * 0.15, -9, 9) : clamp(angle_difference(eye.heading, eye.turn) * 0.2, -12, 12);
        if (look.down == 0) sinks = clamp(((holds ? 4 : 0) - eye.own) * 0.06, -1, 1);
        soft = holds ? 0.4 : 0.5;
        eye.free = 1000;
    } else if (talks != noone && eye.listens) {
        // Over his shoulder at that face, on the side where the eye is already
        var to = NovaThird_WayTo(talks.x - oLink.x, talks.y - oLink.y), off = angle_difference(eye.turn, to);
        if (abs(off) > 6) eye.side = sign(off);
        goes = clamp(angle_difference(to + 24 * eye.side, eye.turn) * 0.08, -3, 3);
        soft = 0.15;
        eye.swings = -1;
        eye.free = 1000;
    } else if (eye.swings >= 0) {
        // He has come through a door towards it, and nobody sees what is before him. It goes around him on one side, where there is more room.
        if (walked > 0.2) eye.swings = heading;
        var off = angle_difference(eye.swings, eye.turn);
        if (abs(off) > 150) {
            var aside = (oLink.x - global.CurrentRoomX - global.CurrentRoomW / 2) * dcos(eye.turn) + (oLink.y - global.CurrentRoomY - global.CurrentRoomH / 2) * dsin(eye.turn);
            if (eye.around == 0) eye.around = aside < 0 ? -1 : 1;
            off = abs(off) * eye.around;
        } else {
            eye.around = sign(off);
        }
        goes = clamp(off * 0.1, -5, 5);
        soft = 0.12;
        eye.free = 1000;
        if (abs(off) < 20) eye.swings = -1;
    } else if (!by_hand && walked > 0.2) {
        var off = angle_difference(heading, eye.turn), tight = clamp((eye.free - stays) / comes, 0, 1);
        goes = radtodeg(walked * dsin(off) / max(eye.far + eye.back, 1)) * clamp((150 - abs(off)) / 40, 0, 1) * tight;
        // It sees coming what would hide him, and goes around that on the free side.
        goes += clamp(NovaHD_Dodge() * 0.08, -2.5, 2.5) * tight;
        sinks = clamp(-eye.own * 0.03, -0.4, 0.4) * tight;
        soft = 0.12;
    }
    eye.goes += (goes - eye.goes) * soft;
    eye.sinks += (sinks - eye.sinks) * soft;
    if (abs(eye.goes) < 0.004) eye.goes = 0;
    if (abs(eye.sinks) < 0.004) eye.sinks = 0;
    // The mouse and a finger draw it along at once, unless he holds on to somebody or goes through a door.
    var follows = eye.door < 0 && !eye.held;
    eye.turn = (eye.turn + eye.goes + (follows ? look.turns : 0) + 720) mod 360;
    eye.own += eye.sinks + (follows ? look.sinks : 0);
    eye.down = clamp(eye.usual + eye.own, lowest, max(highest, eye.usual));
    // A thumb that has pushed it as far as it goes brings it back at once.
    if (by_hand) eye.own = eye.down - eye.usual;
    if (eye.door >= 0 || eye.swings >= 0) eye.beside = clamp(eye.beside - angle_difference(eye.turn, before), -180, 180);
    eye.put_turn = eye.turn;
    eye.put_down = eye.down;
    global.NovaThirdTurn = eye.turn;
    global.NovaThirdDown = eye.down;
    global.NovaThirdTalks = talks == noone ? 0 : max((talks.x - oLink.x) * dsin(eye.turn) - (talks.y - oLink.y) * dcos(eye.turn), 0);
    NovaThird_StandsOff(eye);
    NovaThird_Warn(eye);
}

// The way in which the eye looks when he goes through a door, or is about to: that in which he goes. If he comes towards the eye and there is no time to
// turn around, it goes ahead of him through the door. Who has come in from outside or down the stairs stands in a doorway and looks into the room. Who goes in
// there from the room comes to an end, and the eye stays where it is: there is no room to go around him. -1 where there is none, as under the open sky, where
// one room only goes on in the next. In a fight it knows nothing before he is in one: whoever steps back from an enemy, with a door behind him, mostly comes
// forward again.
function NovaThird_Door(_eye) {
    static open = [DoorStatus.Open, DoorStatus.MainEntrance, DoorStatus.Secret_Open, DoorStatus.Curtain], near = 26, further = 34, beside = 9, along = 40, turns = 6, pace = 1.94, begins = 3, inner = -4;
    var way = -1, before = -1;
    if (NovaThird_IsOpen()) return NovaThird_IsAtHole() ? 0 : -1;
    if (oCamera.RoomTransition != NONE) way = NovaThird_WayOf(oCamera.RoomTransition);
    if (_eye.door >= 0 && (way >= 0 || oLink.InDoor || oLink.InDoorPassage != 0)) return _eye.door;
    if (way < 0) {
        var goes = oLink.NovaThirdGoes == undefined ? -1 : oLink.NovaThirdGoes.turn, at_x = oLink.x, at_y = oLink.y, level = oLink.FloorLevel, holds = _eye.target != noone;
        // It needs more time the more it has to turn.
        with (oDoor) {
            if (Location == "" || FloorLevel != level) continue;
            var side = Door_LocationToDir(Location), out = NovaThird_WayOf(side), across = side == LEFT || side == RIGHT;
            var from = side == UP ? at_y - y - 24 : (side == DOWN ? y - at_y : (side == LEFT ? at_x - x - 24 : x - at_x));
            if (abs((across ? at_y - y : at_x - x) - 16) > beside || from < -80) continue;
            var comes = goes < 0 || abs(angle_difference(goes, out)) > 90;
            if (from < inner && (comes || !array_contains(open, Status))) {
                if (_eye.door >= 0 && abs(dsin(_eye.door - out)) < 0.1) return _eye.door;
                return comes || abs(angle_difference(out, _eye.turn)) > 90 ? (out + 180) mod 360 : out;
            }
            if (goes < 0 || !array_contains(open, Status) || abs(angle_difference(goes, out)) > along) continue;
            var off = abs(angle_difference(out, _eye.turn));
            if (from > (holds || (_eye.foes > 0 && off > 90) ? 0 : near + further * off / 180)) continue;
            way = out;
            before = from;
        }
    }
    if (way < 0) return -1;
    // It does not change its mind before the same door.
    if (_eye.door >= 0 && abs(dsin(_eye.door - way)) < 0.1) return _eye.door;
    return abs(angle_difference(way, _eye.turn)) > max(before / pace - begins, 0) * turns + 60 ? (way + 180) mod 360 : way;
}

// Whether he is on his way into the castle, or right before the hole in its wall
function NovaThird_IsAtHole() {
    static near = 26, beside = 9;
    if (oLink.Castle_Entering) return true;
    if (oLink.NovaThirdGoes == undefined || abs(angle_difference(oLink.NovaThirdGoes.turn, 0)) > 40) return false;
    with (oCastleWallDoor) return Opened && abs(oLink.x - x - 16) < beside && oLink.y - y - 24 < near;
    return false;
}

// Whether this device can show it at all, and fast enough for whoever does not know it yet
function NovaThird_Fits() { return NovaHD_Follows() && (global.NovaCamera == 1 || NovaHD_Strains() < 2); }

// Whether it is what the player wants
function NovaThird_IsChosen() { return global.NovaCamera == 1; }

// Whether the view can show it now, and there is somebody to follow. Two who play together share a picture, which cannot be behind both
function NovaThird_Can() { return NovaHD_On() && NovaHD_Follows() && instance_exists(oLink) && !global.ArcadeVP_Show && !instance_exists(oNovaPlay) && !NovaThird_IsForTwo(); }

// Which way the thumb leads depends on where the eye is, and what each of two players has chosen for his own picture must not decide where Link goes in the game of the other one.
// So this is true from the first step that two programs play together, also before the friend has come in
function NovaThird_IsForTwo() { return NovaParty_IsOn() || beyond_party_apart(); }

// What the options say. The eye flies from the one place to the other, at any moment, and while it is up there the picture is made in the other way. The way from
// the title into the forest goes on like that, too. Who comes back into an adventure finds it behind him.
function NovaThird_Switch() {
    static steps = 48;
    // A table or the dance floor needs its whole picture from the first step through the walk back.
    // Cabinets have a screen of their own. Keep the chosen camera for when the room returns.
    var above = NovaThird_IsForTwo() || instance_exists(oNovaPlay);
    var behind = NovaThird_IsChosen() && !above, flies = global.NovaFlight != undefined;
    if (!global.NovaThird) {
        if (instance_exists(oLink) && (!behind || flies)) oLink.NovaSeenFromAbove = true;
        if (!behind || flies || !NovaThird_Can()) return;
        global.NovaThird = true;
        global.NovaThirdFlight = variable_instance_exists(oLink.id, "NovaSeenFromAbove") ? 0 : 1;
        global.NovaThirdEye = undefined;
    }
    global.NovaThirdLeaves = !behind;
    global.NovaThirdFlight = above ? 0 : clamp(global.NovaThirdFlight + (global.NovaThirdLeaves ? -1 : 1) / steps, 0, 1);
    if (!global.NovaThirdLeaves || global.NovaThirdFlight > 0) return;
    if (global.NovaThirdEye != undefined) NovaThird_ShowStatus(global.NovaThirdEye.status);
    global.NovaThird = false;
    global.NovaThirdLeaves = false;
    global.NovaThirdFlight = 1;
}

// In today's view the panels of the status lie beside the room. This one is as wide as the screen, and they only come when somebody asks for them.
// Gives what was so before.
function NovaThird_ShowStatus(_shows) {
    var user = global.Users[global.UserIndex], before = user.Prefs[Pref.HUD];
    user.Prefs[Pref.HUD] = _shows;
    return before;
}
