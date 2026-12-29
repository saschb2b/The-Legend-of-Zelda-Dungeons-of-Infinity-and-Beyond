# Change a model in Blender

For a quick look, open **Blender 4.2 or newer**, choose **File → Import → glTF 2.0** and pick a file in [game/models/](../game/models/).

| Folder | Files |
| --- | --- |
| [everywhere/](../game/models/everywhere/) | `chest.glb`, `golden-chest.glb`, `large-chest.glb`, `ribbon-chest.glb`, `green-present.glb`, `red-present.glb`, `torch.glb`, `spiked-block.glb`, `pot.glb`, `block.glb`, `fairy.glb`, `watcher.glb` |
| [village/](../game/models/village/) | `pegged-table.glb`, `waved-table.glb`, `shop-sign.glb` (ten signs), `three-legged-stool.glb`, `slab-table.glb`, `dark-table.glb`, `round-stool.glb`, `crate.glb`, `blue-bed.glb`, `open-bed.glb`, `low-bed.glb`, `wardrobe.glb`, `cabinet.glb`, `drawers.glb`, `long-drawers.glb`, `short-drawers.glb`, `till.glb`, `bookcase.glb`, `glass-case.glb`, `jar-shelf.glb`, `jug-shelf.glb`, `red-barrel.glb`, `old-barrel.glb`, `light-barrel.glb`, `trunk-table.glb`, `laid-trunk-table.glb` and `square-stool.glb` (take the waved table's place in the preview) |
| [fortress/](../game/models/fortress/) | `boar.glb`, `demon.glb`, `horned.glb`, `knight.glb`, `tusked.glb`, `wizard.glb` |
| [lanmola/](../game/models/lanmola/) | `tortoise.glb` also supplies the other shell finishes |
| [ruins/](../game/models/ruins/) | `owl.glb` |
| [temple/](../game/models/temple/) | `idol.glb` |

For the eleven carved figures, open the GLB directly or use the Blender script below
with a copy of the GLB and the palette beside it. Keep `body` and `body.light`, the
simpler mesh. Both sides are editable. The numbered carving materials choose tints
from the game's drawing. Blender shows a guide colour for each slot.
The `view-` marks preserve the drawing order on the original. After a normal Blender
export the game estimates shading and order from the changed mesh. Rebuild the pack
to try a changed carving in its room. The live chest preview covers the chest family.

## Try a taller lid

**1. Open the room.** Live preview needs a **workshop build** of the game. The regular download lacks this room. Run commands from the repository root. On Linux, [install the build tools](../CONTRIBUTING.md#from-a-fresh-copy-to-a-picture) first.

```sh
python3 tools/beyond.py build
build/beyond --additions build/stage/beyond.pack --workshop build/edit chest .build/shared/original
```

On macOS or Windows, ask for a workshop build. Put `beyond` (Windows `beyond.exe`) and its matching `beyond.pack` in `build/`. Copy your `zeldadoi.port` into `build/original/`.

```text
# macOS
build/beyond --additions build/beyond.pack --workshop build/edit chest build/original
# Windows PowerShell
.\build\beyond.exe --additions build/beyond.pack --workshop build/edit chest build/original
```

**2. Leave the game running.** Once `build/edit/chest.glb` appears, open a second terminal at the repository root. Adjust Blender’s path as needed.

```text
# Linux
blender --factory-startup --disable-autoexec --python engine/tools/blender/workshop.py -- build/edit/chest.glb
# macOS
/Applications/Blender.app/Contents/MacOS/Blender --factory-startup --disable-autoexec --python engine/tools/blender/workshop.py -- build/edit/chest.glb
# Windows PowerShell
& "C:\Program Files\Blender Foundation\Blender 4.2\blender.exe" --factory-startup --disable-autoexec --python engine/tools/blender/workshop.py -- build/edit/chest.glb
```

For another model, change `chest` in both commands. The game keeps your edits in `build/edit/`.

**3. Select `lid` in Object Mode.** Press **S**, **Z**, type **1.2** and press **Enter**. Click **Save to the game** at the top left of the 3D Viewport. The game checks every second. **← / →** turn the model. **F6** changes the camera, **F7** the detail and **F8** the hour.

The room and the close-up use the same detail. Scaling the lid in Object Mode keeps
the original finish and scales the matching hidden lid too, unless you scale it
separately. On reopening, the new size is in the mesh. Its scale starts at one.
Each visible point stays joined across material seams. The drawing is a local guide
and stays out of the GLB.

## What to keep

- Keep names and origins. The `body` stays still, the `lid` turns around the `hinge` empty, and the `lock`, `left-grip` and `right-grip` swing. Keep the `light` empty at the opening.
- The wall tile, push block, treasure block and fire bar share `block.glb`. The `body` and `body.light` meshes keep the same UVs on each drawing. The `foot` empty places the shadow. The fire bar’s moving flames stay in the room.
- The stationary and moving spike blocks use `spiked-block.glb`. The twelve blades are separate parts. `foot` places the shadow.
- In the torch, move the `flame` empty with the cup and `foot` with the base. The UV map picks pixels from the torch drawing, which stays on your computer.
- Each bed has three sets of bedding. Keep `quilt 1` with `pillow 1`, and the same for 2 and 3. The low bed has one bolster. The workshop shows the first set. In Blender, hide the first quilt and pillow to try the other sets.
- The wardrobe and cabinet doors turn at their hinge pins. Keep the four fronts of the tall chest named `drawer 1` through `drawer 4`, from the top down. Include the pull with each front. The room can leave one of them open by one pixel. The `cornice` also carries the two front posts.
- The bookcase, glass case and two shelves of pottery each have three arrangements. Edit one numbered set at a time. On the bookcase the three parts ending in the same number go together, from `bottom books 1` to `top books 1`. The unnumbered boards stay in place.
- The barrels and the three pieces cut from a trunk have three shapes apiece. Keep the parts with the same number together. The first uses `body`, the others use `body 2` and `body 3`. The candle stays on the table and the game adds the meal.
- On the round stool, keep the `split` pivot at the centre of the seat. The game turns that mark for each stool. On the crate, `body` goes behind the contents and the six boards named `slat 1` through `slat 6` vary in colour. The kitchen supplies the meal on the dark table. The workshop previews the empty furniture.
- For shape changes and modifiers, edit the hidden `.light` parts too for Low and Medium detail. Choose materials by name from [game/models/palette.json](../game/models/palette.json).
- Save one GLB without pictures, up to **4 MiB** and **24,000 triangles** including variants and modifiers. Above that count Blender warns “Reduce the number of triangles before saving.” The game explains rejected files and keeps the last good model.
- Green means the **visible** triangles fit this view. The limit is 10% above the higher of the original count and the allowance (500 full or 160 light for small objects). Orange means simplify the shape or follow the message.

[Discuss a new look first](../CONTRIBUTING.md#what-needs-a-word-before). Copy the edited GLB back into `game/models/` at its original path and commit it. Attach before and after pictures to the pull request. Keep the drawing and `.blend` private. No copies from other games, other people’s models or generated pictures.

## Shape a clay pot

Open `pot.glb` with the workshop script. All pots use this one shape.
The game turns each pot to show a different tooth of its belt. Blender and the
large inspection view show the bands in guide colours. Watch the room for the teeth and gleam.

1. Choose **Profile** in the Outliner and use front view (Numpad 1).
   In Edit Mode move a point along X with **G X**. Try widening the foot by 0.3.
   The 29 points run from the foot over the gold lip and down to the inside floor.
   Leave the last point on the axis. Keep the inner wall inside with at least
   a quarter pixel of clay between it and the belly.
2. To resize the whole pot, select **body** in Object Mode. Use **S Shift Z**
   for width or **S Z** for height. Keep the belly 10–15 game pixels across
   and the lip 8.4–12.6 high. Keep the foot on the floor.
3. Choose **Save to the game**. The room shows the new contour. Both detail
   levels, the belt, the pivot for throwing and the pieces follow it. Reopen
   the GLB to see the fitted rings in Blender. Leave the meshes and UVs intact.
   A regular glTF export loses the profile.

For a separate check, `python3 tools/beyond.py model out everywhere/pot` copies
the complete model into `build/models/everywhere/pot/1/`. Edit that copy and
run `python3 tools/beyond.py model check everywhere/pot`. It checks the closed
wall, dimensions and fit of both meshes. A bad save leaves the last good pot
in the room. Send only `pot.glb`.

## Check a body built in code

Use `python3 tools/beyond.py model out village/cabinet` to capture a catalogue state.
The command lists its states. Add `--state 2` to select the second one. The GLB and
preview palette go in `build/models/village/cabinet/1/` for the first state.
Copy them before editing. A successful export replaces that state's copy.

Use `python3 tools/beyond.py model check village/cabinet` to compare that GLB with
the builder. It checks ordered corners, materials, drawing coordinates, marks and pivots
and compares isolated catalogue pictures for both cameras at all four qualities.
The GLB holds the two views and their lighter meshes. No drawing travels with it.
An ordinary Blender export drops the comparison data. Keep the original capture.
Check placement, shadows, animation and lighting in a room when connecting the model
to the game. Growing plants and bodies over 24,000 face pairs need smaller pieces first.
