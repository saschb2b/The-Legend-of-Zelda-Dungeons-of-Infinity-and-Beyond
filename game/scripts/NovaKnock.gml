// What a wall answers when the hero taps it with his sword. Stone rings, and a wall that a bomb would open sounds hollow, also when he shoots or throws something
// at it. Where it only looks like a wall there is no answer at all. The game says nowhere what that means (docs/DIRECTION.md, key discovery), and nothing else
// changes by it: not the stroke, not the charge, not the dice.

enum NovaWall {
    None,   // nothing that rings: a door, a thing, too far away
    Stone,
    Hollow,
    Air
}

#macro NovaKnockEvery 20  // steps from one tap to the next while he pushes the sword that he holds out against a wall

// For the sword's Create event. It is a new one for every stroke, and another one if he holds it out afterwards
function NovaKnock_Begin() {
    Meets = NovaWall.None;  // what the blade points at. The HD-2D view reads it
    IsAsked = false;        // whether that is known
    IsClose = false;        // somebody or something is so near that this stroke may still hit it
    HasHit = false;         // and it has
    HasKnocked = false;
    KnockWait = 12;         // The stroke before may just have knocked
}

// For its End Step event, when it has looked for what it hits. `hits`: it touches something in this step
function NovaKnock_Step(hits) {
    if (global.Paused) return;
    if (KnockWait > 0) KnockWait--;
    if (oLink.State == LinkState.Sword) {
        var picture = floor(oLink.image_index);  // From 5 to 8 the blade points straight ahead, and up to 9 it can hit
        HasHit = HasHit || hits || !oLink.SwordChargeAllowed || ds_list_size(oLink.CollidedObjList) > 0;  // The last two: an enemy, and an item that he takes with it
        if (picture < 5) return;
        if (!IsAsked) {
            IsAsked = true;
            Meets = NovaKnock_Ask(15 + global.Inventory.ItemData[ItemClass.Sword].Index, oLink.Facing == UP ? -4 : 4);
            IsClose = NovaKnock_IsClose();
        }
        if (HasHit || HasKnocked || (IsClose && picture < 9)) return;
        HasKnocked = true;
        NovaKnock_Answer();
    } else if (oLink.SwordCharge > 0 && KnockWait <= 0 && !hits && NovaKnock_IsPushed()) {
        Meets = NovaKnock_Ask(4, 0);
        NovaKnock_Answer();
    }
}

// He walks against something in front of him and gets no further
function NovaKnock_IsPushed() {
    with (oLink) {
        if (State != LinkState.Walking && State != LinkState.Standing) return false;
        switch (Facing) {
            case UP: return Action[ActionKey.Up] && vy == 0;
            case DOWN: return Action[ActionKey.Down] && vy == 0;
            case LEFT: return Action[ActionKey.Left] && vx == 0;
            case RIGHT: return Action[ActionKey.Right] && vx == 0;
        }
    }
    return false;
}

function NovaKnock_IsClose() {
    static kinds = [oEnemy, oSoldierWeapon, oBone, oCrystalSwitch, oCurtain, oPickupObj, oItem];
    for (var i = 0; i < array_length(kinds); i++) if (collision_circle(oLink.x, oLink.y - 6, 48, kinds[i], false, true) != noone) return true;
    return false;
}

// Whoever fights with his back to a wall taps it more than once a second, and does not want to hear that
function NovaKnock_IsFight() {
    with (oEnemy) if (object_index != oEnemy_Chicken && point_distance(x, y, oLink.x, oLink.y) < 96) return true;
    return false;
}

