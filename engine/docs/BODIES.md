# Bodies: how a solid thing is built

Everything in the HD-2D view that is neither a person nor an animal nor an enemy is a body: a pot, a door, a statue, a house, the walls of a room. This is how one is made. The skill `bodies` leads through the work, the key `bodies` of the guide shows what there is already, and [VIEW.md](VIEW.md) has the light, the skins and what belongs to single things.

**The design is the game's, the making is ours.** Outline, proportions, main colours, pattern and ornament are those of the original drawing. The question is always: how would this thing look in a version of today? Whoever knows the game knows it at first sight, also in a picture as small as a stamp, and sees more in it than before.

1. **The form decides.** First it is right and beautiful, then it gets a clean surface. The surface may not change what one sees.
2. **What is there is the least.** Nothing replaces a body that loses anything against it.
3. **Nobody builds pixels.** We build what they mean.

In December 2026 the first clean bodies were built the other way round, triangles first. They were light and closed, and a skull with a brow, cheekbones and teeth had become a gold mask with white fields. The owner: "We cannot allow that."

## What a drawing means

A thing has 16 to 32 pixels and a handful of colours that it shares with many others. So one colour says several things:

| In the drawing | It nearly always is |
| --- | --- |
| white or the lightest tone, on what stands out, in the same rows on different materials | light on something smooth. It says two things: here it bulges, and it shines |
| the middle tone | the thing itself, its only colour |
| a darker tone, often of another hue: brown on gold, violet on grey | shade, where the form turns away or lies under something |
| nearly black | the outline, a gap between two parts, a groove, a hole |
| one light row above a darker field | an edge, so there is a step |

**Light and shade are never painted on a body.** The form catches the light, and its matter says how it shines (`matter.h`; VIEW.md, *Pots are glazed*). Paint is what keeps its place when the thing is turned, opened or seen in another palette, and what somebody would really have painted. Each body has a page that says all this for it, its *reading*: `readings/AREA-NAME.md` beside this file. Who builds, builds from that and not from the pixels. If there is none, write it, in 100 to 200 words: what it **is**, what each of its **colours** means and where, its **form** in the order in which one notices it, so that somebody who cannot see the drawing could sketch it, what it is **made** of and how that shines, two or three ideas for a **modern** one, and how **sure** that is. Three of its paragraphs begin with `**Is:**`, `**Form:**` and `**Sure:**`, and a test refuses a page without them (`python3 -m unittest tests.host.test_body_work`). A guess says that it is one. `readings/floor-NUMBER.md` does the same for the ground and the walls of a floor. A page belongs to whoever changes the body, in the same commit. What is wrong with a body of today ages, so it stands in two lists beside the pages, and whoever has mended one takes its row out: [LIGHT.md](readings/LIGHT.md) for light and shade that are painted on, [OTHER.md](readings/OTHER.md) for bodies that are another thing than what is drawn. What helps if a colour is not clear:

- The same height on different materials is light, and light sits on what stands out, on both sides alike.
- What is a thing of its own has its own dark edge. A white pixel with a dark one under it is a stud with light on it.
- In another palette light stays white and paint changes. When it opens, turns or breaks, paint moves with it and light does not.
- Would anybody make it like that? Nobody paints white stripes on a skull.

## It stands upright

**A body stands in the room as the real thing would stand there:** its front upright, its top level, its back closed, its foot flat on the floor. What lies lies flat. What hangs on a wall has its back on that wall and leans as far as it does, no further, and its bowls and shelves are level. There is one form for every eye.

It is tempting to lean it back. The camera of the game looks down so steeply, 56 degrees, that it sees 0.83 of the depth of a floor and only 0.56 of the height of an upright front. So many older statues lie in the plane of their drawing. From above they look right, from the side they are a ramp, and the light on them never quite fits. They need not lean, because **a point that is moved along the line of sight keeps its place in the picture from above.** So a body that stands upright and is higher makes the same picture. Height does what the lean did, and everything else is right as well: the eye behind Link, the light, the shadow.

