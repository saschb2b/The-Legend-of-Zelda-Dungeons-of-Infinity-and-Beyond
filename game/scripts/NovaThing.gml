// Over the HD-2D picture the word for what the action button would do stands at the thing that it is about, right over that, so that nobody has to look for it.
// Interact(true) says which thing it is (NovaThing_Found), so word and thing always belong together. The word goes at the one and comes at the next. It never slides from
// here to there, and the hero never stands between it and its thing. Functions of oRender.

#macro NovaThingApart 3.5 // pixels of the game between a thing and its word
#macro NovaThingComes 14  // steps, as calm as a breath
#macro NovaThingGoes 8
#macro NovaThingLeaves 6  // from one thing to the next: at the one
#macro NovaThingArrives 8 // and at the other

// Of oLink, as an answer of Interact(true)
function NovaThing_Found(thing, word) {
    oRender.NovaContext.found = thing;
    return word;
}

function NovaThing_NewSign() { return {thing: noone, stand: undefined, hops: false, spot: NovaThing_NewSpot()}; }

// In every step. `word` is what the button would do now, "" for nothing
function NovaThing_Follow(motion, word, steps) {
    var sign = motion.sign;
    if (motion.visibility <= 0 && word != "") {
        motion.shown_label = word;
        sign.thing = motion.found;
        sign.spot = NovaThing_NewSpot();
    }
    motion.there = word != "" && word == motion.shown_label && motion.found == sign.thing;
    if (motion.there) {
        sign.stand = NovaThing_Stand(sign.thing);
        motion.visibility = min(1, motion.visibility + steps / (sign.hops ? NovaThingArrives : NovaThingComes));
        if (motion.visibility >= 1) sign.hops = false;
    } else {
        // It goes where it was, though the thing may be in his hands by now
        sign.hops = word != "";
        motion.visibility = max(0, motion.visibility - steps / (sign.hops ? NovaThingLeaves : NovaThingGoes));
        if (motion.visibility <= 0 && word == "") motion.shown_label = "";
    }
    motion.label = word == "" ? motion.shown_label : word;
    motion.alpha = NovaUI_Ease(motion.visibility);
}

// ---- Where one sees a thing

// How it stands in the room: the middle and the foot of its picture, how wide and high that is, and from where he looks at it. What he carries, or what lies under his feet,
// has him as its lower part
function NovaThing_Stand(thing) {
    if (NovaParty_IsOn() && NovaParty_PlaceOf(thing) >= 0) return NovaPartyFriends_BelowWord(thing);
    var picture = thing.sprite_index, part = sprite_get_uvs(picture, 0), wide = sprite_get_width(picture) * part[6], high = sprite_get_height(picture) * part[7];
    var left = part[4] - sprite_get_xoffset(picture), x = thing.x + (thing.image_xscale < 0 ? -left - wide : left) + wide / 2, top = part[5] - sprite_get_yoffset(picture);
    var carried = thing == oLink.ItemHolding, at_feet = instance_exists(oInventoryFull) && oInventoryFull.ItemInst == thing, foot = thing.y + top + high;
    if (thing.object_index == oNovaArcade && picture == sNovaArcade_Stage) {
        x = thing.x - 0.5;
        foot = thing.y + 38;
        wide = 78;
        high = 36;
    }
    if (thing.object_index == oSimonFrogs) { // several of them are one thing
        wide = 18;
        x = thing.x + (floor((oLink.x - thing.x) / 18) + 0.5) * 18;
    }
    if (thing.object_index == oSign && thing.Hidden) { // the text on something larger: a grave, a machine, the stone of the weathercock
        wide = 32;
        high = 32;
    }
    if (carried) { // it goes up and down while he walks, and the word does not
        foot = oLink.y + 2;
        high = 20 - top;
    } else if (at_feet) {
        x = oLink.x;
        foot = oLink.y + 2;
        high = 26;
    }
    var ware = variable_instance_exists(thing, "ShopItem") && thing.ShopItem;
    return {x: x, foot: foot, wide: wide, high: high, looks: NovaThird_Seen(oLink.Facing), carried: carried, at_feet: at_feet, ware: ware};
}

// [x, y, width, height] of that in the units of the layer. What stands upright has the size in the picture that it has in the flat one, times how near it is
function NovaThing_Box(stand, across, down) {
    var at = NovaHD_Point(stand.x, stand.foot), wide = stand.wide * at[2], high = stand.high * at[2];
    return [(at[0] - wide / 2) * across, (at[1] - high) * down, wide * across, high * down];
}

// ---- Where a word of this size stands at it

