// The stage "CUCCO HOP", its floor of glass plates, and who dances there. The screen, the plates, her steps and the tune (NovaArcadeSound.gml)
// follow one clock: the Timer of the hall's floor.
//
// The other half of the plates is free. They light up under whoever steps on them, and show him her steps. When somebody plays, NovaDance takes over.
//
// The HD-2D view plays the same steps on the screen in a finer picture: kSteps and kBeat in engine/view/arcade_plays.cpp are those below.

#macro NovaArcadeEighth 12  // frames. So a beat has 24 of them: 150 in a minute
#macro NovaArcadeHerPad 236  // the middle of her nine plates, and of those that are free
#macro NovaArcadeHisPad 275
#macro NovaArcadePadsFoot 383  // where somebody stands who is on the middle one
#macro NovaArcadePlate 12  // from one to the next

// The plate of every beat, by rows: 4 is the middle one
function NovaArcade_Steps() {
    static steps = [3, 5, 3, 5,  1, 7, 1, 4,  3, 0, 1, 2,  5, 8, 7, 4,  3, 3, 5, 5,  1, 1, 7, 7,  0, 2, 8, 6,  3, 5, 4, 4];
    return steps;
}

function NovaArcade_PlateOfBeat(beat) {
    var steps = NovaArcade_Steps();
    return steps[beat mod array_length(steps)];
}

// The number of the plate below a place that is so far from the middle of a pad, or -1
function NovaArcade_PlateUnder(across, down) {
    var column = floor(across / NovaArcadePlate + 1.5), row = floor(down / NovaArcadePlate + 1.5);
    return column >= 0 && column < 3 && row >= 0 && row < 3 ? row * 3 + column : -1;
}

// One step of who dances. If the hero comes onto her plates she waits in the middle and looks at him
function NovaArcade_Dance() {
    var middle_x = Left + NovaArcadeHerPad, middle_y = Top + NovaArcadePadsFoot;
    if (instance_exists(oNovaDance) && array_length(oNovaDance.Players)) {
        var pad = oNovaDance.Partner;
        if (pad < 0) {
            x += clamp(Left + 211 - x, -3, 3);
            y += clamp(Top + 397 - y, -2, 2);
            Body.x = x - 7;
            Body.y = y - 9;
            Hop = 0;
            sprite_index = Poses[3];
            Claps = (Floor.Timer div 6) mod 2;
            return;
        }
        Claps = -1;
        middle_x = Left + NovaDance_X(pad);
        Body.x = middle_x - 7;
        Body.y = middle_y - 9;
    } else {
        Claps = -1;
        Body.x = middle_x - 7;
        Body.y = middle_y - 9;
    }
    if (!instance_exists(oNovaDance) && instance_exists(oLink) && abs(oLink.x - middle_x) < 26 && abs(oLink.y - middle_y) < 26) {
        x += clamp(middle_x - x, -2, 2);
        y += clamp(middle_y - y, -2, 2);
        Hop = 0;
        sprite_index = Poses[abs(oLink.y - y) > abs(oLink.x - x) ? (oLink.y > y ? 1 : 0) : (oLink.x < x ? 2 : 3)];
        return;
    }
    var long = 2 * NovaArcadeEighth;
    var beat = Floor.Timer div long;
    var part = min((Floor.Timer mod long) / 8, 1);
    var from = NovaArcade_PlateOfBeat(beat + 31), to = NovaArcade_PlateOfBeat(beat);
    if (instance_exists(oNovaDance) && array_length(oNovaDance.Players)) with (oNovaDance) {
        from = NovaDance_Plate(max(0, beat - 1), Partner);
        to = NovaDance_Plate(beat, Partner);
    }
    x = middle_x + NovaArcadePlate * (lerp(from mod 3, to mod 3, part) - 1);
    y = middle_y + NovaArcadePlate * (lerp(from div 3, to div 3, part) - 1);
    Hop = 4 * sin(part * pi);
    // She looks where she goes, and to the front when she is back in the middle
    sprite_index = Poses[to mod 3 == 0 ? 2 : to mod 3 == 2 ? 3 : to == 1 ? 0 : 1];
    image_index = (Floor.Timer div NovaArcadeEighth) mod max(1, image_number);
}

function NovaArcade_PlateNote(plate, above) {
    static notes = [0, 2, 4, 7, 9, 12, 14, 16, 19];
    NovaArcade_Hear(Sound_Poker_Blip, 0.30, power(2, (notes[plate] + above - 5) / 12));
}

// Called every step: which of the free plates the hero stands on, and the note that a new one plays
function NovaArcade_FeelPlates() {
    if (instance_exists(oNovaDance)) return;
    var under = -1;
    if (instance_exists(oLink)) under = NovaArcade_PlateUnder(oLink.x - x - NovaArcadeHisPad, oLink.y - y - NovaArcadePadsFoot);
    if (under != Under && under != -1) NovaArcade_PlateNote(under, 0);
    Under = under;
}

// Hers is bright on the beat and pales until the next one, the same one waits for him, and his own is lit as long as he stands there
function NovaArcade_DrawPlates() {
    if (instance_exists(oNovaDance) && array_length(oNovaDance.Players)) {
        with (oNovaDance) NovaDance_DrawPlates();
        return;
    }
    static looks = [0, 1, 0, 1, 2, 1, 0, 1, 0];
    var long = 2 * NovaArcadeEighth;
    var plate = NovaArcade_PlateOfBeat(Timer div long);
    var fresh = 1 - (Timer mod long) / long;
    var top = y + NovaArcadePadsFoot - 3;
    var across = NovaArcadePlate * (plate mod 3 - 1), down = NovaArcadePlate * (plate div 3 - 1);
    draw_sprite_ext(sNovaArcade_Plate, looks[plate], x + NovaArcadeHerPad + across, top + down, 1, 1, 0, c_white, 0.45 + 0.55 * fresh);
    if (Under != plate) draw_sprite_ext(sNovaArcade_Plate, looks[plate], x + NovaArcadeHisPad + across, top + down, 1, 1, 0, c_white, 0.10 + 0.30 * fresh);
    if (Under != -1) draw_sprite(sNovaArcade_Plate, looks[Under], x + NovaArcadeHisPad + NovaArcadePlate * (Under mod 3 - 1), top + NovaArcadePlate * (Under div 3 - 1));
}

// The cucco on the screen of the stage hops as the girl has to, on a plate of glass
function NovaArcade_DrawDancer() {
    var long = 2 * NovaArcadeEighth;
    var beat = Timer div long;
    var part = min((Timer mod long) / 16, 1);
    var from = NovaArcade_PlateOfBeat(beat + 31) mod 3, to = NovaArcade_PlateOfBeat(beat) mod 3;
    if (instance_exists(oNovaDance) && array_length(oNovaDance.Players)) {
        NovaDance_FlatChart(oNovaDance, Timer mod long);
        if (beat div 32 - oNovaDance.First == 2) {
            if (beat mod 32 == 18) to = 0;
            if (beat mod 32 == 19) {
                from = 0;
                to = 0;
                part = 1;
            }
        }
    }
    draw_sprite_ext(sEnemy_Chicken, part < 1, x + 4 * (lerp(from, to, part) - 1), y - 19 - 5 * sin(part * pi), to == 0 ? -1 : 1, 1, 0, c_white, 1);
}
