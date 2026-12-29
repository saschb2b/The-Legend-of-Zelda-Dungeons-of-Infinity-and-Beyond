// What the eye behind Link has to show (NovaThird.gml): how far down it looks and from how far away as long as nobody turns it, and who comes at him from where it
// does not look. Only what one sees counts here. A room in which the eye does something else than in the next one would tell that something hides there, and so
// would a mark or a sound from its place.

// Whether one sees the enemy that asks. Some of them lie in the ground or stand there like a statue until he comes, and in a dark room one only sees what a light
// reaches.
function NovaThird_Shows() {
    static still = [oEnemy_Armos, oEnemy_Eyegore, oEnemy_Kyameron_Emitter];
    if (State == EnemyState.Idle && (Enemy_CanBeHidden(object_index) || array_contains(still, object_index))) return false;
    return NovaThird_IsLit(x, y_base);
}

function NovaThird_IsLit(_x, _y) {
    static least = 0.25;
    return NovaHD_Shown(_x, _y) > least;
}

// --- How it looks at him --------------------------------------------------------------------------------------------------------------------------------

// How far down the eye looks and how far away it is where nobody has turned it. Under the open sky one wants to see that, and in a room more of its floor. In a
// fight it goes back and up, and before a great boss most of all. Somebody who talks is seen over his shoulder, and what he holds up from low before him.
function NovaThird_Usual(_eye) {
    static most = 56, furthest = 150, over = 52, over_away = 128;
    var open = NovaThird_IsOpen(), down = open ? 7 : 12, away = open ? 78 : 88;
    if (NovaThird_Speaker() != noone) return {down: 9, away: 62};
    if (oLink.State == LinkState.HoldingItem) return {down: 6, away: 66};
    NovaThird_CountFoes(_eye);
    if (_eye.lanmola) {
        // Leave room for a high arc across the sand. Widen with his distance from the middle, independent of which way he turns.
        var radius = point_distance(oLink.x, oLink.y, global.CurrentRoomX + global.CurrentRoomW / 2, global.CurrentRoomY + global.CurrentRoomH / 2);
        var across = clamp((radius - 32) / 55, 0, 1);
        return {down: lerp(35, over, across), away: lerp(126, 166, across)};
    }
    if (_eye.foes > 0) {
        var boss = global.CurrentRoomIndex == global.Level.RoomIndex_Boss, much = min(_eye.foes, 4) / 4;
        down = boss ? 22 : down + lerp(3, 13, much);
        away = boss ? 112 : away + lerp(4, 18, much);
        // Up to where today's view has it, and no higher
        _eye.wide = max(NovaThird_RoomFor(_eye, down, away, most, furthest), _eye.wide - 0.005);
        down = lerp(down, most, _eye.wide);
        away = lerp(away, furthest, _eye.wide);
    } else _eye.wide = 0;
    return NovaThird_AsksForOverview(_eye) ? {down: max(down, over), away: max(away, over_away)} : {down: down, away: away};
}

// How many fight with him, and from three of them on where those are that are near enough to hit him soon: how far to the right of him and how far ahead, as the
// eye sees it. When one falls it takes a moment until that counts.
function NovaThird_CountFoes(_eye) {
    static near = 130, soon = 80, many = 3, stays = 90;
    var foes = 0, around = [], at_x = oLink.x, at_y = oLink.y, level = oLink.FloorLevel, sine = dsin(_eye.turn), cosine = dcos(_eye.turn);
    with (oEnemy) {
        var across = x - at_x, down = y_base - at_y, far = point_distance(0, 0, across, down);
        if (far >= near || !NovaThird_CanHold()) continue;
        foes++;
        if (far < soon && FloorLevel == level) array_push(around, {beside: across * cosine + down * sine, ahead: across * sine - down * cosine});
    }
    if (foes >= _eye.foes || _eye.fights <= 0) _eye.foes = foes;
    _eye.fights = foes > 0 ? stays : max(_eye.fights - 1, 0);
    _eye.near_foes = array_length(around) >= many ? around : [];
}

// How far the eye has to go from one place (down, away) to another, from 0 to 1, until all of these are in its picture. It looks at a point over his head, and sees
// so much of what is a pixel before it: `half` of that above the middle of the picture, and as much below.
function NovaThird_RoomFor(_eye, _down, _away, _most, _furthest) {
    static steps = 8, half = 0.4986, edge = 0.9, over = 20;
    var foes = _eye.near_foes, count = array_length(foes), wide = display_get_gui_width() / max(display_get_gui_height(), 1);
    if (count == 0) return 0;
    for (var step = 0; step < steps; step++) {
        var much = step / steps, down = lerp(_down, _most, much), away = lerp(_away, _furthest, much), sine = dsin(down), cosine = dcos(down), fits = 0;
        while (fits < count) {
            var one = foes[fits], reaches = (one.ahead * cosine + away + over * sine) * half * edge;
            if (reaches <= 0 || abs(one.beside) > reaches * wide || abs(one.ahead * sine - over * cosine) > reaches) break;
            fits++;
        }
        if (fits == count) return much;
    }
    return 1;
}

