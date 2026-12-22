// Shows every room of one floor for half a second each and logs what all objects do.
// compare.py starts it with the floor in global.NovaTour. 100 and above are the save rooms.
if (variable_global_exists("NovaTour") && instance_exists(oLink) && room == Room_Dungeon && global.Level.Index > 0)
{
    if (!variable_global_exists("NovaTourStep")) { global.NovaTourStep = 0; global.NovaTourRoom = -1; }
    global.NovaTourStep++;
    oLink.Invincible = true;
    if (global.NovaTourStep == 40 && global.NovaTour > 1)
    {
        // As the game does, or things from the other rooms of the first floor would stay.
        instance_activate_all();
        global.SaveLevel = global.NovaTour >= 100;
        global.Level.Index = global.NovaTour % 100;
        if (global.SaveLevel) Dungeon_InitSaveLevel(global.Level.Index); else Dungeon_InitLevel(global.Level.Index);
    }
    if (global.NovaTourStep >= 80 && global.NovaTourStep % 30 == 20)
    {
        global.NovaTourRoom = (global.NovaTourRoom + 1) % global.Level.RoomCount;
        // The free floor nearest to the middle of the room.
        var place = global.Level.Rooms[global.NovaTourRoom];
        var nearest = infinity, to_x = place.x + place.width / 2, to_y = place.y + place.height / 2;
        for (var ty = 5; ty < place.TileH - 5; ty++) for (var tx = 5; tx < place.TileW - 5; tx++)
        {
            var gx = place.TileX + tx, gy = place.TileY + ty;
            if (tilemap_get(global.TMID_Walls_Upper, gx, gy) > 0 || tilemap_get(global.TMID_Tiles_Ceiling, gx, gy) > 0
                || tilemap_get(global.TMID_Floor_Upper, gx, gy) <= 0) continue;
            var far = point_distance(tx, ty, place.TileW / 2, place.TileH * 0.6);
            if (far < nearest) { nearest = far; to_x = place.x + tx * 8 + 4; to_y = place.y + ty * 8 + 8; }
        }
        oLink.x = to_x;
        oLink.y = to_y;
        with (oLink)
        {
            FloorLevel = GetFloorLevelID(x, y);
            FloorLevelStr = GetFloorLevelString(FloorLevel);
            LampDim = FloorLevel;
            UpdateState(1);
        }
        if (global.NovaTourRoom != global.CurrentRoomIndex) oCamera.SetToRoomIndex(global.NovaTourRoom, true);
        oCamera.Cam_UpdatePos();
        global.RoomFadeBlackOut = false;
        global.FadeIn = false;
        global.FadeOut = false;
    }
    if (global.NovaTourStep > 60 && global.NovaTourStep % 5 == 0)
    {
        var sums = {};
        with (all)
        {
            var sum = x * 3 + y * 7 + image_index * 11 + image_xscale * 13 + image_alpha * 17 + image_angle * 19 + real(sprite_index) * 23 + visible * 29;
            if (variable_instance_exists(id, "y_base")) sum += y_base * 31;
            if (variable_instance_exists(id, "z") && is_real(z)) sum += z * 37;
            var name = object_get_name(object_index);
            if (variable_struct_exists(sums, name)) sum += variable_struct_get(sums, name);
            variable_struct_set(sums, name, sum);
        }
        var names = variable_struct_get_names(sums), line = "";
        array_sort(names, true);
        for (var i = 0; i < array_length(names); i++) line += " " + names[i] + "=" + string_format(variable_struct_get(sums, names[i]), 0, 3);
        show_debug_message("[tour] step " + string(global.NovaTourStep) + " room " + string(global.NovaTourRoom) + " random " + string(random_get_seed()) + line);
    }
}
