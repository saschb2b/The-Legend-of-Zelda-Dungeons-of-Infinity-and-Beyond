// What one hears of the storm in the sewers. Three seconds after a flash over the street its water comes down through the inlets and the pipes of the upper storey. The
// HD-2D view shows that and knows when. In the flat view there is none.

// Called in every step of the game. One sound is as long as all of it. Whoever leaves the floor, or comes to its boss, soon hears nothing of it any more.
function NovaStormDrain_Listen() {
    static heard = undefined;
    var begins = NovaHD_Roars();
    if (begins == undefined) {
        if (heard != undefined) audio_sound_gain(heard, 0, 500);
        heard = undefined;
    } else if (begins) heard = audio_play_sound(Sound_NovaStormDrain, 1, false);
}
