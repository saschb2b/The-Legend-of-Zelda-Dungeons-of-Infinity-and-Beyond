// The frog in the storm, as the HD-2D picture shows him: he dozes under his tree, opens one eye and then the other when somebody comes,
// follows him with his eyes, moves his mouth while he speaks, and looks after him before he falls asleep again.
//
// All of this is only drawn. What he says and when he croaks is the game's (oFrog, oNPC). His eyes are three pixels wide and three high.

#macro NovaFrog_Wakes 74     // so near somebody has to come
#macro NovaFrog_Dozes 104    // and so far he has to be before he closes his eyes

function NovaFrog_Draw() {
    if (!variable_instance_exists(id, "NovaFrog")) NovaFrog = {lids: [1, 1], awake: false, since: 0, blink: 90, blinks: 0, speaks: 0, spoken: -1, left: 0, down: 0};
    var frog = NovaFrog;
    var flash = instance_exists(oIntro) && !global.GlobalLighting && oLink.State != LinkState.Dead;
    var talks = instance_exists(oDialogueBox) && oDialogueBox.Script == DB_Script;
    var far = point_distance(x, y - 6, oLink.x, oLink.y);
    var awake = talks || far < (frog.awake ? NovaFrog_Dozes : NovaFrog_Wakes);
    frog.since = awake == frog.awake ? frog.since + 1 : 0;
    frog.awake = awake;

    // One eye opens later than the other, the nearer one first. Both close slowly. How long he waits until he blinks does not come from the
    // game's random numbers, because these belong to the game
    var first = oLink.x < x ? 0 : 1;
    if (frog.blink > 0) frog.blink--;
    else if (awake) {
        frog.blinks++;
        frog.blink = 110 + (frog.blinks * 67) % 150;
    }
    for (var i = 0; i < 2; i++) {
        var opens = awake && frog.since > (i == first ? 4 : 26) && frog.blink > 5;
        if (flash) opens = true;
        frog.lids[i] = clamp(frog.lids[i] + (opens ? -0.25 : (awake ? 0.34 : 0.03)), 0, 1);
    }

    // He moves his mouth for every line that comes, and closes it before the player goes on
    if (talks) {
        var lines = oDialogueBox.SurfaceH - oDialogueBox.SurfaceY + oDialogueBox.ScriptPos * 1000 + DialogueIndex * 10000;
        if (lines != frog.spoken) frog.speaks = min(frog.speaks + 26, 84);
        frog.spoken = lines;
    } else frog.speaks = min(frog.speaks, 0);
    frog.speaks = max(0, frog.speaks - 1);
    var picture = image_index;
    if (frog.speaks > 0) {
        var beat = frog.speaks div 5;
        picture = beat % 7 == 3 ? 1 : (beat % 3 == 0 || beat % 7 == 5 ? 0 : 2);
    } else if (talks || !awake) picture = talks ? 0 : image_index;
    draw_sprite_ext(sprite_index, picture, x, y, 1, 1, 0, image_blend, image_alpha);

    // Where he looks. In a lightning his eyes are wide open
    frog.left = lerp(frog.left, awake && !flash ? clamp((oLink.x - x) / 18, -1, 1) : 0, 0.18);
    frog.down = lerp(frog.down, awake && !flash && oLink.y < y - 8 ? -1 : 0, 0.18);
    var top = y - 14 + (picture == 0 ? 2 : 1);
    for (var i = 0; i < 2; i++) NovaFrog_DrawEye(x - 4 + i * 5, top, i, frog.lids[i], round(frog.left), round(frog.down));
}

// The two corners next to the nose stay as they are in his own picture: right of the first eye, left of the second one
function NovaFrog_DrawEye(left, top, white, lid, across, down) {
    NovaFrog_Fill(left + white, top, 2, 3, 0);
    NovaFrog_Fill(left, top + 1, 3, 1, 0);
    NovaFrog_Fill(left + 1 + across, top + 1 + down, 1, 1, 1);

    // The lid comes down in three steps
    var closed = round(lid * 3);
    if (closed >= 1) NovaFrog_Fill(left + white, top, 2, 1, closed == 3 ? 3 : 2);
    if (closed >= 2) NovaFrog_Fill(left, top + 1, 3, 1, 2);
    if (closed >= 3) NovaFrog_Fill(left, top + 2, 3, 1, 1);
}

// A rectangle of one of his own colours: 0 white, 1 dark, 2 green, 3 light green. It is one pixel of his picture, made larger
function NovaFrog_Fill(left, top, wide, high, paint) {
    static picture = [1, 2, 0, 0], across = [8, 8, 5, 8], down = [7, 7, 6, 11];
    draw_sprite_part_ext(sFrog, picture[paint], across[paint], down[paint], 1, 1, left, top, wide, high, c_white, 1);
}