// The best place first: over the thing, or under it if he looks down on it. Then the other one of the two, and then its side, away from him
function NovaThing_Places(stand, size, layout, scale) {
    var across = layout.world_x / scale, down = layout.world_y / scale, box = NovaThing_Box(stand, across, down), wide = size[0], high = size[1];
    var x = box[0] + (box[2] - wide) / 2, beside = box[1] + (box[3] - high) / 2;
    // A long word goes so far aside that it does not lie on his face
    if (stand.looks == LEFT || stand.looks == RIGHT) {
        var hero = NovaThing_Hero(across, down);
        if (!stand.carried && !stand.at_feet) x = stand.looks == RIGHT ? max(x, hero[0] + hero[2]) : min(x, hero[0] - wide);
    }
    var over = [x, box[1] - NovaThingApart * down - high, wide, high], under = [x, box[1] + box[3] + NovaThingApart * down, wide, high];
    var right = [box[0] + box[2] + NovaThingApart * across, beside, wide, high], left = [box[0] - NovaThingApart * across - wide, beside, wide, high];
    // With several friends a Lift can occupy one place and another Lift the other. The Throw still belongs below the carrier.
    if (stand.carried && (stand[$ "friends"] ?? false)) return [under, over, [right[0], under[1], wide, high], [left[0], under[1], wide, high]];
    if (stand.carried) return [under, over]; // over a pot above his head it would go away at every door that he passes
    if (stand.at_feet) return [under, over, right, left];
    if (stand[$ "ware"] ?? false) {
        // A whole row of goods can leave only the place above free. Even there the words must stop short of the merchant.
        with (oShopKeeper) {
            var body = NovaThing_Body(across, down);
            if (NovaUI_Apart(over, body) >= 0) continue;
            // The button leads the words. Keep it next to the middle ware. As on a page, a long name fits the space up to the edge.
            var before = box[0] + box[2] / 2 < body[0] + body[2] / 2 - 2 * across;
            var edge = before ? body[0] - 2 * across : body[0] + body[2] + 2 * across;
            over[2] = min(wide, max(1, (before ? edge : layout.world_width / scale - edge) - 4));
            over[0] = before ? edge - over[2] : edge;
        }
        return [over, [over[0], box[1] - high, over[2], high], under, right, left];
    }
    switch (stand.looks) {
        case DOWN: return [under, over, right, left];
        case LEFT: return [over, under, left, over];
        case RIGHT: return [over, under, right, over];
    }
    return [over, under, right, left];
}

function NovaThing_NewSpot() { return {place: -1, next: -1, look: 0, waits: 0, motion: NovaUI_NewMotion()}; }

// Which of its places a word has, in `spot.place`. What only goes by behind it moves nothing. Answers how much of it is there now.
// If none is free it has the first, unless it must fit. `boxes` are more that it keeps away from
function NovaThing_FollowSpot(spot, places, layout, scale, thing = noone, boxes = [], must_fit = false) {
    // A third friend can leave while the word is still going. And when his Lift takes the place of a Throw, move the Throw at once.
    if (max(spot.place, spot.next) >= array_length(places)) spot.place = -1;
    if (spot.place >= 0 && beyond_party_size() > 2 && NovaParty_PlaceOf(thing) >= 0 && thing.NovaDoes == NovaPartyDoes.Rides
        && NovaUI_Room(places[spot.place], boxes) < -0.5) spot.place = -1;
    var look = spot.place < 0 || --spot.look <= 0;
    if (must_fit || look) {
        if (look) spot.look = 6;
        var taken = array_concat(NovaThing_Taken(layout, scale, thing), boxes), wide = layout.world_width / scale, high = layout.world_height / scale, best = 0;
        while (best < array_length(places) && !NovaThing_IsFree(places[best], taken, wide, high)) best++;
        // The light and its word travel together. While he walks, neither may cross a price even for the steps of a fade.
        if (must_fit && best == array_length(places)) {
            spot.place = -1;
            return 0;
        }
        if (best == array_length(places)) best = 0;
        if (spot.place < 0 || (must_fit && !NovaThing_IsFree(places[spot.place], taken, wide, high))) {
            spot.place = best;
            spot.next = best;
            spot.motion.part = 1;
            spot.waits = 0;
        } else if (best == spot.next) spot.waits = 0;
        else if (look && ++spot.waits > (NovaThing_IsFree(places[spot.next], taken, wide, high) ? 10 : 1)) {
            // Away as soon as something is there, and back to the better place when that has been free for a second
            spot.next = best;
            spot.waits = 0;
        }
    }
    var stays = spot.next == spot.place, there = NovaUI_Move(spot.motion, stays, stays ? NovaThingArrives : NovaThingLeaves);
    if (there <= 0) spot.place = spot.next;
    return there;
}

function NovaThing_IsFree(place, taken, wide, high) {
    return NovaUI_Room(place, taken) > -0.5 && min(place[0], wide - place[0] - place[2], place[1], high - place[1] - place[3]) >= 4;
}