// About a second for each of these, without a jolt at its beginning or its end. None begins as long as a thumb is on the stick, nor before he has walked three
// steps after that, and one that is on its way comes to rest. What the thumb has chosen stays on top of it.
function NovaThird_Breathe(_eye, _by_hand, _at_once = false) {
    static pull = 0.065, walks = 26;
    var usual = NovaThird_Usual(_eye);
    if (_at_once) {
        _eye.usual = usual.down;
        _eye.far = usual.away;
        _eye.tilts = 0;
        _eye.leaves = 0;
    }
    if (_by_hand) _eye.wants = {down: _eye.usual + _eye.tilts / pull, away: _eye.far + _eye.leaves / pull};
    else if (_at_once || _eye.free >= walks) _eye.wants = usual;
    _eye.tilts += (_eye.wants.down - _eye.usual) * pull * pull - 2 * pull * _eye.tilts;
    _eye.leaves += (_eye.wants.away - _eye.far) * pull * pull - 2 * pull * _eye.leaves;
    _eye.usual += _eye.tilts;
    _eye.far += _eye.leaves;
}

// --- When it looks from above ---------------------------------------------------------------------------------------------------------------------------

// Whether there is something around him that one understands better from above: the edge of a hole, blocks to push, or several switches at once. It stays there for
// a moment, or it would go up and down with every step at the edge of all that.
function NovaThird_AsksForOverview(_eye) {
    static edge = 40, many = 4, stays = 50;
    if (NovaThird_IsOpen() || oLink.State == LinkState.Descending) _eye.asks = 0;
    else {
        NovaThird_Survey(_eye);
        if (_eye.hole < edge || _eye.blocks >= many || NovaThird_LeansOnBlock() || NovaThird_HasSwitches()) _eye.asks = stays;
        else _eye.asks = max(_eye.asks - 1, 0);
    }
    return _eye.asks > 0;
}

// Goes over the tiles around him, three rows in a step, and then knows how far away the nearest hole is and how many blocks are there. The one that opens something
// when it is pushed looks like all others, so they all count alike.
function NovaThird_Survey(_eye) {
    static reach = 9, rows = 3, tile = 8, block = 1, none = 1000;
    var left = global.CurrentRoomX, top = global.CurrentRoomY, right = left + global.CurrentRoomW, bottom = top + global.CurrentRoomH;
    repeat (rows) {
        if (_eye.row > reach) {
            _eye.hole = _eye.found_hole;
            _eye.blocks = _eye.found_blocks;
            _eye.found_hole = none;
            _eye.found_blocks = 0;
            _eye.row = -reach;
        }
        var at_y = oLink.y + _eye.row * tile;
        _eye.row++;
        if (at_y < top || at_y >= bottom) continue;
        for (var column = -reach; column <= reach; column++) {
            var at_x = oLink.x + column * tile, far = point_distance(at_x, at_y, oLink.x, oLink.y);
            if (at_x < left || at_x >= right) continue;
            var upper = tilemap_get_at_pixel(global.TMID_Walls_Upper, at_x, at_y), lower = tilemap_get_at_pixel(global.TMID_Walls_Lower, at_x, at_y);
            // Each has one such tile.
            if ((upper == block || lower == block) && NovaThird_IsLit(at_x, at_y)) _eye.found_blocks++;
            if (upper != 0 || lower != 0 || far >= _eye.found_hole) continue;
            if (tilemap_get_at_pixel(global.TMID_Floor_Upper, at_x, at_y) != 0 || tilemap_get_at_pixel(global.TMID_Floor_Lower, at_x, at_y) != 0) continue;
            if (NovaThird_IsLit(at_x, at_y)) _eye.found_hole = far;
        }
    }
}

function NovaThird_LeansOnBlock() {
    static before = 4, tiles = [1, 2, TilesetW + 1, TilesetW + 2];
    with (oLink) {
        if (!PushingWall) return false;
        var at_x = Facing == LEFT ? bbox_left - before : (Facing == RIGHT ? bbox_right + before : (bbox_left + bbox_right) / 2);
        var at_y = Facing == UP ? bbox_top - before : (Facing == DOWN ? bbox_bottom + before : (bbox_top + bbox_bottom) / 2);
        // While it moves it is no tile.
        if (position_meeting(at_x, at_y, oPushBlock)) return true;
        return array_contains(tiles, tilemap_get_at_pixel(FloorLevel == UPPER ? global.TMID_Walls_Upper : global.TMID_Walls_Lower, at_x, at_y));
    }
    return false;
}