// What the blade meets, at most `reach` pixels before him and `aside` from his middle if he looks up or down. Of all that stands in its way it is the nearest
function NovaKnock_Ask(reach, aside) {
    static found = ds_list_create(), sides = [[], [TOP, TOPLEFT, TOPRIGHT], [BOTTOM, BOTTOMLEFT, BOTTOMRIGHT], [LEFT, TOPLEFT, BOTTOMLEFT], [RIGHT, TOPRIGHT, BOTTOMRIGHT]];
    static places = ["", "Top", "Bottom", "Left", "Right"];
    with (oLink) {
        var x1 = x + aside, y1 = y - 5, x2 = x1 + 1, y2 = y1 + 1;
        switch (Facing) {
            case UP: y2 = bbox_top; y1 = y2 - reach; break;
            case DOWN: y1 = bbox_bottom; y2 = y1 + reach; break;
            case LEFT: x2 = bbox_left; x1 = x2 - reach; break;
            case RIGHT: x1 = bbox_right; x2 = x1 + reach; break;
        }
        var is_outside = global.Level.Index == DungeonLevel.Start, is_stone = false, nearest = infinity;
        ds_list_clear(found);
        var count = collision_rectangle_list(x1, y1, x2, y2, oWall, false, true, found, false);
        for (var i = 0; i < count; i++) {
            var wall = found[| i];
            if (!wall.BlockLink || !Collision_CheckFloorLevel(FloorLevel, wall)) continue;
            // The rim of a pit is a wall too, but only for whoever is down there. The one of the castle is there from all sides
            var is_wall = !wall.IsDoorEntrance && wall.GID >= TemplateObjGID.WallCornerBL && wall.GID <= TemplateObjGID.WallSideT
                && (is_outside || array_contains(sides[Facing], wall.Position));
            var far = NovaKnock_Way(wall) - (is_wall ? 0.5 : 0);
            if (far >= nearest) continue;
            nearest = far;
            is_stone = is_wall;
        }
        // A hidden door lies in the wall. What stands before it is nearer
        ds_list_clear(found);
        count = collision_rectangle_list(x1, y1, x2, y2, oDoor, false, true, found, false);
        for (var i = 0; i < count; i++) {
            var door = found[| i];
            if (door.FloorLevel != FloorLevel || door.Location != places[Facing] || nearest < NovaKnock_Way(door) - 2) continue;
            var is_illusion = door.SecretType == SecretDoor.Illusion;
            if (door.Status == DoorStatus.Secret_Closed) return is_illusion ? NovaWall.None : NovaWall.Hollow;
            return door.Status == DoorStatus.Secret_Open && is_illusion ? NovaWall.Air : NovaWall.None;
        }
        if (is_stone && is_outside) {
            var crack = collision_rectangle(x1, y1, x2, y2, oCastleWallDoor, false, true);
            if (crack != noone && crack.Closed) return NovaWall.Hollow;
        }
        return is_stone ? NovaWall.Stone : NovaWall.None;
    }
    return NovaWall.None;
}

// From oLink to it, the way he looks
function NovaKnock_Way(thing) {
    switch (Facing) {
        case UP: return bbox_top - thing.bbox_bottom;
        case DOWN: return thing.bbox_top - bbox_bottom;
        case LEFT: return bbox_left - thing.bbox_right;
    }
    return thing.bbox_left - bbox_right;
}

function NovaKnock_Answer() {
    if (Meets != NovaWall.Stone && Meets != NovaWall.Hollow) return;
    KnockWait = NovaKnockEvery;
    var is_hollow = Meets == NovaWall.Hollow;
    NovaKnock_Sound(is_hollow);
    if (is_hollow) NovaPulse(0.2, 0.3);
    // The tip of the blade
    var blade = global.Inventory.ItemData[ItemClass.Sword].Index < Swords.Dragon ? 13 : 17, tip_x = x, tip_y = y;
    switch (oLink.Facing) {
        case UP: tip_y -= blade; break;
        case DOWN: tip_y += blade; break;
        case LEFT: tip_x -= blade; break;
        case RIGHT: tip_x += blade; break;
    }
    instance_create_layer(floor(tip_x), floor(tip_y), "ObjsHigher_" + GetFloorLevelString(FloorLevel), oNovaKnock,
        {FloorLevel: FloorLevel, y_base: oLink.y, Hollow: is_hollow, Facing: oLink.Facing, Struck: oLink.State == LinkState.Sword});
}

