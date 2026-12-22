#load "content.csx"
#load "context.csx"
#load "arcade.csx"
using System;
using System.IO;
using System.Collections.Generic;
using System.Text.Json;
using System.Text.RegularExpressions;
using System.Security.Cryptography;
using UndertaleModLib.Compiler;
using UndertaleModLib.Models;
using UndertaleModLib.Util;
// The bundled runner expects a FUNC locals table. The upstream empty table is
// mistaken for 2024.8 alignment padding by the tool's version detection.
Data.SetGMS2Version(2024, 6);
Data.FORM.FUNC.CodeLocals ??= new UndertaleModLib.UndertaleSimpleList<UndertaleCodeLocals>();
// build.py runs the compiler from the repository root; patch paths are relative to it.
var patchDir = Directory.GetCurrentDirectory();
void AddShader(string name, string vertex, string fragment) {
    var shader = new UndertaleShader {
        Name = Data.Strings.MakeString(name),
        Type = UndertaleShader.ShaderType.GLSL_ES,
        GLSL_ES_Vertex = Data.Strings.MakeString(File.ReadAllText(Path.Combine(patchDir, "src/shaders", vertex))),
        GLSL_ES_Fragment = Data.Strings.MakeString(File.ReadAllText(Path.Combine(patchDir, "src/shaders", fragment))),
        GLSL_Vertex = Data.Strings.MakeString(""), GLSL_Fragment = Data.Strings.MakeString(""),
        HLSL9_Vertex = Data.Strings.MakeString(""), HLSL9_Fragment = Data.Strings.MakeString("")
    };
    foreach (var attribute in new[] { "in_Position", "in_Colour", "in_TextureCoord" })
        shader.VertexShaderAttributes.Add(new UndertaleShader.VertexShaderAttribute { Name = Data.Strings.MakeString(attribute) });
    Data.Shaders.Add(shader);
}
AddShader("shd_NovaCRT", "crt-lottes.vsh", "crt-lottes.fsh");
AddShader("shd_NovaRelief", "relief.vsh", "relief.fsh");
AddShader("shd_NovaBlur", "crt-lottes.vsh", "blur.fsh");
AddShader("shd_NovaLens", "crt-lottes.vsh", "lens.fsh");
var buttons = new UndertaleSprite {
    Name = Data.Strings.MakeString("sNovaButtons"), Width = 128, Height = 128,
    MarginRight = 127, MarginBottom = 127
};
using (var icons = JsonDocument.Parse(File.ReadAllText(Path.Combine(patchDir, "assets/buttons/manifest.json")))) {
    foreach (var icon in icons.RootElement.EnumerateArray()) {
        var bytes = File.ReadAllBytes(Path.Combine(patchDir, "assets/buttons", icon.GetProperty("file").GetString()));
        if (Convert.ToHexString(SHA256.HashData(bytes)).ToLowerInvariant() != icon.GetProperty("sha256").GetString())
            throw new Exception("Controller glyph checksum mismatch");
        var texture = new UndertaleEmbeddedTexture { Name = new UndertaleString("Nova controller glyph") };
        texture.TextureData.Image = GMImage.FromPng(bytes);
        Data.EmbeddedTextures.Add(texture);
        var page = new UndertaleTexturePageItem {
            SourceWidth = 128, SourceHeight = 128, TargetWidth = 128, TargetHeight = 128,
            BoundingWidth = 128, BoundingHeight = 128, TexturePage = texture
        };
        Data.TexturePageItems.Add(page);
        buttons.Textures.Add(new UndertaleSprite.TextureEntry { Texture = page });
    }
}
Data.Sprites.Add(buttons);
var group = new CodeImportGroup(Data) { AutoCreateAssets = true };
string Read(string name) => GetDecompiledText(name, null, new Underanalyzer.Decompiler.DecompileSettings());
string FlattenEnums(string code) {
    var matches = Regex.Matches(code, @"UnknownEnum\.Value_(m?\d+)");
    foreach (Match match in matches) code = code.Replace(match.Value, match.Groups[1].Value.Replace("m", "-"));
    return Regex.Replace(code, @"\s*enum UnknownEnum\s*\{[^}]*\}\s*", "");
}
string ReplaceOnce(string code, string anchor, string replacement) {
    var first = code.IndexOf(anchor, StringComparison.Ordinal);
    if (first < 0 || code.IndexOf(anchor, first + anchor.Length, StringComparison.Ordinal) >= 0)
        throw new Exception("Expected one patch anchor: " + anchor);
    return code.Substring(0, first) + replacement + code.Substring(first + anchor.Length);
}
var edits = new Dictionary<string, string>();
void Edit(string name, string anchor, string replacement) {
    var code = edits.ContainsKey(name) ? edits[name] : FlattenEnums(Read(name));
    edits[name] = ReplaceOnce(code, anchor, replacement);
}
Edit("gml_Object_oInit_Create_0", "ini_close();",
    "global.CanSkipTitle = ini_read_real(\"Preferences\", \"CanSkipTitle\", 1) == 1;\nini_close();");
