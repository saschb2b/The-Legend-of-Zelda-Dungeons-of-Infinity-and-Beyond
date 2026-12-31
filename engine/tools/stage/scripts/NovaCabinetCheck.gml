// Remember the screens between visits. A cabinet can forget a surface that still takes up memory.
function NovaCabinetCheck(wanted) {
    static screens = [];
    var ready = 0;
    with (oArcades) {
        if (!surface_exists(GameSurface)) continue;
        if (State == ArcadeState.AttractScreen) ready++;
        if (!array_contains(screens, GameSurface)) array_push(screens, GameSurface);
    }
    var live = 0;
    for (var i = 0; i < array_length(screens); i++) if (surface_exists(screens[i])) live++;
    if (ready != wanted || live != wanted) throw $"{ready} cabinets ready, {live} screens still allocated, expected {wanted}";
}