// What a word must not cover: ways out, hearts and counters, the name of the place, the hero, others and their faces, enemies and flames. Of other things that he could mean only
// the middle, as in a row of pots a word is wider than its own
function NovaThing_Taken(layout, scale, thing = noone) {
    static bodies = [oNPC, oShopKeeper, oPrisoner];
    static things = [oSign, oItem_Treasure, oTreasureLarge];
    static fires = [oTorch, oMineFire, oSaveTentFire, oFireTower, oFireIceTower];
    var across = layout.world_x / scale, down = layout.world_y / scale;
    var taken = array_concat(NovaWays_Here(across, down), NovaStatus_InRoom(Status.places, layout, scale), [NovaThing_Hero(across, down)]);
    if (oHUD.ShowLevelName && oHUD.ShowLevelName_Alpha > -0.9 && PlaceAbove != undefined) array_push(taken, [58 * across, (PlaceAbove ? 50 : 153) * down, 140 * across, 34 * down]);
    for (var i = 0; i < array_length(bodies); i++) with (bodies[i]) if (id != thing && NovaThing_IsNear()) array_push(taken, NovaThing_Body(across, down));
    with (oEnemy) if (id != thing && CanHurtLink && NovaThing_IsNear()) array_push(taken, NovaThing_Body(across, down));
    for (var i = 0; i < array_length(fires); i++) with (fires[i]) if (id != thing && NovaThing_IsNear()) array_push(taken, NovaThing_Body(across, down));
    with (oPickupObj) if (id != thing && id != oLink.ItemHolding && !Hidden && NovaThing_IsNear()) array_push(taken, NovaThing_Middle(NovaThing_Box(NovaThing_Stand(id), across, down)));
    for (var i = 0; i < array_length(things); i++) with (things[i]) if (id != thing && NovaThing_IsNear()) array_push(taken, NovaThing_Middle(NovaThing_Box(NovaThing_Stand(id), across, down)));
    if (global.Level.Index == DungeonLevel.Village) with (oSign) if (Hidden) { // the bird above the stone of the weathercock
        var stone = NovaThing_Box(NovaThing_Stand(id), across, down);
        array_push(taken, [stone[0], stone[1] - 34 * down, stone[2], 34 * down]);
    }
    with (oItem) if (id != thing && ShowPrice && Price > 1 && RoomIndex == global.CurrentRoomIndex) array_push(taken, NovaThing_Middle(NovaPrices_Box(id, across, down)));
    return taken;
}

// A helmet or a flame is higher than the box that the display has for everybody
function NovaThing_Body(across, down) {
    var box = NovaStatus_Body(across, down);
    return [box[0], box[1] - 8 * down, box[2], box[3] + 8 * down];
}

function NovaThing_Middle(box) { return [box[0] + box[2] * 0.35, box[1] + box[3] * 0.35, box[2] * 0.3, box[3] * 0.3]; }

function NovaThing_IsNear() { return point_distance(x, y, oLink.x, oLink.y) < 80; }

function NovaThing_Hero(across, down) { with (oLink) return NovaStatus_Body(across, down); }

// Reserve the whole invitation, including the light below its word. Beside either shoulder first, then below his feet or above his head.
function NovaThing_Join(layout, scale, size, x, y) {
    var wide = size[0], high = size[1] + 24, across = layout.world_x / scale, down = layout.world_y / scale;
    var right = x + max(27 - wide / 2, 12 * across), left = 2 * x - right - wide;
    var above = y - 7 - high, below = y + 5 * down, middle = clamp(x - wide / 2, 4, layout.world_width / scale - wide - 4);
    var places = [[right, above, wide, high], [left, above, wide, high], [middle, below, wide, high],
        [right, below, wide, high], [left, below, wide, high], [middle, y - 28 * down - high, wide, high],
        [right, y - high / 2, wide, high], [left, y - high / 2, wide, high]];
    var boxes = NovaPrices_Boxes(across, down);
    if (NovaHD_On()) {
        boxes = array_concat(boxes, Prices.tags);
        if (PromptBox != undefined) array_push(boxes, PromptBox);
    } else {
        // The flat picture has its hearts at the top and the action and Status along the bottom.
        array_push(boxes, [0, 0, layout.world_width / scale, 44 * layout.scale / scale],
            [0, (layout.footer_y - layout.world_top - 11 * layout.scale) / scale, layout.world_width / scale, 26 * layout.scale / scale]);
    }
    var light = global.NovaInvitation;
    var there = NovaThing_FollowSpot(light.spot, places, layout, scale, noone, boxes, true);
    light.box = there > 0 ? places[light.spot.place] : undefined;
    return there;
}
