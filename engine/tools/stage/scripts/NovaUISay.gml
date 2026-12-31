// "call NovaUI_Say WHO": the messages that a scene hardly ever comes to, said by whoever says them in the game.
// WHO: map, grave, warning, sword, torch, buy COUNT, heart, magic, hungry, dead, curse, queen, resign, letter (the old lady has Link read it out), notice
function NovaUI_Say(who, amount = 1) {
    var x = oLink.x;
    var y = oLink.y - 24;
    var layer_name = "Objs_" + oLink.FloorLevelStr;
    var made = noone;
    switch (who) {
        case "heart": made = instance_create_layer(x, y, layer_name, oHeartGuy, {Type: 1}); break;
        case "magic": made = instance_create_layer(x, y, layer_name, oHeartGuy, {Type: 2}); break;
        case "hungry": made = instance_create_layer(x, y, layer_name, oHungryGuy); break;
        case "dead": made = instance_create_layer(x, y, layer_name, oDeadGuy); break;
        case "curse": instance_create_layer(x, y - 6, "ObjsHighest", oCursed); return;
        case "buy": MsgBox(Say("play.curse.buy", {count: amount})); return;
        case "map": MsgBox(Say("dungeon.sign.treasure_map"),,,,, true); return;
        case "grave": MsgBox(Say("village.grave.stupid"),,,,, true); return;
        case "warning": MsgBox(Say("dungeon.sign.moldorm"),,,,, true); return;
        case "sword": MsgBox(Say("items.sword.long.info")); return;
        case "torch": MsgBox(Say("dungeon.frog.2")); return;
        case "notice": MsgBox(Say("play.machine.broken"),,,,, true); return;
        case "letter":
            made = instance_create_layer(x, y, layer_name, oNPC_OldLady);
            made.State = 3;
            break;
        case "resign": instance_create_layer(0, 0, "System", oDialogueBox_Chess, {Msg: Say("arcade.chess.asks.resign")}); return;
        case "queen":
            instance_create_layer(x, y - 30, "System", oFairy_Queen, {RoomIndex: oLink.RoomIndex});
            with (oFairy_Queen) {
                image_alpha = 1;
                alarm[0] = -1;
                alarm[2] = 1;
            }
            return;
        default: throw "nobody is called " + string(who);
    }
    made.DB_Init = true;
}
