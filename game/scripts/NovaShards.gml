// What one hears of the pieces of a pot after the game's own crash: they land, bounce once or twice and rock on their bends, softer and softer. Only the HD-2D view has
// such pieces (view/broken_things.h), and it says which sound it is. The last one is a whole pot that rocks on its foot (view/rocking.h). Nothing else in the game knows
// of them.

// Called in every step of the game
function NovaShards_Listen() {
    var lands = NovaHD_Lands();
    if (lands == undefined) return;
    static sounds = [Sound_NovaShard1, Sound_NovaShard2, Sound_NovaShard3, Sound_NovaShard4, Sound_NovaPot];
    audio_play_sound(sounds[lands[0]], 0, false, lands[1], 0, lands[2]);
}
