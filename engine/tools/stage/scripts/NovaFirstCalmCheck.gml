// Use a clean device file of the stage's own for each answer, then try changing the system and making an explicit choice.
function NovaFirstCalmCheck() {
    ini_open("options.ini");
    if (!ini_key_exists("Accessibility", "AtFirst") || NovaFirst_HasChosen()) throw "the device setting counted as a player choice";
    ini_close();
    for (var answer = 0; answer <= 3; answer++) {
        var file = "calm-check-" + string(answer) + ".ini";
        ini_open(file);
        NovaFirst_Calm(answer);
        ini_close();
        ini_open(file);
        NovaFirst_Calm(3 - answer);
        NovaOptions_ReadDevice();
        var still = (answer & 1) != 0;
        if (global.NovaRoomMotion != (still ? 1 : 0) || global.NovaBetweenRooms != global.NovaRoomMotion || global.NovaShaking != (still ? 0 : 10)) throw "wrong initial motion";
        if (global.NovaFlashes != (answer ? 0 : 10) || global.NovaFlickeringFire != (answer == 0)) throw "wrong initial light";
        if (global.NovaMenuText != NovaLettering.Clear) throw "menu text must start clear";
        ini_write_real("Accessibility", "MenuText", NovaLettering.Classic);
        if (!NovaFirst_HasChosen()) throw "choosing letters did not count as a choice";
        if (!global.NovaDoorLight) throw "doorway light must start on";
        ini_write_real("Accessibility", "BetweenRooms", 2);
        ini_write_real("Accessibility", "Shaking", 4);
        ini_write_real("Accessibility", "Flashes", 5);
        ini_write_real("Accessibility", "FlickeringFire", 1);
        ini_close();
        ini_open(file);
        NovaOptions_ReadDevice();
        if (global.NovaRoomMotion != 2 || global.NovaBetweenRooms != 2 || global.NovaShaking != 4 || global.NovaFlashes != 5 || !global.NovaFlickeringFire) throw "the system replaced a choice";
        ini_close();
        file_delete(file);
    }
    ini_open("options.ini");
    NovaOptions_ReadDevice();
    ini_close();
}
