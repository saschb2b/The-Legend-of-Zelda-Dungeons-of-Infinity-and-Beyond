using System;
using System.IO;
using UndertaleModLib.Compiler;
using UndertaleModLib.Models;
// Adds the staging object of tools/patch/stage.gml to a patched game. For tools/patch/doi.py only, never for a release.
Data.SetGMS2Version(2024, 6);
Data.FORM.FUNC.CodeLocals ??= new UndertaleModLib.UndertaleSimpleList<UndertaleCodeLocals>();
var group = new CodeImportGroup(Data) { AutoCreateAssets = true };
group.QueueReplace("gml_Object_oNovaStage_Create_0", File.ReadAllText(Path.Combine(Directory.GetCurrentDirectory(), "tools/patch/stage.gml")));
group.QueueReplace("gml_Object_oNovaStage_Step_1", "Frame++;");
group.QueueReplace("gml_Object_oNovaStage_Step_2", "RunDue();");
// The first room creates it, so its frame count starts with the player's.
group.QueueAppend("gml_Object_oInit_Create_0", "if (!instance_exists(oNovaStage)) instance_create_depth(0, 0, -100000, oNovaStage);");
group.Import();
Console.WriteLine("NOVA STAGE COMPILED");
