// The author's machines in the hall of the arcade. In his room each had a lamp of its own. Here they are twelve at once, and each lamp costs in
// every pixel of the picture. So the light on such a machine stays the same (NovaLight), and what shines on it is drawn without any.

// The colours of his five fronts, as light
function NovaArcade_FrontGlows() { return [#38F0DC, #FF60A8, #FF8038, #80F040, #C860E8]; }

function NovaArcade_LightMachines(_RoomIndex, floor) {
    var glows = NovaArcade_FrontGlows();
    var used = [];
    with (oArcades) {
        if (RoomIndex != _RoomIndex) continue;
        if (MiniScreen_LightID != -1) array_push(used, MiniScreen_LightID);
        MiniScreen_LightID = -1;
        array_push(floor.Glows, [sNovaArcade_Pool, x, y + 8, 1.2, object_index == oArcade_Fake ? glows[Front] : #F0E8C8]);
        NovaArcade_SetLight(floor);
    }
    var others = [oClawMachine, oPopMachine];
    for (var i = 0; i < 2; i++) {
        with (others[i]) {
            if (RoomIndex != _RoomIndex) continue;
            if (LightIndex != -1) array_push(used, LightIndex);
            LightIndex = -1;
            NovaArcade_SetLight(floor, 0.2);
        }
    }
    // From the last one, or their numbers do not fit any more
    array_sort(used, false);
    for (var i = 0; i < array_length(used); i++) Lighting_DestroyLight(_RoomIndex, used[i]);
}

function NovaArcade_SetLight(floor, more = 0) {
    Floor = floor;
    NovaLight = NovaArcade_LightAt(x - floor.x, y - floor.y);
    for (var i = 0; i < 3; i++) NovaLight[i] += more;
    NovaLit = NovaArcade_Shade(NovaLight);
}

// Called before one of them is drawn: whether it is seen at all. Everywhere else it has the light of its room
function NovaArcade_LightMachine() {
    if (!variable_instance_exists(id, "NovaLight")) {
        PixelRender(true, true, false, noone, 0, false, []);
        return true;
    }
    // The place of some of them is their foot, and that of others their upper end
    if (x < Floor.NearLeft - 24 || x > Floor.NearRight + 12 || y < Floor.NearTop - 40 || y > Floor.NearEnd + 40) return false;
    PixelRender(true, false, false, noone, 0, false, [], NovaLight);
    return true;
}

// The claw and the pop have a lamp inside: called before what lies behind the glass is drawn, before the rest, and at last for the parts of the
// picture that shine, each of them its left and upper end and its size
function NovaArcade_LightInside() { if (variable_instance_exists(id, "NovaLight")) shader_reset(); }

function NovaArcade_LightOutside() { if (variable_instance_exists(id, "NovaLight")) shader_set(shd_PixelRender); }  // that still knows the light

function NovaArcade_LightParts(parts) {
    if (!variable_instance_exists(id, "NovaLight")) return;
    shader_reset();
    for (var i = 0; i < array_length(parts); i += 4) {
        draw_sprite_part(sprite_index, image_index, parts[i], parts[i + 1], parts[i + 2], parts[i + 3], x + parts[i], y + parts[i + 1]);
    }
}

// Between the first two: one of the prizes in the claw catches the light, now here and now there
function NovaArcade_DrawGlint(left, top) {
    if (!variable_instance_exists(id, "NovaLight")) return;
    var long = 170;
    var step = (Floor.Timer mod long) div 4;
    if (step > 4 || Prizes <= 0) return;
    // For each picture of the window where they lie
    var heaps = [[14, 6, 10, 7, 16, 10], [10, 8, 16, 8, 8, 11], [12, 9, 9, 10, 15, 11], [10, 10, 14, 11], [11, 11]];
    var places = heaps[max(5 - Prizes, 0)];
    var one = 2 * ((Floor.Timer div long) mod (array_length(places) div 2));
    draw_sprite(sNovaArcade_Glint, min(step, 4 - step), left + places[one], top + places[one + 1]);
}

// And after a cabinet: its sign, the picture below it, and the screen. Who plays there comes later, with the light of the machine
function NovaArcade_LightScreen(front) {
    if (!variable_instance_exists(id, "NovaLight")) return;
    shader_reset();
    var sprite = front == -1 ? sprite_index : sArcadeFront, left = front == -1 ? 4 : 1;
    draw_sprite_part(sprite, max(front, 0), left, 1, 14, 4, x - 7, y - 39);
    draw_sprite_part(sprite, max(front, 0), left, 6, 14, 6, x - 7, y - 34);
    draw_sprite_part(MiniScreen_Sprite, MiniScreen_SpriteIndex, 0, 0, 12, 8, x - 6, y - 27);
    if (Floor.IsFlat) NovaArcade_ShineScreen(sprite, max(front, 0), left);
    shader_set(shd_PixelRender);
}

// His lamp hung in front of the screen: sign and screen are brighter there than their colours, and the panel below them is lit as well. In the
// HD-2D view the machine has a body, and its own screen lights it
function NovaArcade_ShineScreen(sprite, image, left) {
    draw_sprite_part_ext(sprite, image, left, 22, 14, 6, x - 7, y - 18, 1, 1, c_white, 0.8);
    draw_sprite_part_ext(sprite, image, left, 28, 14, 4, x - 7, y - 12, 1, 1, c_white, 0.4);
    gpu_set_blendmode(bm_add);
    draw_sprite_part_ext(sprite, image, left, 6, 14, 6, x - 7, y - 34, 1, 1, c_white, 0.25);
    draw_sprite_part_ext(MiniScreen_Sprite, MiniScreen_SpriteIndex, 0, 0, 12, 8, x - 6, y - 27, 1, 1, c_white, 0.5);
    gpu_set_blendmode(bm_normal);
}
