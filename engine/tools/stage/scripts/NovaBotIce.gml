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
    if (game.Winner != 0) {
        if (game.Cheers == 10 && at == 0) NovaBot_Say("ice: round " + string(game.Rounds) + " won " + string(game.West) + "-" + string(game.East) + " with " + string(array_length(game.Players)));
        if (game.Cheers == 132) NovaBot_Press(game.Rounds - bot.begun >= NovaBot_Number(task, 1, 1) ? "B" : "A");
        return false;
    }
    if (game.Wait > 0) return false;
    var near = side * game.DiscX, forward = (near > 0 || (side < 0 && near == 0)) && game.SpeedX * side >= -0.15;
    if (array_length(game.Blocks) > 2 && ((block.Hand > 7) != (game.DiscY > 0))) forward = false;
    var dx = (forward ? max(3, near - 5) : 22) * side - block.X;
    var dy = (forward ? game.DiscY * 1.15 + (side < 0 ? 1.7 : -1.5) : game.DiscY * 0.3 + block.Hand - 7) - block.Y;
    if (array_length(task) > 2 && string_char_at(task[2], 1 + (bot.age div 90) mod string_length(task[2])) == "1") dy += 7;
    if (abs(dx) > 1) NovaBot_Press(dx > 0 ? "right" : "left");
    if (abs(dy) > (place == 0 ? 1 : 2)) NovaBot_Press(dy > 0 ? "down" : "up");
    return false;
}
