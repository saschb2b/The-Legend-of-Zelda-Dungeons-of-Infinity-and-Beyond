// When the controller in the player's hands goes while they play, the game stops as with SELECT. NovaPad_Lost() says so: it is the number of that loss
// until the controller is back or anything else has been used, or 0. The page says what is missing (NovaPause_DrawLost), the hints keep its letters,
// and whatever comes next goes on with the usual buttons. So nobody has to find that controller again.

// Scenes have gaps of a step or two between their parts, in which SELECT would work. A loss that has to wait does not stop the game there
#macro NovaLostCalm 4

global.NovaLost = {calm: 0, seen: 0}; // steps in which the game could have stopped, and the loss for which it has done so already

// In each step of the game: whether it stops now. `free` says that Link stands or walks. Of two who play together it is a small light
// instead whose controller has gone (NovaPartyLight.gml), and it only stops if the other one can't go on either
function NovaLost_Step(free) {
    if (beyond_party_now() > 0 || NovaParty_PlaysOn()) return false;
    var state = global.NovaLost, lost = NovaPad_Lost();
    state.calm = free && !NovaContextBlocked() ? state.calm + 1 : 0;
    if (lost == 0 || lost == state.seen || state.calm < NovaLostCalm || NovaBench_Runs()) return false;
    state.seen = lost;
    return true;
}