- A drawing shows the top of a thing and its front, one above the other. The reading says which rows are which, or [UPRIGHT.md](readings/UPRIGHT.md) does. The rows of a top lie level and stay as deep as they are drawn. Those of a front stand, and each is `kPropRise` pixels of the game high (`props.h`).
- Nobody writes that number into a body, or a lean.
- Nothing before a wall rises above that wall, unless it is drawn so. If it would, more of its rows are top.
- An upright front gets less light from above than one that leans. Its upper edge is bright and its face calmer, and that makes it plastic. If it goes dull, that is a question for its matter and no reason to lean.
- What slopes in a real room may slope here: a stair, a roof, a bed, a boulder. Somebody says why: `python3 tools/beyond.py bodies --leaning NAME --because "why"`.

`python3 tools/beyond.py bodies --leaning` lists all that do not stand yet, the worst first, with pictures from the side. It measures what holds a body, so no trim, no relief and nothing that gets narrower to an end. It measures what an eye sees that goes around it, and what the game draws for its own camera, because some bodies still have two forms. A slope counts if it carries a good part of the form. Bevels, cheeks, brows and a forehead are sculpture and may lean as they like. What bends or gets narrower while it leans no number finds, like the crown of a fir: look at it from the side.

## The way

1. **Reading,** then a plan: what of today's body stays, counted, and at least two things that get better.
2. **The form. Today's is given, until a new one has beaten it.** On 27 December 2026 somebody judged nine bodies with a new form and did not know which one was new. Three won, one only in part, and five lost, although those were cleaner. What had gone: menace and ornament, and the one bright edge, because light lay flat everywhere. What had come: facets and thin parts in the small picture, and parts like straps, balloons or the ends of pipes. The light of its material did more for a skull and a chest than any new form.
   - So normally only the shell is made anew (`bodies --form NAME --today`). Afterwards nobody can tell the two apart, except that the new one has no faults.
   - Where the reading says that today's shows something else than the drawing, a new one is tried, from the functions of today's body and never from an empty page. No limit counts there, only the picture. Then it is frozen as the measure (`--form NAME --because "what was wrong"`).
3. **The near surface.** The same functions, sampled in another way: the maker says where the corners lie, along the rim of a socket, the ridge of a brow, the edge of a band, with wide fields where it is flat. The function says how deep each one lies, which way it looks and how much light it gets.
4. **The far surface:** the near one with every second line and without what is smaller than a pixel there. It is no second design.
5. **In its room,** near, far, from behind the hero, by day and in the dark.
6. **Somebody else compares** and does not know which one is new. A new form has to win from above, large and small, or in front of it, from behind Link, and it may lose in neither. If it does not, today's stays, and what is wrong with it is mended one by one.

## Its size

| Where | One pixel of the game is | Level |
| --- | --- | --- |
| 640x480, Low and Medium | 2.1 pixels | far |
| 1080p, High and Best | 4.8 | near |
| a 4K television | 9.6 | near |
| behind Link at 1080p | about 12 | near |

What is narrower than a pixel in the level that you build is no form. It belongs into the skin: a tone, a bump, a line. A round thing with a radius of r pixels on the screen gets 3.14 / √(0.7 / r) sides, then none is off by more than a third of a pixel. For a pot these are 14 in the far level and 20 in the near one.

## A clean surface

The camera of the game has no depth buffer. The faces of a body are sorted once, for an eye in the south, so whatever runs through something else is drawn wrong there, and whatever lies on something else flickers. Older bodies help themselves with that order: teeth that lie inside a mask are drawn after it. Behind Link there is a depth buffer, and there they are gone. So at most 3 % of a picture may be made like that, and no reason excuses more. Weak handhelds work on corners and not on pixels, light breaks on slivers, and an eye can go around a body (`all_around.h`).

