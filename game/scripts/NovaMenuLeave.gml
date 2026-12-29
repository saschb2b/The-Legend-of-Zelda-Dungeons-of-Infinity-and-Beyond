// The way out of the main menu into the game. These are functions of oMenu.
//
//   NovaMenu_Leave(go, begins) "Begin adventure" and "Continue" both end here, when everything about the run is decided. `go` opens the
//                              room of the game. Before a new adventure the camera flies down to the hero (NovaFlight.gml), and into a saved run
//                              it flies through the wall (NovaReturn.gml). Where neither can be, the last picture of the menu fades over the first
//                              ones of the game
//   NovaMenu_Dissolve(steps)   the glass of a page, its letters, the blur and the shade behind them go away by themselves. The place goes on
//                              and is sharp again, nothing gets darker. From then on the menu takes no buttons
//   NovaMenu_Dissolved()       how far that is, 0 to 1
//   NovaMenu_Hero()            who goes: the hero of the new adventure while it is being set up, otherwise the one of the saved run
//   NovaMenu_Lamp()            and his lamp, as the game counts them: 0 for the candle that everybody begins with
//
// A way that shows both in one shot keeps `go`, calls NovaMenu_Dissolve in NovaMenu_Leave, and `go` when nobody can see the change of rooms.

function NovaMenu_Leave(go, begins = false) {
    var flies = !NovaVista_OnlySky() && (begins ? NovaFlight_Can() : NovaReturn_Can());
    if (!flies) NovaMenu_KeepLast(application_surface, true);
    else if (begins) NovaFlight_Begin();
    else NovaReturn_Begin();
    go();
    // The game stops every sound there, but the camera is still out in the rain
    if (flies) NovaTitleRain_Begin(0);
}

function NovaMenu_Dissolve(steps = 24) {
    NovaMenu_FreeLast();
    Dissolving = {motion: NovaUI_NewMotion(), steps: steps, part: 0};
    // The place behind the page is drawn again from now on
    BehindMotion.part = min(BehindMotion.part, 0.99);
}

function NovaMenu_Dissolved() { return Dissolving == undefined ? 0 : Dissolving.part; }

// Once in every picture
function NovaMenu_DissolveStep() {
    if (Dissolving != undefined) Dissolving.part = NovaUI_Ease(NovaUI_Move(Dissolving.motion, true, Dissolving.steps));
}

function NovaMenu_Hero() {
    if (Page == "setup" || Page == "challenges" || Page == "replace") return Draft.character;
    return NovaSave_Summary(global.UserIndex).character;
}

function NovaMenu_Lamp() { return Page == "setup" || Page == "challenges" || Page == "replace" ? 0 : NovaSave_Summary(global.UserIndex).lamp; }
