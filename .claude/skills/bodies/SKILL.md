---
name: bodies
description: Build or rebuild a solid thing of the HD-2D view as a modern version of its drawing with a clean, light mesh, from pots, chests and furniture to statues, houses and the walls of a room, in our kit in C++ or with a script for Blender. Use it for every wish like "make a model of X", "X has too many triangles", "X leans, looks clumsy, plain, broken or open", for parts that stick out, hover or flicker, and before changing a function that builds bodies.
---

# Build a body

Read [BODIES.md](../../../engine/docs/BODIES.md) once, whole. The form decides, then comes its surface.

## 1. What does the drawing mean?

- Every body has a reading with `**Is:**`, `**Form:**` and `**Sure:**`: what it is, which tones are light, shade, gap, paint. If there is none, write it first. White is nearly always light, never painted.
- `python3 tools/beyond.py bodies --learned` says what others found out.
- `python3 tools/beyond.py bodies --plan NAME` writes a sheet. Fill in every blank.

## 2. The form

Today's is given: `bodies --form NAME --today`. Only its surface is made anew, and nobody sees a difference.

If it leans (`bodies --leaning NAME` shows it from the side), or the reading says that it shows something else, change it, in today's functions: they are the sculpture. Here no limit counts.

**It stands as the real thing would in a room:** front upright, top level, back closed, one form for every eye. Seen from above it needs height, no lean: a point moved along the line of sight stays where it is in that picture.

| Form | Built with |
| --- | --- |
| Turned around an axis: pots, bowls, wheels, columns | a profile, `ShapeMaker::turn` |
| Straight edges: chests, tables, doors, houses | plain volumes with their bevels, `Modeller`, `ShapeMaker` |
| Grown or carved: skulls, beasts, masks, drapery | functions that say how deep it is at each place, or a sculpture in Blender |

No model, texture or add-on from elsewhere, and nothing generated. At its best, `bodies --form NAME --because "what was wrong"` freezes it as the measure.

## 3. The surface, in rounds

`python3 tools/beyond.py bodies NAME --mesh` compiles, measures both levels, and lays before, form and now beside each other. **Pink is what one saw before and does not see any more.** Look there first.

1. **Near:** you say where the corners lie, the form says how deep, which way they look and how much light they get.
2. **Far:** the near one with every second line and without what is smaller than a pixel.
3. **Skin** for all that is smaller than a pixel.

One change, one round. Mend the largest number first, in the function that makes the fault. Write no checks of your own and change no limit. Ask the installed Blender what it can, not your memory.

## 4. In the game

Look at it where it stands: 1280x960 in High, 640x480 in Low, behind Link, by day, in the dark, and in his hands if he can lift it. Does light run over it, does an edge flicker? Then all other bodies that the changed function builds: `python3 tools/beyond.py bodies --base REF`.

## 5. Somebody else compares

`python3 tools/beyond.py bodies --blind NAME` makes sheets that do not say which one is new. Another agent answers, best of another model, for the views from above and from behind Link. A new form has to win one and lose neither. If not, the old one stays.

## 6. Done

`python3 tools/beyond.py bodies --done NAME "what the next one should know"` says what is missing, or enters it. A limit that cannot be kept needs `--because "why"`. Nothing excuses a body that is poorer than before, or of which one sees more than 3 % only because it is drawn later.
