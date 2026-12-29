// Holding on to an enemy with the eye behind Link (NovaThird.gml). ZL does it, and a small golden arrow says to whom.

// With ZL held, the right button of the mouse, or what lets him strafe, the eye goes behind him, and he looks that way until it is let go. If an enemy is before
// him then or comes there, both hold on to that one until he falls or is too far away. A flick of the right stick takes the next one on that side. A boss that
// hides and comes out again somewhere else is found from anywhere in his room.
function NovaThird_Hold(_eye, _look) {
    static loses = 180, close = 14, aside = 75, comes = 32, reach = 120;
    var device = input_player_get_gamepad(), held = global.NovaThirdHold || input_check("strafe") || (device >= 0 ? gamepad_button_check(device, gp_shoulderlb) && NovaThird_IsFree(gp_shoulderlb) : NovaThird_Plays() && mouse_check_button(mb_right));
    if (held && !_eye.held) {
        with (oLink) _eye.heading = NovaThird_Heading(Facing);
    }
    var boss = global.CurrentRoomIndex == global.Level.RoomIndex_Boss;
    if (held && _eye.target == noone) _eye.target = NovaThird_Before(_eye.heading, boss ? 180 : (_eye.held ? comes : aside), boss ? loses : reach);
    _eye.held = held;
    if (!held) _eye.target = noone;
    global.NovaThirdHolds = 0;
    if (abs(_look.flick) < 0.1) _eye.flick = 0;
    else if (abs(_look.flick) > 0.4 && _eye.flick == 0) {
        _eye.flick = sign(_look.flick);
        var beside = _eye.target == noone ? noone : NovaThird_Beside(_eye.target, _eye.flick);
        if (beside != noone) {
            _eye.target = beside;
            _eye.mark = 0;
        }
    }
    _eye.mark = clamp(_eye.mark + (_eye.target == noone ? -0.15 : 0.12), 0, 1);
    if (_eye.target == noone) return;
    if (!instance_exists(_eye.target) || _eye.target.Energy <= 0 || !_eye.target.CanHurtLink) {
        _eye.target = noone;
        return;
    }
    var to_x = _eye.target.x - oLink.x, to_y = _eye.target.y_base - oLink.y, far = point_distance(0, 0, to_x, to_y);
    if (far > loses) _eye.target = noone;
    else if (far > close) _eye.heading = NovaThird_WayTo(to_x, to_y);
    if (_eye.target != noone) global.NovaThirdHolds = far;
}

// Whether a button of the controller does nothing else. On one without a right stick ZL opens Status (NovaBinding_Here), and there it is Strafe that holds on.
function NovaThird_IsFree(_button) { return !NovaRemap_Takes(_button) && !NovaPad_Is(NovaBinding("hud", "gamepad"), _button); }

// Whether he can hold on to the enemy that asks, which has to be one that he sees. Of a boss with several pieces only one can be hurt, and the Lanmolas say of themselves that they are in no room.
function NovaThird_CanHold() {
    static pieces = [oBoss_Lanmola_Body, oBoss_Lanmola_Tail, oBoss_Moldorm_BodyL, oBoss_Moldorm_BodyS];
    if (RoomIndex != global.CurrentRoomIndex && object_index != oBoss_Lanmola) return false;
    return CanHurtLink && Energy > 0 && !Enemy_IsWall(object_index) && !Enemy_IsObstacle(object_index) && !array_contains(pieces, object_index) && NovaThird_Shows() && !NovaHD_Hides(x, y_base);
}

// The next one to the right (1) or left (-1) of the one that he holds on to
function NovaThird_Beside(_target, _side) {
    static reach = 170, least = 4;
    var found = noone, nearest = 180, from = NovaThird_WayTo(_target.x - oLink.x, _target.y_base - oLink.y);
    with (oEnemy) {
        if (id == _target || point_distance(x, y_base, oLink.x, oLink.y) > reach || !NovaThird_CanHold()) continue;
        var off = angle_difference(NovaThird_WayTo(x - oLink.x, y_base - oLink.y), from) * _side;
        if (off < least || off >= nearest) continue;
        found = id;
        nearest = off;
    }
    return found;
}

