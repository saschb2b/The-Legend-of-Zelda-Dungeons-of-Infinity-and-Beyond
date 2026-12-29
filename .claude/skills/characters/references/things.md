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
- **What leans back for the front is a plate from behind.** It hid nape, shoulders and plait: a disc with legs, and behind her is where the near camera stands. A figure has to look good from the back and from above, too ([Kreafolk](https://kreafolk.com/blogs/articles/character-design-360-how-to-create-a-quality-3d-character-from-all-angles)). Nobody needs the face there, so she bows her head for an eye behind her, by about as much as the hat leans, and band, crown and nape are back.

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

## A load

1. **It stands on something made for it.** The porters of London's fish market wore hats with a hard, flat top for their boxes ([London Museum](https://www.londonmuseum.org.uk/collections/v/object-88471/hat-work-uniform-hat/)), and all over the world a ring of cloth or leaves lies between head and load ([Boston University](https://www.bu.edu/articles/2024/how-people-carry-heavy-loads-on-their-heads)). So who wears a flat hat carries on it, and short arms are long enough.
2. **Level where it stands, upright below it**: back and neck straight, quick feet, hardly any bounce. On a bent back it looks as if it fell.
3. **Set it down with both hands, then let go.** A hand at each side of the brim just behind the ears leaves the face free and the fingers visible from behind. Once the weight is on the crown the hips and the free arms answer each step. The hands come back for the throw.
4. **Fit the hollow to the foot.** Watch the bottom edge of the load from the side. The fold must come up in front of it. Follow the centre of the hollow through a step and a turn, including when the camera turns. Leave the crown level even if the empty hat tips to show the face.
5. Look at it **in the game**, with the thing on it, from the front, both sides, behind and above. The figure alone shows none of this.
6. **Follow one painted mark through a turn.** It goes round with the head. Watch the hands leave and come back one picture at a time. The fold closes over several pictures as the load leaves. With the face hidden, check the eight directions from above by the plait, lamp and arms.

## Weapons and shields

- Read at one glance and still part of the character ([Valve, Dota 2](https://help.steampowered.com/en/faqs/view/0688-7692-4D5A-1935)). Large, but not longer than its bearer is high.
- A blade has two planes and a ground edge; the shine is broken where it was hit. Groove, chips, a tip coloured by fire: three marks, not ten.
- **Begin with what the name, the trade and the temper say**, and ask the people who know the character what the name means to them, before any variant is built (here: six finished levels of a hook were made before anybody asked whether it was the right weapon).
- Take the craft, not a picture: how is such a blade forged, ground, hafted, kept? Each of these steps leaves a mark one can show. A Japanese knife, for example, has a ridge between the flat and the ground bevel, a heel that drops below the grip, an eight-sided grip pushed onto the tang with a collar, and a back that may stay black and scaly from the forge or show the dents of the hammer ([parts](https://sharpedgeshop.com/blogs/learn/parts-of-japanese-kitchen-knife), [finishes](https://knifewear.com/blogs/articles/a-beginners-guide-to-japanese-knife-finishes-kurouchi-damascus-and-more), excerpts).
- A grip fills the hand; behind it a pommel, in front of it something that stops the hand.
- A shield has a front, an edge, a back and a hold; nothing of the arm comes through it, in any pose.
- **One hero per thing:** on her shield the flame is the brightest place, so there is a dark ring around it, and the plates are quiet.

## Sheaths, and whatever hangs on a body

"It looks like it's floating mid-air and really wobbly." It was 13 pixels long, stuck out 42 degrees below level, touched her with its first third and had up to 8 pixels of air under the rest. How people have really worn long blades:

| Who | How it hangs | What we take |
| --- | --- | --- |
| Later Japanese swords ([Toyama Ryu](https://toyamaryu.org/WearingKatana.htm), [Koubo](https://koubo.jp/article/10056)) | Pushed between the layers of a sash that is wound three times, edge up; a knob above the sash and a cord hold it, the left hand lies at its mouth | Cloth on both sides holds it. Edge up. The other hand knows where its mouth is |
| Older ones ([Clip Studio](https://www.clipstudio.net/oekaki/archives/151803)) | On two cords from a belt, edge down | Two points, never one |
| Swords in Europe ([myArmoury](https://myarmoury.com/talk/viewtopic.1384.html)) | On one ring it swings with every step and trips its bearer; two straps of different length hold it at an angle | The straps make the angle, so one has to see them |
| Games ([Blender Artists](https://blenderartists.org/t/have-you-seen-my-scabbard-the-missing-scabbard-in-video-games/1138295)) | Many leave it out. It has to turn where it is fastened | It is a bone at the upper strap |

Tried side by side: through the sash at 45 degrees (sticks out behind), across the small of the back (sticks out on both sides), along hip and thigh. The last one is hers.

1. **It lies along what carries it**: broad side to the body, its line the line of the thigh (here 63 degrees below level). `side_fit.py` says how much air there is: none for the first three quarters.
2. **Two straps**, from the belt around it, a hand's breadth apart.
3. **It presses the cloth.** The coat lies flat under it and stands off beside it. Without that it lies on a bell of cloth, and nothing holds it.
4. Cloth and sheath hang on the same bone there, or one swings through the other.
5. **A blade as long as she is may be shorter while it is put away** (here .8) and grows in the first moment of the draw, where nobody sees it.
6. Look at it standing, running, in the blow and from behind: does the leg come through, does the tip go into the floor?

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
| Side, `side_fit.py` | What holds it? Point at both straps. How much air is under it? |
| In the swing | **Does the sharp edge lead?** Write down which way the blade moves at this moment, then look which side is ground. What swings, what stays, what gets in the way? |
