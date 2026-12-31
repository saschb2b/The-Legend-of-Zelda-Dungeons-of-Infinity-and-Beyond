// The same quake at full strength, half strength and zero. Moving a picture must always cost the same two throws.
function NovaAccessibilityCheck() {
    var camera = view_camera[1], dx, dy, next;
    for (var level = 10; level >= 0; level -= 5) {
        var lettering = level == 5 ? NovaLettering.Classic : NovaLettering.Clear;
        NovaOption_Set("menu_text", lettering);
        NovaOption_Set("between", level / 5);
        NovaOption_Set("shaking", level);
        NovaOption_Set("flashes", 10 - level);
        NovaOption_Set("fire", level == 0 ? 1 : 0);
        NovaOption_Set("dark", level);
        NovaOption_Set("door_light", level == 5 ? 1 : 0);
        // Read the file again, as on another start or after a friend's adventure arrives.
        global.NovaMenuText = -1;
        global.NovaBetweenRooms = -1;
        global.NovaRoomMotion = -1;
        global.NovaFlickeringFire = level != 0;
        global.NovaDarkRooms = -1;
        global.NovaDoorLight = level != 5;
        global.NovaShaking = -1;
        global.NovaFlashes = -1;
        ini_open("options.ini");
        NovaOptions_ReadDevice();
        ini_close();
        if (global.NovaRoomMotion != level / 5 || global.NovaBetweenRooms != level / 5 || global.NovaShaking != level || global.NovaFlashes != 10 - level) throw "the device forgot the picture";
        if (global.NovaFlickeringFire != (level == 0) || global.NovaDarkRooms != level) throw "the device forgot the light";
        if (NovaOption_Get("menu_text") != lettering) throw "the device forgot the menu letters";
        if (global.NovaDoorLight != (level == 5)) throw "the device forgot the light at doors";
        random_set_seed(123);
        with (oCamera) {
            alarm[0] = 5;
            ShakeAmount = 4;
            event_perform(ev_step, ev_step_end);
        }
        var across = camera_get_view_x(camera) - oCamera.X, down = camera_get_view_y(camera) - oCamera.Y;
        var roll = random(1);
        if (level == 10) {
            dx = across;
            dy = down;
            next = roll;
            if (abs(dx) + abs(dy) < 0.01) throw "the camera never shook";
        }
        if (abs(across - dx * level / 10) > 0.001 || abs(down - dy * level / 10) > 0.001) throw "the quake has the wrong strength";
        if (next != roll) throw "shaking changed the next throw";
    }
}
