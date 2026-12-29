// The guests in the hall of the arcade (NovaArcadeHall.gml). Nobody lives twice: who stands in the village or plays at one of the author's
// machines is not here as well. So these have other hair, hats and clothes than the drawings that they share.

// The columns of the two palettes, one after the other (engine/tools/arcade_people.py)
enum NovaDress { Dancer, Rider, Traveller, Kid, Player, Boy, Lady, Farmer, Baker, Smith, Sister, Aunt, Sailor, Weaver, Cook, Maid, Cousin, Nephew, Reader, Mole, Racer, Flower, None }
#macro NovaArcadeVillagers 18  // of them are in the first palette

// What somebody does: stand there, dance on the plates, play and hop when it went well, walk to and fro, or watch the tower or the cucco
enum NovaAct { Stand, Dance, Play, Stroll, Watch }

// Clothes, what they do, the pictures that follow each other and how many frames each stays, the place and how high above the floor somebody sits.
// Who walks has pictures for up, down, left and right, and at the end the places between which that is. Who watches has what NovaFair_Watch wants to know there
function NovaArcade_Guests() {
    var players = global.Arcade_UsedPlayers;  // who is left of the author's
    var one = ds_list_size(players) > 0 ? players[| 0] : 2;
    var other = ds_list_size(players) > 1 ? players[| 1] : 9;
    var player = function(number) { return [asset_get_index("sArcadePlayer" + string(number))]; };
    var stand = NovaAct.Stand, play = NovaAct.Play, stroll = NovaAct.Stroll, watch = NovaAct.Watch;
    var dancer = [sVillager_Woman_Up, sVillager_Woman_Down, sVillager_Woman_Left, sVillager_Woman_Right];
    var sister = [sVillager_Woman_Up, sVillager_Woman_Down, sVillager_Woman_Left, sVillager_Woman_Right];
    var boy = [sVillager_TreasureBoy_Left, sVillager_TreasureBoy_Down, sVillager_TreasureBoy_Left, sVillager_TreasureBoy_Right];
    var cook = [sVillager_DesertMan_Up, sVillager_DesertMan_Down, sVillager_DesertMan_Left, sVillager_DesertMan_Right];
    return [
        [NovaDress.Dancer, NovaAct.Dance, dancer, 12, NovaArcadeHerPad, NovaArcadePadsFoot, 0],
        [NovaDress.Rider, stand, [sVillager_Cowboy_Up], 24, 230, 422, 0],
        [NovaDress.Traveller, stand, [sVillager_DesertMan_Left], 32, 316, 404, 0],
        [NovaDress.None, play, player(one), 13, 58, 110, 0],
        [NovaDress.Lady, play, [sVillager_Walking_0_Up], 15, 110, 110, 0],
        [NovaDress.None, play, player(other), 12, 136, 110, 0],
        [NovaDress.Reader, play, player(3), 14, 208, 107, 4],
        [NovaDress.Player, play, [sVillager_Gambler_Up], 20, 272, 107, 4],
        [NovaDress.Flower, play, player(11), 11, 304, 107, 4],
        [NovaDress.Mole, stand, player(5), 13, 356, 125, 0],
        [NovaDress.Racer, stand, player(8), 12, 424, 125, 0],
        [NovaDress.Weaver, stand, [sVillager_Woman_Down], 40, 136, 186, 0],
        [NovaDress.Aunt, stand, [sVillager_Walking_0_Right], 60, 106, 210, 0],
        [NovaDress.Baker, stand, [sVillager_Brad_Left], 60, 166, 210, 0],
        [NovaDress.Kid, stand, [sVillager_ArcadeKid1_Up], 30, 136, 230, 0],
        [NovaDress.Farmer, stand, [sVillager_PubMan1_Right], 60, 48, 167, 4],
        [NovaDress.Sailor, stand, [sVillager_Gambler_Left], 46, 92, 167, 4],
        [NovaDress.Smith, watch, [sVillager_Creep_Right, sVillager_Creep_Left], 60, 294, 226, 0, [0, 5, 1]],
        [NovaDress.Maid, watch, [sVillager_Woman_Left, sVillager_Woman_Right], 40, 217, 224, 0, [0, 12, 2]],
        [NovaDress.Cousin, watch, [sVillager_ArcadeKid1_Left, sVillager_ArcadeKid1_Right], 30, 424, 252, 0, [1, 0, 2]],
        [NovaDress.Nephew, watch, [sVillager_TreasureBoy_Down, sVillager_TreasureBoy_Right], 30, 435, 304, 0, [1, 30, 2]],
        [NovaDress.Sister, stroll, sister, 10, 136, 251, 0, [[136, 251], [392, 251]]],
        [NovaDress.Boy, stroll, boy, 7, 118, 252, 0, [[118, 252], [374, 252]]],
        [NovaDress.Cook, stroll, cook, 9, 340, 134, 0, [[340, 134], [176, 134]]],
    ];
}

function NovaArcade_Invite(_RoomIndex, floor) {
    var guests = NovaArcade_Guests();
    for (var i = 0; i < array_length(guests); i++) {
        var guest = guests[i];
        var body = noone;
        if (guest[6] == 0) body = WallObj_Create("Objs_Upper", Room.x + guest[4] - 7, Room.y + guest[5] - 9, 1.75, 1);
        instance_create_layer(Room.x + guest[4], Room.y + guest[5], "Objs_Upper", oNovaArcadePerson, {RoomIndex: _RoomIndex, Dress: guest[0], Act: guest[1], Poses: guest[2],
            Pace: guest[3], Lift: guest[6], Body: body, Way: array_length(guest) > 7 ? guest[7] : [], Left: Room.x, Top: Room.y, Floor: floor});
    }
}

// One step of somebody who walks between two places. He rests at both, and never walks into the hero: he looks at him and lets him pass
function NovaArcade_Stroll() {
    if (NovaIce_Guest()) return;
    var to = Way[Next];
    var far = Left + to[0] - x;
    var across = sign(far);
    var hero = instance_exists(oLink) ? oLink : noone;
    if (hero != noone && abs(hero.y - y) < 20 && (hero.x - x) * across > -8 && abs(hero.x - x) < 26) {
        Rest = max(Rest, 30);
        sprite_index = abs(hero.y - y) > abs(hero.x - x) ? Poses[hero.y > y ? 1 : 0] : Poses[hero.x < x ? 2 : 3];
    }
    if (Rest > 0) {
        Rest--;
        image_index = 0;
        return;
    }
    if (abs(far) < 1) {
        Next = 1 - Next;
        Rest = 90 + 45 * Next;
        sprite_index = Poses[1];
        return;
    }
    x += across * 0.5;
    sprite_index = Poses[across < 0 ? 2 : 3];
    image_index = (Timer div Pace) mod max(1, image_number);
    if (instance_exists(Body)) Body.x = x - 7;
}