1. **One piece of material is one shell.** An iron band around a lid is a step in the lid's own profile, with its dark groove on both sides, not a hoop laid over it. What is a piece of its own (a stud, a jar on a shelf, a wheel) is a closed shell and rests on the other with a face. Where both touch for good, neither has a face.
2. **Nothing runs through anything.** Two forms share the line on which they meet, or one ends on the surface of the other. Ask that one for its face, do not type the same number twice.
3. **No overhang.** A part ends where what carries it ends. It reaches out only where the drawing shows that (eaves, the top of a table, the rim of a lid), with a closed underside and something that holds it. No end is open, nothing hovers.
4. **Edges follow the form.** Rings around openings, necks and limbs, lines along ridges and creases. One half is built, the other is its mirror. No star of triangles around one point: a round lid of N corners is N/2 - 1 strips, the pole of a ball four small faces.
5. **Spend where light breaks, save where nobody looks.** Edges, steps, gaps, studs, teeth, fingers and faces get what they need. Slivers, flat fields, buried parts, undersides on the floor and backs against a wall get nothing.
6. **What is straight stays in one piece.** If light, skin or the order of drawing needs a cut in a flat field, a comment says which of them.
7. **An edge that catches light** is one narrow face whose corners look the way of the large faces beside it, weighted by their size. So three flat faces look like one round edge. Where that face would be narrower than a pixel in its level, the edge is hard.
8. **No automatic reduction as a last step:** no line in its result follows the form. **What repeats is built once,** with other numbers.

## The limits

They are there against waste and not against form. A form that needs more gets more, with a reason that is written down. Nobody is praised for staying far below them.

| | Near | Far |
| --- | --- | --- |
| **lost of the detail that the camera of the game saw before** | 15 % | 15 % |
| its outline for that camera has moved | 1 pixel of the game | |
| triangles that one sees for each pixel of the game that it covers | 2.5 | 0.5 |
| all of its triangles | | half of the near level |
| a small thing, under 300 pixels of the game, may have in any case | 500 | 160 |
| smaller than 10 pixels, near at 1080p, far at 640x480 (not for small things) | 15 % | 25 % |
| thinner than a pixel at 640x480 (small things: 20 %) | 5 % | 8 % |
| never seen, from wherever one looks | 2 % | 2 % |
| faces that run through others | 0, at most 2 % | the same |
| faces that lie on others, more than ten in one corner, parts in the air | 0 | 0 |
| could be one face with their neighbour | 3 % | 3 % |
| without an area: a face with three corners | 5 % | 5 % |
| only seen because it is drawn later, whatever the reason | 3 % | 3 % |
| leans back or forward, on a wall further than that | 5 degrees | 5 degrees |

The makers of the chips ask for ten pixels and more for a triangle, for even ones, and for no part that is never seen ([Arm](https://developer.arm.com/documentation/101897/latest/), [Android](https://developer.android.com/games/optimize/geometry)). On 26 December 2026 all 365 kinds were measured for the first time: 46 of 100 triangles that one saw were too small, 12 were never seen from anywhere, 15 of 100 faces ran through others, and 128 kinds owed more than 3 % of their picture to the order of drawing.

**With what was before a body is only compared through the camera of the game.** One that stands makes the same picture there as one that leans, and another one from the side and from behind, however good it is. There no number counts: an eye decides, with the sheet of `--mesh` and the view from behind Link in that of `--blind`.

`python3 tools/beyond.py bodies NAME --mesh` measures all of this. A small test keeps it: what is above a limit today is in `engine/tests/known_meshes.h`, and those numbers only fall. What the makers of the others found out is in `engine/tests/bodies_learned.jsonl`, and `--learned` tells it.

## Who compares

Somebody else, from pictures alone, without knowing which one is new. Agents that judge their own pictures find next to nothing, and a program that somebody writes to check their own work repeats their own mistake. So the numbers come from one tool for all, and the look from another pair of eyes, best from another model.

1. In which does one know the thing at once, also in the smallest picture?
2. Which one is the better modern version of what the drawing means? Count what each of them shows: is anything missing in one that the other has?
3. In which does light lie better on edges and round parts? Is light painted anywhere? Does any face look broken, or like a facet where it should be round?
4. Is anything open, cut off, in the air, sticking out, or lying in something else? In which?
5. Which one belongs into the game, as its camera sees it from above?
6. Which one for somebody who stands in front of it, behind Link? There it has to stand like the real thing.
