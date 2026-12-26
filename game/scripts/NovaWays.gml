// The ways out of the room, and where one falls: doors, stairs and holes. A sign at the edge of the picture makes way for them, so that nobody looks
// for a door that a word has covered. What is hidden stays hidden: a sign that made way for it would give it away.

// Whether a door looks like one. A curtain can hang before a wall as well, and an illusion is one
function NovaWays_IsSeen(door) {
    switch (door.Status) {
        case DoorStatus.Secret_Closed:
        case DoorStatus.Curtain:
        case DoorStatus.Unused: return false;
    }
    return door.SecretType != SecretDoor.Illusion;
}

// [x, y, width, height] of each of them in the picture. `across` and `down` are a pixel of the game there
function NovaWays_Here(across, down) {
    var ways = [];
    with (oDoor) if (RoomIndex == global.CurrentRoomIndex && NovaWays_IsSeen(id)) NovaWays_Add(ways, x, y, x + 32, y + 32, across, down);
    with (oHouseDoor) NovaWays_Add(ways, x - 4, y - 16, x + 20, y + 8, across, down);
    with (oWall) if (IsHole || IsStairs) NovaWays_Add(ways, bbox_left, bbox_top, bbox_right, bbox_bottom, across, down);
    return ways;
}

function NovaWays_Add(ways, x1, y1, x2, y2, across, down) {
    var from = NovaHD_Point(x1, y1), to = NovaHD_Point(x2, y2);
    array_push(ways, [from[0] * across, from[1] * down, (to[0] - from[0]) * across, (to[1] - from[1]) * down]);
}

// Whether one of them lies behind this part of the picture
function NovaWays_LieBehind(ways, place) { return NovaUI_Room(place, ways) < -2; }
