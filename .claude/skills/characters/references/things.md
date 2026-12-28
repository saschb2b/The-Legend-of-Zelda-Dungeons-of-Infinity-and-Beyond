# Things worn and carried, weapons

## Rules

1. **Each character has one place of their own** for what they carry, and shares it with nobody. A hat, a door on the back, a knot of hair. Never the belt with pouches that everybody has.
2. **Every thing is fastened**, and one sees by what: stuck behind a band, tied, riveted, in a sleeve of leather. Nothing dangles from a rod, nothing floats beside the hip.
3. **Every thing has a use** in this person's day, and shows where hands touch it.
4. One kind of thing at that place, not a collection: a pair of scissors beside the tapers on a hat were two loose rings from above (here). One or two things in all, after the shape, the proportions and the colours are right ([Unity](https://unity.com/blog/design-recognizable-video-game-characters)). One large thing that changes the outline is worth more than ten small ones; Nomura thinks of such traits first, for example something long on somebody's back ([NBC](https://www.nbcnews.com/tech/tech-news/final-fantasy-xvs-director-art-modern-setting-crazy-hair-flna6c10312260)).
5. In a cast check for doubles before you build ([Inverse](https://www.inverse.com/gaming/neo-twewy-tetsuya-nomura-character-design-interview)).

## Hats and what sits on a head

- **It goes round the skull, it does not lie on it.** Begin with the bald head and lay the rim round it: in front above the ridge of the brows, at the sides above where the ears begin ([Clip Studio](https://www.clipstudio.net/oekaki/archives/169959)), behind below the widest part of the head, so that it holds. Ours lay an eighth of a head too high, with a quarter of the skull's radius of air in front and at both sides: "one could still pat it down".
- **Only a little larger than the head** ([ATAM Academy](https://atam-academy.com/blog/45366/)): 5 to 15 % of the skull's radius, which is the hair, pressed flat. `hat_fit.py` measures it.
- The crown is as high as what is left of the skull above the rim. A hat that sinks in gets a taller crown, or the skull comes through.
- Hair above the rim is cut away. Below it comes out *fuller* than without a hat: a fringe over the brow, a lock at each temple. That is what tells the eye that the hat presses.
- **A large hat and a free face**, as witches in anime have it: worn on the back of the head, the rim at the hairline in front and low behind (ours leans back 25 degrees). The brim then stands behind the face like a plate and frames it, instead of being a roof over it. Turn it up behind, where it would knock at the back.
- A crown needs planes: a top, an edge, a side. From above a dome looks like an egg, and a drum that is open inside like a pot (here, both). A flat top with one pressed crease around it, as real hats have, reads at once.
- **The outline has to say "hat" from every side**, above all from behind and above, where the player sees it most. If the brim is cut open for the face, cut it straight across, from temple to temple, and round the corners. Ours had a deep bite instead: from the front it was a frame, from behind its two points were the horns of a bull.
- Test both eyes from the game's camera in every pose. If one of them is cut by band or brim, lean the hat further back before you lift it.

**In this order**, each step with one quick picture of the head alone (`head_show.py`):

1. The bald head and the rim as one line around it: at the hairline, above the ears, below the back of the head. Lean the line, 20 to 25 degrees back for a large hat.
2. The crown over it: as wide as the skull and a finger of hair, as high as the skull that is left and a little more.
3. Measure (`hat_fit.py`). Ours went from this to that, and only the second one sat:

| | Rim, seen from the middle of the skull | Room around the skull |
| --- | --- | --- |
| Before | in front .83 of the skull's radius up | about .25 in front and at both sides |
| After | in front .78, at the sides .5 to .6, behind .39 | .13 to .21 |

4. The brim, first as a black shape from behind and above, then from the front.
5. Hair: gone above the rim, fuller below it, one lock at each temple.
6. What is stuck on it, last. Then both eyes and both ears in every pose, and in the smallest picture the game draws.

## Weapons and shields

- Read at one glance and still part of the character ([Valve, Dota 2](https://help.steampowered.com/en/faqs/view/0688-7692-4D5A-1935)). Large, but not longer than its bearer is high.
- A blade has two planes and a ground edge; the shine is broken where it was hit. Groove, chips, a tip coloured by fire: three marks, not ten.
- **Begin with what the name, the trade and the temper say**, and ask the people who know the character what the name means to them, before any variant is built (here: six finished levels of a hook were made before anybody asked whether it was the right weapon).
- Take the craft, not a picture: how is such a blade forged, ground, hafted, kept? Each of these steps leaves a mark one can show. A Japanese knife, for example, has a ridge between the flat and the ground bevel, a heel that drops below the grip, an eight-sided grip pushed onto the tang with a collar, and a back that may stay black and scaly from the forge or show the dents of the hammer ([parts](https://sharpedgeshop.com/blogs/learn/parts-of-japanese-kitchen-knife), [finishes](https://knifewear.com/blogs/articles/a-beginners-guide-to-japanese-knife-finishes-kurouchi-damascus-and-more), excerpts).
- A grip fills the hand; behind it a pommel, in front of it something that stops the hand.
- A shield has a front, an edge, a back and a hold; nothing of the arm comes through it, in any pose.
- **One hero per thing:** on her shield the flame is the brightest place, so there is a dark ring around it, and the plates are quiet.

## Materials

- Metal: hard steps, narrow shine. Cloth and skin: no shine. Leather: a dull one at edges.
- Wear sits where things rub: edges, corners, where hands go. Soot lies above a flame.

## Checks

| View | Question |
| --- | --- |
| Black shape | Does it still say who this is without the things? With only one of them? |
| The game's camera | Do things cover the face, the hands or the way they look? |
| Front and side, `hat_fit.py` | Could one still pat the hat down? No side has more than about .2 of room |
| Behind and above, in black | Is it a hat? Two points read as horns, two round lobes as the ears of a bear |
| Side | What holds it? Point at it |
| In the swing | **Does the sharp edge lead?** Write down which way the blade moves at this moment, then look which side is ground. What swings, what stays, what gets in the way? |