// The enemy that is nearest to him where he looks, so many degrees to both sides and so far away. What stands further aside counts as further away.
function NovaThird_Before(_heading, _aside, _reach) {
    var found = noone, least = 1000;
    with (oEnemy) {
        var across = x - oLink.x, down = y_base - oLink.y, far = point_distance(0, 0, across, down);
        var off = abs(angle_difference(NovaThird_WayTo(across, down), _heading)), much = far * (1 + off / 60);
        if (far > _reach || off > _aside || much >= least || !NovaThird_CanHold()) continue;
        found = id;
        least = much;
    }
    return found;
}

// A small golden arrow over the head of the one they hold on to, as large as his own pixels
function NovaThird_DrawMark(_layout) {
    static rows = [[7, #F8E078], [5, #F0B030], [3, #D08020], [1, #A05818]];
    if (!NovaThird_On() || global.NovaThirdEye == undefined) return;
    var eye = global.NovaThirdEye;
    if (eye.mark <= 0 || !instance_exists(eye.target)) return;
    var target = eye.target, place = NovaHD_Point(target.x, target.y_base), size = NovaHD_Follow(target.x, target.y_base)[0];
    var tall = clamp(target.y_base - target.y + max(sprite_get_yoffset(target.sprite_index), 16), 16, 90) + 5 + 1.2 * dsin(current_time * 0.3);
    // The head turns about its middle. Leave two pixels between its shell and the tip.
    if (target.object_index == oBoss_Lanmola) tall = target.y_base - target.y + 10;
    var wide = size * _layout.world_x, high = size * _layout.world_y;
    var middle = _layout.world_left + place[0] * _layout.world_x, tip = _layout.world_top + place[1] * _layout.world_y - tall * high;
    draw_set_alpha(eye.mark);
    // Its dark edge first, a pixel around each row
    for (var edge = 1; edge >= 0; edge--) {
        for (var i = 0; i < array_length(rows); i++) {
            var half = (rows[i][0] / 2 + edge) * wide, top = tip + (i - array_length(rows) - edge) * high;
            draw_set_color(edge ? #281A08 : rows[i][1]);
            draw_rectangle(middle - half, top, middle + half - 1, top + (1 + 2 * edge) * high - 1, false);
        }
    }
    draw_set_color(c_white);
    draw_set_alpha(1);
}

// Behind him one sees his back, and higher in the picture the face of whoever speaks. A message that would hide that lies over his legs instead. The eye still
// comes nearer when it begins, and a face above its glass sinks behind that. So whoever has more than this of his face above its lower edge counts. So does
// one who stands far before him, like a queen of the fairies: with a wall behind him the eye goes up, and that one is high in the picture.
function NovaThird_ShowsFace(_message, _tall, _height) {
    static least = 20, face = 0.5, much = 0.3, far = 48;
    var who = _message.speaker;
    if (!NovaThird_On() || !instance_exists(who) || who.object_index == oLink || who.object_index == oShop) return false;
    // The picture of the king hangs from its corner.
    var hangs = who.object_index == oVillager_King, at_x = who.x + (hangs ? 16 : 0), at_y = who.y + (hangs ? 30 : 0);
    if (point_distance(oLink.x, oLink.y, at_x, at_y) > far) return true;
    var place = NovaMessage_PlaceOf(_message, at_x, at_y);
    var high = max(hangs || !sprite_exists(who.sprite_index) ? 0 : sprite_get_yoffset(who.sprite_index), least) * NovaHD_Follow(at_x, at_y)[0] * place[2];
    var head = place[1] - high, chin = head + face * high, top = NovaMessage_Top(_message, true, _tall, _height);
    return head + much * (chin - head) < top + _tall;
}