Edit("gml_Object_oTitle_Step_0", "AllowStart || false", "AllowStart || global.CanSkipTitle");
edits["gml_Object_oMenu_Create_0"] = FlattenEnums(Read("gml_Object_oMenu_Create_0"));
edits["gml_Object_oMenu_Create_0"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/menus/updates.gml"));
edits["gml_Object_oMenu_Create_0"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/menus/profiles.gml"));
edits["gml_Object_oMenu_Create_0"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/menus/setup.gml"));
edits["gml_Object_oMenu_Create_0"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/menus/players.gml"));
group.QueueAppend("gml_Object_oMenu_Game_Create_0", "NovaOptionsOpen = false; NovaOptions = undefined; NovaPauseFocus = 0; NovaPauseDialog = false; NovaPauseDialogFocus = 0; NovaPauseTime = Time_PlayingTotal();");
// The pause panel draws after the CRT pass in the compositor; the event keeps only the dimming.
edits["gml_Object_oMenu_Game_Draw_0"] = "draw_set_alpha(Alpha / 2.2);\ndraw_set_color(c_black);\ndraw_rectangle(oCamera.X, oCamera.Y, (oCamera.X + oCamera.W) - 1, (oCamera.Y + oCamera.H) - 1, false);\ndraw_set_alpha(1);\ndraw_set_color(c_white);";
// Remapping also runs from the pause menu, where the adventure menu does not exist.
Edit("gml_Object_oInputRemap_Create_0", "oMenu.Bindings_Remap = true;\noMenu.Menu_Active = false;",
    "global.NovaRemapping = true;\nwith (oMenu) { Bindings_Remap = true; Menu_Active = false; }");
Edit("gml_GlobalScript___Input", "oMenu.Bindings_Remap = false;\n    oMenu.Menu_Active = true;",
    "global.NovaRemapping = false;\n    with (oMenu) { Bindings_Remap = false; Menu_Active = true; }");
Edit("gml_Object_oMenu_Game_Step_0", "if (input_check_pressed(\"menu_access\"))",
    File.ReadAllText(Path.Combine(patchDir, "src/gml/menus/pause_cancel.gml")) + "\nif (input_check_pressed(\"menu_access\"))");
Edit("gml_Object_oGame_Step_1", "if (input_check_pressed(\"hud\"))",
    "if (input_check_pressed(\"hud\") && !global.Paused && !instance_exists(oInventory) && !instance_exists(oMap) && !instance_exists(oMenu_Game) && !instance_exists(oDialogueBox))");
Edit("gml_Object_oMap_Create_0", "FrameX = oCamera.X + 26;\nFrameY = oCamera.Y + 10;",
    "NovaFrameSize = 188;\nNovaMapScale = (NovaFrameSize - 12) / 256;\nFrameX = oCamera.X + (256 - NovaFrameSize) / 2;\nFrameY = oCamera.Y + 6;");
Edit("gml_Object_oMap_Draw_0", "FrameX, FrameY, 204, 204", "FrameX, FrameY, NovaFrameSize, NovaFrameSize");
Edit("gml_Object_oMap_Draw_0", "MapX, MapY, 0.75, 0.75, 0, c_white, Alpha", "MapX, MapY, NovaMapScale, NovaMapScale, 0, c_white, Alpha");
Edit("gml_Object_oMap_Draw_0", "MapX, MapY, 0.75, 0.75, 0, c_white, abs(dsin(LinkAlpha)) * Alpha", "MapX, MapY, NovaMapScale, NovaMapScale, 0, c_white, abs(dsin(LinkAlpha)) * Alpha");
group.QueueAppend("gml_Object_oMap_Step_0", "if (!Open && !Close && (input_check_pressed(global.NovaCloseVerb()) || input_check_pressed(\"menu_access\") || keyboard_check_pressed(vk_escape))) { Close = true; input_clear_momentary(true); }");
group.QueueAppend("gml_Object_oDialogueBox_Create_0", "NovaShopDialogue = false;");
Edit("gml_Object_oShop_Step_0", "global.DB_Inst.Script = DB_Script;", @"
global.DB_Inst.Script = DB_Script;
global.DB_Inst.NovaShopDialogue = true;
global.DB_ExitCode = 0;
// The interaction press belongs to opening the shop, not its first choice.
input_clear_momentary(true);");
Edit("gml_Object_oDialogueBox_Step_2", "if (CameraExists)", @"
if (NovaShopDialogue && (input_check_pressed(global.NovaCloseVerb()) || keyboard_check_pressed(vk_escape))) {
    global.DB_ExitCode = 0;
    ScriptNext = false;
    Status = 5;
    input_clear_momentary(true);
}
if (global.NovaInventoryInfo() && (input_check_pressed(global.NovaCloseVerb()) || keyboard_check_pressed(vk_escape))) {
    ScriptNext = false;
    Status = 5;
    input_clear_momentary(true);
}
if (CameraExists)");
Edit("gml_Object_oDialogueBox_Step_2", "var Key = input_check_pressed(\"sword\") || input_check_pressed(\"action\");", "var Key = (NovaShopDialogue || global.NovaInventoryInfo()) ? input_check_pressed(global.NovaConfirmVerb()) : (input_check_pressed(\"sword\") || input_check_pressed(\"action\"));");
Edit("gml_Object_oDialogueBox_Step_2", "if (input_check_pressed(\"sword\") || input_check_pressed(\"action\"))", "if (NovaShopDialogue ? input_check_pressed(global.NovaConfirmVerb()) : (input_check_pressed(\"sword\") || input_check_pressed(\"action\")))");
foreach (var modal in new[] { "oInventory", "oMap", "oMenu_Game" })
    group.QueueAppend("gml_Object_" + modal + "_Destroy_0", "input_clear_momentary(true);");
// A blocked alarm must stay armed so the Medusa can fire after the status ends.
Edit("gml_Object_oEnemy_Medusa_Alarm_0", "if (StopWatch)\n{\n    exit;\n}",
    "if (global.Paused || StopWatch || Stoned || State == 15 || State == 17)\n{\n    alarm[0] = 1;\n    exit;\n}");
Edit("gml_Object_oEnemy_Cannon_Step_0", "if (ShootReady && oLink.State == 12 && !StopWatch)",
    "if (ShootReady && oLink.State == 12 && !global.Paused && !StopWatch && !Stoned && State != 15 && State != 17)");
// Link states 20 and 21 cover falling into a pit and falling over its edge.
Edit("gml_Object_oEnemy_Pikit_Tongue_Step_0",
    "if (!ItemGrabbed && !oLink.Invincible && !oLink.Cape && Dist >= GrabDist)",
    "if (!ItemGrabbed && !oLink.Invincible && !oLink.Cape && oLink.State != 20 && oLink.State != 21 && Dist >= GrabDist)");
// Lighting_RoomRGB.w is unused by the final colour, which takes alpha from
// the sprite. Carry each room's active range there, including during travel.
// Empty holes below the high-water mark have zero RGB. Never stop at a hole.
var lighting = Data.Shaders.ByName("shd_PixelRender");
var fragment = lighting.GLSL_ES_Fragment.Content;
const string pixelScript = "gml_GlobalScript___PixelRender";
foreach (int room in new[] { 0, 1 }) {
    string light = $"Lighting_LightArray_Pos{room}[i]";
    string color = $"Lighting_LightArray_RGB{room}[i]";
    string distance = $"Distance = length({light}.xy - v_vPosition) / {light}.z;";
    fragment = ReplaceOnce(fragment, distance,
        $"if (float(i) >= Lighting_RoomRGB{room}.w) break;\n" +
        $"if (all(equal({color}, vec3(0.0)))) continue;\n" + distance);
    var rgb = $"shader_set_uniform_f(global.uLighting_RoomRGB[{room}], arg7[0], arg7[1], arg7[2], ";
    var count = $"_Room{room}.Lights_LastIndex + 1";
    Edit(pixelScript, rgb + "1);", rgb + count + ");");
    foreach (string field in new[] { "Pos", "RGB" }) {
        var upload = $"shader_set_uniform_f_array(global.uLighting_LightArray_{field}[{room}], _Room{room}.Lights_{field});";
        Edit(pixelScript, upload, $"if (arg1 && _Room{room}.Lights_LastIndex >= 0) " + upload);
    }
}
// The palette lookup must advance even when a texel is smaller than the
// precision of a half float. Keep the original base glow for a zero-radius lamp without dividing by zero.
fragment = ReplaceOnce(fragment, "precision mediump float;",
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif");
var lamp = "Distance = length(Lighting_Link_Pos.xy - v_vPosition) / Lighting_Link_Pos.z;";
if (fragment.Split(lamp).Length != 3) throw new Exception("Expected two room lamps");
fragment = fragment.Replace(lamp, "if (Lighting_Link_Pos.z <= 0.0) { Light.rgb += BaseLightIntensity * Lighting_Link_RGB; return Light * Pixel; }\n" + lamp);
lighting.GLSL_ES_Fragment = Data.Strings.MakeString(fragment);
foreach (string rain in new[] { "oRainDrop", "oRainSplash" }) {
    Edit($"gml_Object_{rain}_Draw_0", "PixelRender_Normal();",
        File.ReadAllText(Path.Combine(patchDir, "src/gml/render/rain.gml")));
}
// HD-2D view: take the picture between the tile layers and stand the objects on it.
bool Draws(UndertaleGameObject type) {
    for (; type != null; type = type.ParentId)
        foreach (var entry in type.Events[8]) if (entry.EventSubtype == 0 && entry.Actions.Count > 0) return true;
    return false;
}
var plain = new List<string>();
foreach (var type in Data.GameObjects) if (!Draws(type)) plain.Add(type.Name.Content);
var relief = ReplaceOnce(File.ReadAllText(Path.Combine(patchDir, "src/gml/render/hd2d.gml")), "NOVA_PLAIN_OBJECTS", "[" + string.Join(", ", plain) + "]");
// New functions need their own import before other code can refer to them.
var reliefGroup = new CodeImportGroup(Data) { AutoCreateAssets = true };
reliefGroup.QueueReplace("gml_GlobalScript_NovaHD", relief + @"
function NovaHD_Floor_Upper() { NovaHD_Pass(0); PixelRender_Tiles_Floor_Upper(); }
function NovaHD_Tiles_Higher() { NovaHD_Pass(1); PixelRender_Tiles_Simple(); }
function NovaHD_Tiles_Highest() { NovaHD_Pass(2); PixelRender_Tiles_Simple(); }
function NovaHD_Tiles_End() { PixelRender_Tiles_End(); NovaHD_Pass(3); }");
reliefGroup.Import();
Edit("gml_GlobalScript___Init", "layer_script_begin(global.LayerID_Tiles_Floor_Upper, PixelRender_Tiles_Floor_Upper);", "layer_script_begin(global.LayerID_Tiles_Floor_Upper, NovaHD_Floor_Upper);");
Edit("gml_GlobalScript___Init", "layer_script_begin(global.LayerID_Tiles_Higher, PixelRender_Tiles_Simple);", "layer_script_begin(global.LayerID_Tiles_Higher, NovaHD_Tiles_Higher);");
Edit("gml_GlobalScript___Init", "layer_script_begin(global.LayerID_Tiles_Highest, PixelRender_Tiles_Simple);", "layer_script_begin(global.LayerID_Tiles_Highest, NovaHD_Tiles_Highest);");
Edit("gml_GlobalScript___Init", "layer_script_end(global.LayerID_Tiles_Ceiling, PixelRender_Tiles_End);", "layer_script_end(global.LayerID_Tiles_Ceiling, NovaHD_Tiles_End);");
Edit("gml_GlobalScript___Tiles", "function DrawTileBlock(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7 = false, arg8 = false, arg9 = false)\n{", "function DrawTileBlock(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7 = false, arg8 = false, arg9 = false)\n{\n    NovaHD_Touch(arg0);");
Edit("gml_GlobalScript___Tiles", "function ClearTileBlock(arg0, arg1, arg2, arg3, arg4, arg5 = 0)\n{", "function ClearTileBlock(arg0, arg1, arg2, arg3, arg4, arg5 = 0)\n{\n    NovaHD_Touch(arg0);");
// What the game draws over the finished picture beside the player moves with the player.
Edit("gml_Object_oInventoryFull_Draw_0", "draw_sprite_stretched(sWindow_InventoryFull, 0, X, Y, W, H);", "NovaHD_Shift(oLink.x, oLink.y);\ndraw_sprite_stretched(sWindow_InventoryFull, 0, X, Y, W, H);");
Edit("gml_Object_oInventoryFull_Draw_0", "draw_set_halign(fa_left);", "draw_set_halign(fa_left);\nNovaHD_Unshift();");
Edit("gml_Object_oLinkDeath_Draw_0", "else if (ReviveLink)\n{", "else if (ReviveLink)\n{\n    NovaHD_Shift(oLink.x, oLink.y);");
Edit("gml_Object_oLinkDeath_Draw_0", "else if (!FadeToGame)\n{", "else if (!FadeToGame)\n{\n    NovaHD_Shift(oLink.x, oLink.y);");
Edit("gml_Object_oLinkDeath_Draw_0", "if (PendantAni)\n{", "NovaHD_Unshift();\nif (PendantAni)\n{\n    NovaHD_Shift(oLink.x, oLink.y);");
Edit("gml_Object_oLinkDeath_Draw_0", "if (FadeToWhite || FadeToGame)\n{", "NovaHD_Unshift();\nif (FadeToWhite || FadeToGame)\n{");
Edit("gml_Object_oLinkRevive_Draw_0", "for (var i = 0; i < 4; i++)", "NovaHD_Shift(oLink.x, oLink.y);\nfor (var i = 0; i < 4; i++)");
group.QueueAppend("gml_Object_oLinkRevive_Draw_0", "NovaHD_Unshift();");
Edit("gml_Object_oLinkDeath_Alarm_10", "instance_create_depth(oLink.x + irandom_range(-2, 8), PendantAni_Y + irandom_range(-10, -2), depth - 40, oSparkle);", "var _spot = NovaHD_Beside(oLink.x + irandom_range(-2, 8), PendantAni_Y + irandom_range(-10, -2));\ninstance_create_depth(_spot[0], _spot[1], depth - 40, oSparkle);");
Edit("gml_Object_oLinkDeath_Alarm_8", "var _Explosion = instance_create_depth(oLink.x + 3, PendantAni_Y - 7, depth - 20, oPotExplosion);", "var _spot = NovaHD_Beside(oLink.x + 3, PendantAni_Y - 7);\nvar _Explosion = instance_create_depth(_spot[0], _spot[1], depth - 20, oPotExplosion);");
// The flash of the last gate covers the picture while its crystals fly over the floor.
Edit("gml_Object_oCrystalEnd_Draw_0", "draw_rectangle(oCamera.X - 2, oCamera.Y - 2, oCamera.X + oCamera.W + 3, oCamera.Y + oCamera.H + 3, false);", "var _view = matrix_get(matrix_view);\n    if (global.NovaHD.on) matrix_set(matrix_view, NovaHD_Flat());\n    draw_rectangle(oCamera.X - 2, oCamera.Y - 2, oCamera.X + oCamera.W + 3, oCamera.Y + oCamera.H + 3, false);\n    matrix_set(matrix_view, _view);");
group.QueueAppend("gml_Object_oRender_Create_0", "NovaHD_Init();");
group.QueueAppend("gml_Object_oRender_CleanUp_0", "NovaHD_Free();");
group.QueueAppend("gml_Object_oRender_Step_2", "NovaHD_Begin();");
var renderName = "gml_Object_oRender_Draw_64";
var render = FlattenEnums(Read(renderName));
var marker = "if (global.Users[global.UserIndex].Prefs[3])";
var position = render.IndexOf(marker);
if (position < 0) throw new Exception("Final compositor not found");
render = render.Substring(0, position);
// The iris and the frozen player of screen effects follow the tilted camera.
render = ReplaceOnce(render, "var CentreX = oLink.x - oCamera.X - 1;", "var Centre = NovaHD_Point(oLink.x, oLink.y); var CentreX = Centre[0] - 1;");
render = ReplaceOnce(render, "var CentreY = oLink.y - oCamera.Y - 8;", "var CentreY = Centre[1] - 8;");
render = ReplaceOnce(render, "draw_sprite_ext(sShadow_Large, 0, _x, _y, 4, 4, 0, c_white, 1);", "matrix_set(matrix_world, NovaHD_Follow(x, y)); draw_sprite_ext(sShadow_Large, 0, _x, _y, 4, 4, 0, c_white, 1);");
var frozen = render.IndexOf("surface_reset_target();", render.IndexOf("NovaHD_Follow"));
render = render.Insert(frozen, "matrix_set(matrix_world, matrix_build_identity()); ");
group.QueueReplace(renderName, render + File.ReadAllText(Path.Combine(patchDir, "src/gml/render/composite.gml")));
group.QueueAppend("gml_Object_oRender_Create_0", "NovaFrame = -1; NovaHUD = -1; NovaTransitionHUD = false; surface_resize(application_surface, 1600, 900); display_set_gui_maximise();");
group.QueueAppend("gml_Object_oRender_Create_0", "NovaContext = global.NovaContextMotion();");
group.QueueAppend("gml_Object_oRender_Create_0", File.ReadAllText(Path.Combine(patchDir, "src/gml/render/crt.gml")));
group.QueueAppend("gml_Object_oRender_Step_2", "global.NovaContextUpdate(delta_time / 1000000);");
group.QueueAppend("gml_Object_oRender_CleanUp_0", "global.NovaPulseStop(); if (surface_exists(NovaFrame)) surface_free(NovaFrame); if (surface_exists(NovaHUD)) surface_free(NovaHUD); display_set_gui_maximise(-1, -1);");
group.QueueAppend("gml_Object_oRender_Create_0", "function NovaHUD_Draw(layout) { with (oHUD) {\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/render/hud.gml")) + "\n} }");
var hudName = "gml_Object_oHUD_Draw_0";
var hud = FlattenEnums(Read(hudName));
var metricsStart = hud.IndexOf("draw_sprite_ext(sHUD_Life,");
var metricsEnd = hud.IndexOf("draw_sprite(sHUD_Side1,");
if (metricsStart < 0 || metricsEnd <= metricsStart) throw new Exception("HUD metrics not found");
var equipmentStats = @"
draw_sprite(sHUD_Icon_Attack, 0, MainSide + 7, 80);
draw_sprite(sHUD_Icon_Defense, 0, MainSide + 38, 80);
draw_set_color(AttackColor);
draw_text(MainSide + 20, 82, string(oLink.AttackPoints));
draw_set_color(DefenseColor);
draw_text(MainSide + 51, 82, string(oLink.DefensePoints));
draw_set_color(c_white);
";
var panelHUD = hud.Substring(0, metricsStart) + equipmentStats + hud.Substring(metricsEnd);
panelHUD = ReplaceOnce(panelHUD, "if (ShowLamp)", "if (ShowLamp && (global.Inventory_ItemData[24].Owns[0] || global.Inventory_ItemData[51].Owns[0]))");
group.QueueReplace(hudName, panelHUD);
// Status starts open where the side panels fit beside the playfield.
group.QueueAppend("gml_Object_oGame_Create_0", "global.Users[global.UserIndex].Prefs[2] = global.NovaHUDLayout(window_get_width(), window_get_height()).docked;");
Edit("gml_GlobalScript___Users", "return [true, true, true, false, true, false, false, false];", "return [true, true, false, false, true, false, false, false];");
var title = Data.Rooms.ByName("Room_Title");
title.Views[0].ViewX = 50;
title.Views[0].ViewWidth = 300;
title.Views[0].PortWidth = 1200;
var menu = Data.Rooms.ByName("Room_Menu");
menu.Height = 300;
menu.Views[0].ViewY = -38;
menu.Views[0].ViewHeight = 300;
menu.Views[0].PortHeight = 1200;
group.QueueReplace("gml_Object_oTitle_Draw_0", // The version mirrors the Begin hint: same row, same side margin.
ReplaceOnce(Read("gml_Object_oTitle_Draw_0"), "draw_text(8, 212, \"1.1.6 - VM\");", "global.NovaVersionDraw(camera_get_view_x(view_camera[0]) + 21, 210, 0.75, _Brightness, make_color_rgb(184, 188, 208));") + @"
if (AllowStart) {
    draw_set_font(global.MenuFont_Innactive);
    var binding = input_binding_get(""menu_input"", 0, 1);
    if (binding.__type == undefined) binding = global.NovaBinding(""menu_input"");
    var width = global.NovaPromptWidth(binding, ""Begin"", 0.75, 12);
    global.NovaPromptDraw(binding, ""Begin"", camera_get_view_x(view_camera[0]) + camera_get_view_width(view_camera[0]) - 21 - width, 210, 0.75, 0.75, 12);
}");
var credits = Read("gml_Object_oCredits_Create_0");
credits = ReplaceOnce(credits, "x = (camera_get_view_width(view_camera[0]) - BoxW) / 2;", "x = camera_get_view_x(view_camera[0]) + (camera_get_view_width(view_camera[0]) - BoxW) / 2;");
credits = ReplaceOnce(credits, "TextSurfaceX = (x * 4) + 20;", "TextSurfaceX = ((x - camera_get_view_x(view_camera[0])) * 4) + 20;");
group.QueueReplace("gml_Object_oCredits_Create_0", credits);
group.QueueReplace("gml_Object_oNovaScreen_Create_0", @"
depth = 1000000;
// Start screens widen with the display, from 4:3 up to the original 16:9 title scene.
var aspect = clamp(window_get_width() / max(1, window_get_height()), 4 / 3, 16 / 9);
var title = room == Room_Title;
var view_h = title ? 225 : 300;
var view_w = title ? clamp(round(225 * aspect), 300, 400) : round(300 * aspect);
// Menu pages stay in their 400-unit column; wider screens add landscape at both sides.
global.NovaMenuInset = title ? 0 : (view_w - 400) / 2;
camera_set_view_size(view_camera[0], view_w, view_h);
camera_set_view_pos(view_camera[0], 200 - view_w / 2, title ? 0 : -38);
NovaWidth = view_w * 4;
NovaHeight = view_h * 4;
view_set_wport(0, NovaWidth);
view_set_hport(0, NovaHeight);
application_surface_draw_enable(false);
display_set_gui_maximise(window_get_width() / NovaWidth, window_get_height() / NovaHeight);
surface_resize(application_surface, NovaWidth, NovaHeight);");
group.QueueReplace("gml_Object_oNovaScreen_Draw_64", "draw_surface_stretched(application_surface, 0, 0, NovaWidth, NovaHeight);");
group.QueueReplace("gml_Object_oNovaScreen_CleanUp_0", "global.NovaMenuInset = 0; display_set_gui_maximise(-1, -1); application_surface_draw_enable(true);");
foreach (var screen in new[] { "oTitle", "oMenu" }) {
    group.QueueAppend($"gml_Object_{screen}_Create_0", "instance_create_layer(0, 0, \"System\", oNovaScreen);");
}
group.QueueAppend("gml_Object_oLink_Create_0", File.ReadAllText(Path.Combine(patchDir, "src/gml/gameplay/sword.gml")));
group.QueueAppend("gml_Object_oLink_Create_0", "NovaCrystalHold = false; NovaCrystalTicks = 0;");
Edit("gml_Object_oLink_Step_0",
    "S = (ItemHolding == -4) ? ((Action[6] && !InDoorPassage) ? RunSpeed : WalkSpeed) : CarryingSpeed;",
    @"S = (ItemHolding == -4) ? ((Action[6] && !InDoorPassage) ? RunSpeed : WalkSpeed) : CarryingSpeed;
        // ALttP NTSC uses 16/24 for walking and 13/20 for carrying before collision resolution.
        if ((Action[0] || Action[1]) && (Action[2] || Action[3])) S = ItemHolding == -4 ? S * 2 / 3 : S * 13 / 20;");
// WallCollision also moves enemies and items. Only the player's two
// axis probes use this snap. Resolve all contacts from the same origin.
const string collisions = "gml_GlobalScript___Collision";
Edit(collisions, "function WallCollision(arg0, arg1, arg2, arg3)\n{", @"function WallCollision(arg0, arg1, arg2, arg3)
{
    var novaTravel = undefined;");
Edit(collisions, @"if (arg1 != 0)
                {
                    if (arg1 > 0)
                    {
                        x = (x - bbox_right) + WallInst.bbox_left;
                    }
                    else
                    {
                        x = (x + WallInst.bbox_right) - bbox_left;
                    }
                }
                if (arg2 != 0)
                {
                    if (arg2 > 0)
                    {
                        y = (y - bbox_bottom) + WallInst.bbox_top;
                    }
                    else
                    {
                        y = (y + WallInst.bbox_bottom) - bbox_top;
                    }
                }", @"
                var dx = sign(arg1);
                var dy = sign(arg2);
                var gap;
                if (dx > 0) gap = WallInst.bbox_left - bbox_right;
                else if (dx < 0) gap = bbox_left - WallInst.bbox_right;
                else if (dy > 0) gap = WallInst.bbox_top - bbox_bottom;
                else gap = bbox_top - WallInst.bbox_bottom;
                // gmRunner includes the last pixel in both bounding boxes.
                // Back off only when matching their edges still overlaps.
                if (place_meeting(x + dx * gap, y + dy * gap, WallInst)) gap--;
                gap = clamp(gap, -1, abs(arg1) + abs(arg2));
                if (novaTravel == undefined || gap < novaTravel) novaTravel = gap;");
Edit(collisions, "ds_list_destroy(WallList);\n    return Success;", @"
    if (novaTravel != undefined) {
        x += sign(arg1) * novaTravel;
        y += sign(arg2) * novaTravel;
    }
    ds_list_destroy(WallList);
    return Success;");
// The ceiling fill runs once per tile, so it must not use the call stack.
const string ceiling = "gml_GlobalScript___Dungeon_Draw_Ceiling";
if (Regex.Matches(Read(ceiling), @"\bDungeon_Draw_Ceiling\(").Count != 5) throw new Exception("Unexpected ceiling fill");
edits[ceiling] = File.ReadAllText(Path.Combine(patchDir, "src/gml/gameplay/ceiling.gml"));
// Feedback follows confirmed events. Attacks and blocked damage alone are silent.
Edit("gml_GlobalScript___Link", "HealthAdd(-_Damage);", @"
    var novaBeforeHit = global.Inventory_ItemData[17].Amount;
    HealthAdd(-_Damage);
    var novaLoss = novaBeforeHit - global.Inventory_ItemData[17].Amount;
    if (novaLoss > 0) global.NovaPulse(min(1, 0.45 + novaLoss * 0.25), 0.28);");
Edit("gml_GlobalScript___Link", "audio_play_sound(Sound_Shield, 1, false);",
    "audio_play_sound(Sound_Shield, 1, false); global.NovaPulse(0.08, 0.38);");
Edit("gml_GlobalScript___Link", "audio_play_sound(Music_Boss_Defeated, 1, false);",
    "audio_play_sound(Music_Boss_Defeated, 1, false); global.NovaPulse(1, 0.7);");
Edit("gml_GlobalScript___Treasures", "\n        audio_play_sound(Sound_ChestOpen, 1, false);",
    "\n        audio_play_sound(Sound_ChestOpen, 1, false); global.NovaPulse(0.45, 0.55);");
Edit("gml_Object_oGame_Step_1", "AltTabCheck();", "AltTabCheck(); global.NovaPulseTick();");
var linkCode = FlattenEnums(Read("gml_GlobalScript___Link"));
var facingStart = linkCode.IndexOf("function Facing_Check()\n{");
if (facingStart < 0) throw new Exception("Link facing function missing");
var facingEnd = linkCode.IndexOf("\nfunction CheckMoveAssist()", facingStart);
if (facingEnd < 0) throw new Exception("Link facing function boundary missing");
Edit("gml_GlobalScript___Link", linkCode.Substring(facingStart, facingEnd - facingStart), @"
function Facing_Check()
{
    if (MoveAssistDir != 0 || BounceBack || Action[9]) exit;
    // SNES keeps a facing included in the diagonal; otherwise the vertical direction wins.
    if ((Facing == 1 && vy < 0) || (Facing == 2 && vy > 0)
        || (Facing == 3 && vx < 0) || (Facing == 4 && vx > 0)) exit;
    if (vy < 0) Facing = 1;
    else if (vy > 0) Facing = 2;
    else if (vx < 0) Facing = 3;
    else if (vx > 0) Facing = 4;
}
");
using (var backports = JsonDocument.Parse(File.ReadAllText(Path.Combine(patchDir, "src/data/backports.json")))) {
    foreach (var fix in backports.RootElement.EnumerateArray()) {
        Edit(fix.GetProperty("code").GetString(), fix.GetProperty("anchor").GetString(), fix.GetProperty("replacement").GetString());
    }
}
Edit("gml_GlobalScript___input_config_verbs", "hud: input_binding_key(112)",
    "hud: input_binding_key(112), nova_bag_previous: input_binding_key(vk_pageup), nova_bag_next: input_binding_key(vk_pagedown), nova_confirm: input_binding_key(vk_control), nova_back: input_binding_key(vk_alt)");
Edit("gml_GlobalScript___input_config_verbs", "menu_input: [input_binding_gamepad_button(32778), input_binding_gamepad_button(32769)]", "menu_input: [input_binding_gamepad_button(gp_start), input_binding_gamepad_button(gp_face2)]");
Edit("gml_GlobalScript___input_config_verbs", "hud: input_binding_gamepad_button(32780)",
    "hud: input_binding_gamepad_button(32780), nova_bag_previous: input_binding_gamepad_button(gp_shoulderl), nova_bag_next: input_binding_gamepad_button(gp_shoulderr), nova_confirm: input_binding_gamepad_button(gp_face2), nova_back: input_binding_gamepad_button(gp_face1)");
Edit("gml_GlobalScript_input_profile_import", "    return _global.__players[arg2].__profile_import(arg0, arg1);", @"
    var profile = is_string(arg0) ? json_parse(arg0) : arg0;
    if (is_struct(profile) && (arg1 == ""gamepad"" || arg1 == ""keyboard"")) {
        var pad = arg1 == ""gamepad"";
        if (pad && variable_struct_exists(profile, ""menu_input"")) {
            var confirm = profile.menu_input;
            if (is_array(confirm) && array_length(confirm) == 2
                && is_struct(confirm[0]) && is_struct(confirm[1])
                && variable_struct_exists(confirm[0], ""__type"") && variable_struct_exists(confirm[0], ""__value"")
                && variable_struct_exists(confirm[1], ""__type"") && variable_struct_exists(confirm[1], ""__value"")
                && confirm[0].__type == ""gamepad button"" && confirm[0].__value == gp_start
                && confirm[1].__type == ""gamepad button"" && confirm[1].__value == gp_face1)
                confirm[1].__value = gp_face2;
        }
        // Menu Confirm and Back are fixed; profiles saved before them gain the defaults.
        var verbs = [""nova_bag_previous"", ""nova_bag_next"", ""nova_confirm"", ""nova_back""];
        var values = pad ? [gp_shoulderl, gp_shoulderr, gp_face2, gp_face1] : [vk_pageup, vk_pagedown, vk_control, vk_alt];
        for (var i = 0; i < 4; i++) {
            if (!variable_struct_exists(profile, verbs[i]))
                variable_struct_set(profile, verbs[i], [{__type: pad ? ""gamepad button"" : ""key"", __value: values[i]}, {}]);
        }
    }
    return _global.__players[arg2].__profile_import(profile, arg1);");
Edit("gml_GlobalScript___Input", "global.BindingVerbs[0] = [0, 1, 2, 3, 4, 5, 6, 7];",
    "global.BindingVerbs[0] = [0, 1, 2, 3, 4, 5, 6, 7, 12, 13];");
Edit("gml_GlobalScript___Input", "global.BindingVerbs[1] = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11];",
    "global.BindingVerbs[1] = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13];");
Edit("gml_GlobalScript___Input", "function GetInputVerbStr(arg0)\n{",
    "function GetInputVerbStr(arg0)\n{\n    if (arg0 == 12) return \"nova_bag_previous\";\n    if (arg0 == 13) return \"nova_bag_next\";");
edits["gml_GlobalScript___Input"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/input/controls.gml"));
edits["gml_GlobalScript___Input"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/input/rumble.gml"));
edits["gml_GlobalScript___Input"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/menus/options.gml"));
edits["gml_GlobalScript___Input"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/menus/pause.gml"));
ApplyContent();
ApplyArcade();
ApplyContextHints();
using (var corrections = JsonDocument.Parse(File.ReadAllText(Path.Combine(patchDir, "src/data/dungeon_fixes.json")))) {
    var statements = "";
    foreach (var fix in corrections.RootElement.EnumerateArray()) {
        var path = "Templates_Dungeon_Temp";
        foreach (var part in fix[0].EnumerateArray()) {
            if (part.ValueKind == JsonValueKind.Number) path += "[" + part.GetInt32() + "]";
            else {
                var member = part.GetString();
                if (!Regex.IsMatch(member, @"^[A-Za-z_][A-Za-z_0-9]*$")) throw new Exception("Invalid dungeon field");
                path += "." + member;
            }
        }
        statements += "    if (" + path + " != " + fix[1].GetInt32() + ") throw \"Dungeon patch source mismatch.\";\n";
        statements += "    " + path + " = " + fix[2].GetInt32() + ";\n";
    }
    var anchor = "    global.Templates_Dungeon = array_create(7);";
    Edit("gml_GlobalScript___Dungeon", anchor, statements + anchor);
}
var inventoryName = "gml_GlobalScript___Inventory";
var inventory = edits.ContainsKey(inventoryName) ? edits[inventoryName] : FlattenEnums(Read(inventoryName));
var additions = File.ReadAllText(Path.Combine(patchDir, "src/gml/inventory/inventory.gml"));
var functions = Regex.Matches(additions, @"(?m)^function (\w+)\(");
for (var i = 0; i < functions.Count; i++) {
    var name = functions[i].Groups[1].Value;
    var start = functions[i].Index;
    var end = i + 1 < functions.Count ? functions[i + 1].Index : additions.Length;
    var body = additions.Substring(start, end - start);
    var original = Regex.Match(inventory, @"(?ms)^function " + name + @"\(.*?(?=^function |\z)");
    if (original.Success) inventory = inventory.Substring(0, original.Index) + body + inventory.Substring(original.Index + original.Length);
    else inventory += "\n" + body.Replace("function " + name + "(", "global." + name + " = function(").TrimEnd() + ";\n";
}
edits[inventoryName] = inventory;
var candleArt = Data.Sprites.ByName("sHUD_Candle");
var candleSprite = new UndertaleSprite {
    Name = Data.Strings.MakeString("sNovaCandle"),
    Width = candleArt.Width, Height = candleArt.Height,
    OriginX = (int)candleArt.Width / 2, OriginY = (int)candleArt.Height - 1,
    MarginLeft = candleArt.MarginLeft, MarginRight = candleArt.MarginRight,
    MarginTop = candleArt.MarginTop, MarginBottom = candleArt.MarginBottom
};
foreach (var texture in candleArt.Textures) candleSprite.Textures.Add(new UndertaleSprite.TextureEntry { Texture = texture.Texture });
Data.Sprites.Add(candleSprite);
foreach (var spec in new[] { ("oNovaFoodBag", "sNovaFoodBag"), ("oNovaPendantBag", "sNovaPendantBag"), ("oNovaCandle", "sNovaCandle") }) {
    var bag = new UndertaleGameObject {
        Name = Data.Strings.MakeString(spec.Item1),
        Sprite = Data.Sprites.ByName(spec.Item2),
        ParentId = Data.GameObjects.ByName("oItem"),
        Visible = true
    };
    Data.GameObjects.Add(bag);
    group.QueueReplace("gml_Object_" + spec.Item1 + "_Create_0", "event_inherited(); ShadowOffsetY = -1; if (Class == 51) { image_index = 1; mask_index = sItem_Lamp; }");
}
group.QueueAppend("gml_Object_oInventory_Create_0", File.ReadAllText(Path.Combine(patchDir, "src/gml/inventory/inventory_ui.gml")));
group.QueueReplace("gml_Object_oInventory_Step_0", File.ReadAllText(Path.Combine(patchDir, "src/gml/inventory/inventory_step.gml")));
group.QueueReplace("gml_Object_oInventory_Draw_0", File.ReadAllText(Path.Combine(patchDir, "src/gml/inventory/inventory_draw.gml")));
group.QueueReplace("gml_Object_oInventory_Step_2", "if (Close) { Alpha -= AlphaSpeed; if (Alpha <= 0) instance_destroy(); }");
string GlobalInventoryCalls(string source) => Regex.Replace(source, @"(?<![.\w])Nova(GearSlot|BagRange|EmptyRange|EmptySlot|InventoryInit|InventoryMigrate|CandleInit)\(", "global.Nova$1(");
// The startup controller owns the scene; upstream windows remain only as bootstrap data.
edits["gml_Object_oMenu_Create_0"] += "\n" + File.ReadAllText(Path.Combine(patchDir, "src/gml/menus/adventure.gml"));
Edit("gml_Object_oMenu_Create_0", "audio_sound_gain(MenuMusic, 0.5, 0);", "audio_sound_gain(MenuMusic, 0, 0); audio_sound_gain(MenuMusic, 0.5, 350);");
var creditSource = Read("gml_Object_oCredits_Create_0");
var creditStart = creditSource.IndexOf("TextArray = [];");
var creditEnd = creditSource.IndexOf("TextArrayLen =", creditStart);
if (creditStart < 0 || creditEnd < 0) throw new Exception("Original credits boundary missing");
edits["gml_Object_oMenu_Create_0"] += "\n" + creditSource.Substring(creditStart, creditEnd - creditStart).Replace("TextArray", "NovaCredits");
edits["gml_Object_oMenu_Step_0"] = "AltTabCheck(); global.NovaPulseTick(); NovaAdventureStep(input_check_pressed(global.NovaCloseVerb()) || keyboard_check_pressed(vk_escape));";
edits["gml_Object_oMenu_Draw_0"] = "NovaAdventureDraw();";
edits["gml_Object_oMenuWin_Draw_0"] = "if (instance_exists(oMenu)) exit; draw_sprite_stretched(sprite_index, 0, x, y, W, H);";
Edit("gml_Object_oTitle_Step_0", "audio_stop_all();", @"
if (variable_global_exists(""NovaTitleFrame"") && surface_exists(global.NovaTitleFrame)) surface_free(global.NovaTitleFrame);
global.NovaTitleFrame = -1;
if (surface_exists(application_surface)) {
    global.NovaTitleFrame = surface_create(surface_get_width(application_surface), surface_get_height(application_surface));
    if (surface_exists(global.NovaTitleFrame)) surface_copy(global.NovaTitleFrame, 0, 0, application_surface);
}
if (audio_is_playing(Music)) audio_sound_gain(Music, 0, 350);
input_clear_momentary(true);");
group.QueueReplace("gml_Object_oTitle_Alarm_6", "alarm[6] = -1;");
group.QueueAppend("gml_Object_oMenu_CleanUp_0", "global.NovaPulseStop(); if (variable_global_exists(\"NovaTitleFrame\") && surface_exists(global.NovaTitleFrame)) surface_free(global.NovaTitleFrame);");
foreach (var edit in edits) group.QueueReplace(edit.Key, GlobalInventoryCalls(edit.Value));
group.Import();
Console.WriteLine("Dungeons of Infinity and Beyond patch compiled.");
