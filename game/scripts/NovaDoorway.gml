// While the camera goes on to the next room Link walks there by himself, and something solid may hold him up on the border. The room behind him then goes
// to sleep with everything in it, and nobody would wake him there. So before that happens he comes to stand where he would have come to, or on the next free
// place: along an open edge, as in a village, and farther on through a door, which is no wider than he is. Beside a door are only walls, and behind these
// the dark, from where he would walk off the map. But nobody comes through a door that is locked on its other side: he stands before the lock. Runs in Link,
// at the end of the camera's way. Over an open edge he goes less far than through a door, and back from such a lock the game takes him as over an open edge.
// Of two who play together one comes through the door of a boss right behind his friend, and is still so far behind him there (NovaPartyDoors_WalkIn). Whoever is
// a light or sits on his friend goes over everything.
function NovaDoorway_Arrive(way, is_open) {
    var behind = 0;
    if (NovaParty_IsOn()) {
        if (NovaDoes != NovaPartyDoes.Himself) return;
        behind = NovaBehind;
    }
    var old = global.CurrentRoom, deep = FloorLevel * 24, ahead = way == LEFT || way == UP ? -4 : 4;
    if (rectangle_in_rectangle(bbox_left, bbox_top, bbox_right, bbox_bottom, old.x + 0.25, old.y + 0.25, old.x + old.width - 0.25, old.y + old.height - 0.25) == 0) return;
    var door = is_open ? noone : LastDoorID;  // where he was last, and that may be the door before him already
    if (door != noone && door.RoomIndex == global.CurrentRoomIndex) door = door.LinkedDoor;
    if (door != noone && door.Status == DoorStatus.Locked) ahead = -sign(ahead);  // on the upper level he just fits in between such a lock and the border
    var is_edge = is_open && !NovaDoorway_IsBefore(way), to_x = x, to_y = y;
    switch (way) {
        case LEFT: to_x = old.x - (is_open ? 10 : 40 - deep) + behind; break;
        case RIGHT: to_x = old.x + old.width + (is_open ? 10 : 40 - deep) - behind; break;
        case UP: to_y = old.y - (is_open ? 15 : 28 - deep) + behind; break;
        case DOWN: to_y = old.y + old.height + (is_open ? 15 : 45 - deep) - behind; break;
    }
    if (behind > 0 && point_distance(x, y, to_x, to_y) < 4) return;
    x = to_x;
    y = to_y;
    var from_x = x, from_y = y, is_free = false;
    for (var off = 0; abs(off) <= 64 && !is_free; off = is_edge ? (off > 0 ? -off : 4 - off) : off + ahead) {
        if ((way == LEFT || way == RIGHT) == is_edge) y = from_y + off; else x = from_x + off;
        is_free = NovaDoorway_IsFree(global.Level.Rooms[global.TransitionRoomIndex]);
    }
    if (!is_free) {
        x = from_x;
        y = from_y;
    }
    HitBox.x = x;
    HitBox.y = y;
}
// Many doors are locked on one side only. Whoever comes to such a door from its open side and has no key is held up between the two rooms, where no walls are
// beside him, only the dark, and would walk off the map. So there he only walks to and fro, back into the room from which he has come or on through the door
// as soon as he has a key. Runs in Link's step, before the walls stop him
function NovaDoorway_Keep() {
    if (InDoor || oCamera.RoomTransition != NONE) return;
    var door = NovaDoorway_Here();
    if (door == noone) return;
    if (door.Location == "Top" || door.Location == "Bottom") vx = 0; else vy = 0;
}
// The door of his room between which and the next room he stands, or none
function NovaDoorway_Here() {
    var here = noone;
    with (oDoor) {
        if (RoomIndex != global.CurrentRoomIndex || FloorLevel != other.FloorLevel) continue;
        var area = PassageArea;
        if (rectangle_in_rectangle(other.bbox_left, other.bbox_top, other.bbox_right, other.bbox_bottom, area[0], area[1], area[2], area[3]) != 0) here = id;
    }
    return here;
}
// Whether a door is on this side of his room in his line, near or far: something solid may have pushed him back out of its doorway
function NovaDoorway_IsBefore(way) {
    var side = way == LEFT ? "Left" : (way == RIGHT ? "Right" : (way == UP ? "Top" : "Bottom")), is_before = false;
    with (oDoor) {
        if (RoomIndex != global.CurrentRoomIndex || FloorLevel != other.FloorLevel || Location != side) continue;
        var area = PassageArea;
        if (way == LEFT || way == RIGHT) is_before |= other.bbox_bottom > area[1] && other.bbox_top < area[3];
        else is_before |= other.bbox_right > area[0] && other.bbox_left < area[2];
    }
    return is_before;
}
// Whether Link stands in this room, and in nothing that holds him up
function NovaDoorway_IsFree(place) {
    if (!point_in_rectangle(x, y, place.x, place.y, place.x + place.width, place.y + place.height)) return false;
    var walls = ds_list_create(), many = instance_place_list(x, y, oWall, walls, false), is_free = true;
    for (var i = 0; i < many; i++) {
        if (walls[| i].BlockLink && Collision_CheckFloorLevel(FloorLevel, walls[| i])) is_free = false;
    }
    ds_list_destroy(walls);
    return is_free;
}
