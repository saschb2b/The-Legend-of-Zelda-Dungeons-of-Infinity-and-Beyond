// Take a pole. Go out to meet the disc, then fall back to guard the slot.
function NovaBot_Ice(bot, task) {
    if (!NovaPlay_Plays(oNovaIce)) {
        if (bot.phase > 0) return true;
        if (bot.age mod 30 == 10) NovaBot_Press("A");
        return bot.age > 400;
    }
    var game = oNovaIce.id, place = NovaParty_IsOn() ? beyond_party_now() : 0;
    var at = -1;
    with (game) at = NovaPlay_Find(place);
    var block = game.Players[at].Block, side = block.Side;
    if (bot.phase == 0) {
        bot.phase = 1;
        bot.begun = game.Rounds;
        NovaBot_Say("ice: pole " + string(place));
    }
    if (game.Wait > 0) { if (game.Wait == 1) NovaBot_Say("ice: push"); return false; }
    var near = side * game.DiscX, forward = near > (side < 0 ? -1 : 2) && game.SpeedX * side >= -0.15;
    var dx = (forward ? max(3, near - 3) : 22) * side - block.X;
    var dy = (forward ? game.DiscY * 1.15 + (side < 0 ? 1.7 : -2.6) : game.DiscY * 0.3) - block.Y;
    if (abs(dx) > 1) NovaBot_Press(dx > 0 ? "right" : "left");
    if (abs(dy) > (place == 0 ? 1 : 2)) NovaBot_Press(dy > 0 ? "down" : "up");
    if (bot.age < 130 || bot.age mod 60 == 0) NovaBot_Say("ice " + string(block.X) + " " + string(block.Y) + " disc " + string(game.DiscX) + " " + string(game.DiscY));
    return false;
}
