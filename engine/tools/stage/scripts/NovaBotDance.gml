// auto dance [ROUNDS] [MISSES]. A 1 in the string of misses is a wrong step, starting with the first of the 28 steps to dance.
function NovaBot_Dance(bot, task) {
    if (!NovaPlay_Plays(oNovaDance)) {
        if (bot.phase > 0) {
            NovaBot_Say("dance: away from the stage");
            return true;
        }
        if (bot.age mod 24 == 6) NovaBot_Press("A");
        return bot.age > 400;
    }
    var who = NovaParty_IsOn() ? beyond_party_now() : 0;
    with (oNovaDance) {
        var player = Players[NovaPlay_Find(who)], step = Beat mod 32;
        if (bot.phase == 0) {
            bot.phase = 1;
            bot.begun = Rounds + (step >= 4);
            bot.round = -1;
        }
        if (Rounds >= bot.begun && step == 31 && Floor.Timer mod NovaDanceBeat >= 19 && bot.round != Rounds) {
            bot.round = Rounds;
            NovaBot_Say("dance: round " + string(Rounds) + " together " + string(Together) + " of 28 pad " + string(player.Pad) + " of " + string(array_length(Players)));
        }
        if (Rounds >= bot.begun + NovaBot_Number(task, 1, 1)) {
            if (bot.age mod 12 == 0) NovaBot_Press("B");
            return false;
        }
        if (player.Pad >= 2) {
            if (Floor.Timer mod NovaDanceBeat == 2) NovaBot_Press("A");
            return false;
        }
        var plate = NovaDance_Plate(Beat, player.Pad);
        if (step >= 4 && array_length(task) > 2 && string_char_at(task[2], step - 3) == "1") plate = (plate + 1) mod 9;
        if (plate mod 3 != 1) NovaBot_Press(plate mod 3 == 0 ? "left" : "right");
        if (plate div 3 != 1) NovaBot_Press(plate div 3 == 0 ? "up" : "down");
    }
    return false;
}