function NovaKnock_Sound(is_hollow, loud = 1) {
    static stone = [Sound_NovaKnock1, Sound_NovaKnock2, Sound_NovaKnock3], hollow = [Sound_NovaKnock_Hollow1, Sound_NovaKnock_Hollow2, Sound_NovaKnock_Hollow3];
    static order = [0, 1, 2, 1, 0, 2, 0, 1, 0, 2, 1, 2], next = 0;  // Never the same one twice
    audio_play_sound((is_hollow ? hollow : stone)[order[next]], 1, false, loud * (!NovaKnock_IsFight() ? 1 : (is_hollow ? 0.7 : 0.45)));
    next = (next + 1) mod array_length(order);
}

// For an arrow, the boomerang and the hookshot, in the step in which they have met a wall and before they turn back. True if it is hollow. Then it answers here,
// and `own`, which one hears at every other wall, is softer
function NovaKnock_Hits(own) {
    static found = ds_list_create();
    var facing = 0;
    ds_list_clear(found);
    var count = collision_rectangle_list(x - 4, y_base - 4, x + 4, y_base + 4, oDoor, false, true, found, false);
    for (var i = 0; i < count && facing == 0; i++) {
        var door = found[| i];
        if (door.FloorLevel != FloorLevel || door.Status != DoorStatus.Secret_Closed || door.SecretType == SecretDoor.Illusion) continue;
        switch (door.Location) {
            case "Top": if (vy < 0) facing = UP; break;
            case "Bottom": if (vy > 0) facing = DOWN; break;
            case "Left": if (vx < 0) facing = LEFT; break;
            case "Right": if (vx > 0) facing = RIGHT; break;
        }
    }
    if (facing == 0 && vy < 0 && global.Level.Index == DungeonLevel.Start) {
        var crack = collision_rectangle(x - 4, y_base - 4, x + 4, y_base + 4, oCastleWallDoor, false, true);
        if (crack != noone && crack.Closed) facing = UP;
    }
    if (facing == 0) return false;
    NovaKnock_Sound(true, 1.6);
    audio_play_sound(own, 1, false, 0.25);
    // As if he stood there with his sword
    instance_create_layer(floor(x), floor(y_base), "ObjsHigher_" + GetFloorLevelString(FloorLevel), oNovaKnock,
        {FloorLevel: FloorLevel, y_base: y_base + (facing == UP ? 17 : (facing == DOWN ? -13 : 5)), Hollow: true, Facing: facing, Struck: false});
    return true;
}

// For the Draw event of oNovaKnock, which is the place where the blade has met the wall. Only the flat view shows this, in the HD-2D view the program lets
// sparks fly and dust trickle (engine/view/effects_sword.cpp)
function NovaKnock_Draw() {
    static away = [0, 270, 90, 0, 180];  // from the wall, for whoever faces UP, DOWN, LEFT or RIGHT
    static grains = [[-3, 0], [2, 1], [0, 4], [-1, 7], [3, 9], [-4, 11], [1, 14]];  // how far beside the place, and after how many steps it comes loose
    static light = make_color_rgb(232, 232, 232), dark = make_color_rgb(160, 160, 160), spark = make_color_rgb(248, 200, 32);  // of a broken pot, and of oWallHit
    if (Hollow) {
        for (var i = 0; i < array_length(grains); i++) {
            var since = Age - grains[i][1], beside = grains[i][0];
            if (since < 0 || since > 20) continue;
            var fallen = floor(since * 0.2 + since * since * 0.02), px = x + beside, py = y + fallen;
            // The lower wall leans the other way, and at the sides it falls into the room
            if (Facing == DOWN) py = y - min(fallen, 4);
            else if (Facing != UP) { px = x + (Facing == LEFT ? 1 : -1) * floor(since / 5); py += beside; }
            draw_sprite_ext(sPixel, 0, px, py, i mod 3 == 0 ? 2 : 1, 1, 0, i mod 2 == 0 ? light : dark, 1);
        }
        return;
    }
    if (Age < 3) {
        draw_sprite(sWallHit, 0, x, y);
        return;
    }
    for (var i = -1; i <= 1; i++) {
        var way = away[Facing] + i * 70 + 10, far = (Age - 1) * 1.3;
        var px = round(x + lengthdir_x(far, way)), py = round(y + lengthdir_y(far, way));
        if (Age < 6) draw_sprite(sWallHit, 0, px, py);
        else draw_sprite_ext(sPixel, 0, px, py, 1, 1, 0, spark, 1);
    }
}
