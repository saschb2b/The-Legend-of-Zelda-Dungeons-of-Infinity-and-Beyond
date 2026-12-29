// What one hears in the hall of the arcade besides the author's recording of one, which hums everywhere: the tune of the stage, and near a
// machine what it does. All of it is made of the game's own sounds, and nothing here throws the dice.

#macro NovaArcadeRest -1
#macro NovaArcadeCluck -2

// Whether somebody could listen: not while he talks, plays or looks into his bag
function NovaArcade_IsQuiet() {
    if (!instance_exists(oLink)) return true;
    var state = oLink.State;
    return state == LinkState.Dialogue || state == LinkState.VideoGame || state == LinkState.Inventory || state == LinkState.Dead;
}

// How loud something is that is so many pixels away, if one hears it over `far` of them
function NovaArcade_Loudness(x, y, far) { return power(clamp(1 - point_distance(oLink.x, oLink.y, x, y) / far, 0, 1), 1.6); }

function NovaArcade_Hear(sound, gain, pitch) {
    if (gain >= 0.01) audio_play_sound(sound, 1, false, gain, 0, pitch);
}

// "Cucco Hop": eight bars of eighths. The numbers are half tones over the lowest one
function NovaArcade_Tune() {
    static tune = [
        0, -1, 0, 4, 7, -1, 4, -1,    9, -1, 7, -1, 4, -1, 2, -1,    0, -1, 0, 4, 7, -1, 9, -1,    12, -1, 7, -1, -2, -1, -2, -1,
        5, -1, 5, 9, 12, -1, 9, -1,   7, -1, 4, -1, 2, -1, 4, -1,    5, -1, 4, 2, 0, -1, 2, -1,    0, -1, -1, -1, -2, -1, -2, -2,
    ];
    return tune;
}

// Called every step with the clock of the hall and the place of the stage
function NovaArcade_PlayTune(time, x, y) {
    if (time mod NovaArcadeEighth != 0 || NovaArcade_IsQuiet()) return;
    var loud = NovaArcade_Loudness(x, y, 190);
    if (!instance_exists(oNovaDance)) loud *= NovaPlay_SongIs(oNovaIce);
    if (loud < 0.02) return;
    var tune = NovaArcade_Tune();
    var step = time div NovaArcadeEighth;
    var note = tune[step mod array_length(tune)];
    if (step mod 4 == 0) NovaArcade_Hear(Sound_BombDrop, 0.42 * loud, 0.8);
    if (step mod 4 == 2) NovaArcade_Hear(Sound_Chess_Move, 0.34 * loud, 1.25);
    if (step mod 2 == 1) NovaArcade_Hear(Sound_Text, 0.10 * loud, 1.9);
    if (note == NovaArcadeCluck) NovaArcade_Hear(Sound_Chicken, 0.36 * loud, 1.15);
    else if (note != NovaArcadeRest) NovaArcade_Hear(Sound_Poker_Blip, 0.26 * loud, power(2, (note - 5) / 12));
}

// What the machines do when nobody listens: each plays its few notes and rests, no two of them equally long, so that it never sounds like a
// tune. Theirs are Kind.plays, and the author's have some of the sounds of games. Next to one that is as loud as the quiet places of the music
function NovaArcade_Murmur(time) {
    if (time mod 11 != 0 || NovaArcade_IsQuiet()) return;
    var turn = time div 11;
    with (oNovaArcade) {
        if (object_index == oNovaArcade) NovaArcade_PlayNote(Kind.plays, turn + Own * 5, 16 + (Own * 7) mod 13, 3.2, 200);  // the others are guests
    }
    static games = [
        [[Pitfall_Sound_Jump, 0.16, 1.2], [Sound_Poker_Blip, 0.13, 1.5], [Pitfall_Sound_Jump, 0.16, 1.4]],
        [[sndZerberk_MiniArcade_Laser, 0.12, 0.9], [sndZerberk_MiniArcade_Laser, 0.12, 0.9], [sndZerberk_MiniArcade_Hit2, 0.12, 1.3]],
        [[Sound_Hookshot, 0.13, 1.6], [Sound_Poker_Blip, 0.13, 1.9], [Sound_Poker_Blip, 0.13, 2.2]],
        [[Sound_Poker_Blip, 0.14, 1.5], [Sound_Poker_Blip, 0.14, 1.9], [Sound_Poker_Blip, 0.14, 1.2], [Sound_Poker_Blip, 0.14, 1.5]],
        [[sndZerberk_MiniArcade_Hit2, 0.12, 1.3], [sndZerberk_MiniArcade_Laser, 0.12, 1.1], [sndZerberk_MiniArcade_Hit2, 0.12, 1.0]],
    ];
    with (oArcade_Fake) {
        var own = (x div 8) * 5 + (y div 8);
        NovaArcade_PlayNote(games[own mod array_length(games)], turn + own, 19 + own mod 11, 3.2, 180);
    }
}

// The note of one of them in this turn, if it has one: they come one after the other, and then nothing until so many turns are over. The next time
// they are a little higher or lower
function NovaArcade_PlayNote(plays, turn, long, gain, far) {
    static heights = [1, 1.12, 0.94, 1.26, 0.84];
    var at = turn mod long;
    if (at >= array_length(plays)) return;
    var note = plays[at];
    NovaArcade_Hear(note[0], gain * NovaPlay_SongIs() * note[1] * NovaArcade_Loudness(x, y, far), note[2] * heights[(turn div long) mod 5]);
}