// Whether he sees more than one switch in this room, and one of them is near. One under a pot is none yet, and so is one that has still to appear.
function NovaThird_HasSwitches() {
    static near = 64, kinds = [oFloorSwitch, oArrowSwitch, oCrystalSwitch, oMineCartDirSwitch];
    var count = 0, nearest = near, at_x = oLink.x, at_y = oLink.y, left = global.CurrentRoomX, top = global.CurrentRoomY;
    for (var i = 0; i < array_length(kinds); i++) {
        with (kinds[i]) {
            var middle_x = (bbox_left + bbox_right) / 2, middle_y = (bbox_top + bbox_bottom) / 2;
            if (middle_x < left || middle_y < top || middle_x >= left + global.CurrentRoomW || middle_y >= top + global.CurrentRoomH) continue;
            if (!visible || position_meeting(middle_x, middle_y, oPot) || !NovaThird_IsLit(middle_x, middle_y)) continue;
            count++;
            nearest = min(nearest, point_distance(middle_x, middle_y, at_x, at_y));
        }
    }
    return count > 1 && nearest < near;
}

// --- Where he stands before something solid ---------------------------------------------------------------------------------------------------------------

// The game lets his feet touch what lies south of them, and is drawn over him there. From the side one would see that go through him, so for this eye he is
// north of his place, half as far before it as he is wide (Things::stands_off). The walls of a room are the view's, which has a hollow one stand like all others.
function NovaThird_StandsOff(_eye) {
    static half = 7, beside = 8, quick = 1.25, found = ds_list_create();
    var most = 0;
    with (oLink) {
        if (State == LinkState.Falling || State == LinkState.FallingOverEdge || State == LinkState.Descending) break;
        ds_list_clear(found);
        var foot = bbox_bottom, count = collision_rectangle_list(bbox_left - beside, foot, bbox_right + beside, foot + half, oWall, false, true, found, false);
        for (var i = 0; i < count; i++) {
            var solid = found[| i];
            if (solid.GID >= TemplateObjGID.WallCornerBL && solid.GID <= TemplateObjGID.WallSideT) continue;
            if (!solid.BlockLink || solid.IsHiddenObj || solid.bbox_top < foot - 1 || !Collision_CheckFloorLevel(FloorLevel, solid)) continue;
            var aside = max(solid.bbox_left - bbox_right, bbox_left - solid.bbox_right, 0);
            most = max(most, (half - max(solid.bbox_top - foot, 0)) * clamp(1 - aside / beside, 0, 1));
        }
    }
    _eye.off += clamp(most - _eye.off, -quick, quick);
    global.NovaThirdOff = _eye.off;
}

// --- What comes from where it does not look -------------------------------------------------------------------------------------------------------------

// Who strikes at him from behind the eye or from beside its picture throws a shadow into that on this side, and what burns its light (NovaHD_Strikes, which
// knows what the picture shows). The nearer it is, the more. How quickly somebody has come nearer by himself in the last steps stays in `_eye`, because the
// enemies are the game's and the same for everybody who plays it.
function NovaThird_Warn(_eye) {
    static near = 72, flies = 130, close = 16, comes = 0.35, strikes = [EnemyState.Running, EnemyState.Jumping, EnemyState.Charging, EnemyState.Shooting];
    var at_x = oLink.x, at_y = oLink.y, level = oLink.FloorLevel, known = _eye.paces, paces = [];
    with (oEnemy) {
        var far = point_distance(x, y_base, at_x, at_y), pace = 0;
        if (far > near || !CanHurtLink || (FloorLevel != level && FloorLevel != UPPERLOWER) || RoomIndex != global.CurrentRoomIndex || !NovaThird_Shows()) continue;
        for (var i = 0; i < array_length(known); i++) {
            if (known[i].who == id) pace = known[i].pace;
        }
        pace = lerp(pace, point_distance(xprevious, yprevious + y_base - y, at_x, at_y) - far, 0.2);
        array_push(paces, {who: id, pace: pace});
        if (pace > comes || array_contains(strikes, State)) NovaHD_Strikes(id, x, y_base, clamp((near - far) / (near - close), 0, 1), false);
    }
    _eye.paces = paces;
    // This one stands where it is, sees far, and a moment after it has flashed its ray is there.
    with (oEnemy_Beamos) {
        if ((Flashing || Shooting) && RoomIndex == global.CurrentRoomIndex) NovaHD_Strikes(id, EyeX, EyeY, 1, true);
    }
    with (oProjectile) {
        var across = at_x - x, down = at_y - y, far = point_distance(0, 0, across, down), shines = LightIndex >= 0;
        if (!Enemy || far > flies || FloorLevel != level || across * vx + down * vy <= 0 || (!shines && !NovaThird_IsLit(x, y))) continue;
        NovaHD_Strikes(id, x, y, clamp((flies - far) / (flies - close), 0, 1), shines);
    }
}
