# Head, face, hair

This page builds the head. What makes its face warm and alive is in [a living face](face-life.md): read both before you touch eyes, brows or mouth.

Numbers are parts of the head's height, from the chin (0) to the crown (1). "Here" means learned in this game, at our own cost.

## Build

1. **Masses first:** a skull that is as deep as it is high, the face as a mask in front of it, the jaw as a wedge that hangs between the ears. The skull needs room behind the ears; most first heads are too flat at the back.
2. **Sections, not only an outline.** Think of the face as slices from above. Each slice is a bow, never a point. Going down, a slice may get narrower **only if it also gets shorter**: mouth and chin step back. If only the width shrinks, the face is a wedge from above (here).
3. **Planes:** front, side and underside of the face, meeting at brow, cheekbone and jaw. The edge of the jaw is one clear line up to the ear; in a woman it is rounded, without a corner.
4. **Eyes are balls** in sockets, with an upper lid that has thickness and a thinner lower one. Only iris and pupil are painted. Each eye turns a little outwards with the round of the face: about 16 degrees if one sees it from the front, half of that under a camera from above, or it scowls.
5. **Nose:** a wedge with a bridge, a tip and an underside in shade. Small is fine, absent is a choice. Anime reduces it to a dot or a shade ([Clip Studio](https://tips.clip-studio.com/en-us/articles/4863)), but a head near the camera needs the form.
6. **Mouth:** two lips with volume laid on the round of the face, corners further back than the middle.
7. **Ears** between brow and base of the nose, behind the middle of the head, leaning back, on a page of their own: [ears](ears.md).
8. **Make eyes and mouth rings of faces** from the start, so that lids and lips can move later.

## Numbers that worked here (adult, three heads high)

| What | Where |
| --- | --- |
| Widest place of the face | .45 to .52, half as wide .33 |
| Middle of the eyes | height .43, side .166 |
| Between the eyes | half an eye's width with large eyes; one whole width for a calmer, more grown-up face |
| The open eye | .26 wide, .13 high; the iris two thirds of its width and touched by both lids |
| Brows | inner end .57, highest .60 above the outer third of the iris, outer end .56 |
| Tip of the nose | .26 |
| Between the lips | .17, a third of the way from nose to chin |
| Width of the mouth | up to the middle of each eye at most |
| Lower face, slice at .10 | half as wide .18, its front .06 further back than the brow |
| Chin | small, rounded, never the foremost point below the lips |

Eyes in the middle of the skull or lower, large, but not too far apart, ears lower than the brows: [Clip Studio on chibis](https://tips.clip-studio.com/en-us/articles/4863).

## From above

- Looking down makes the head narrower towards its bottom, the more the steeper the view ([Barton](https://www.skillshare.com/en/classes/how-to-draw-dynamic-heads-and-faces-in-perspective-drawing-downward-and-upward-angles/666038980), excerpt; seen here too). So broaden the lower face, set mouth and chin back, tilt the face up (here 17 degrees).
- The tip of the nose must not cover the lips: shorter nose, higher mouth.
- Upper lids cover more of the eye from there ([Anime Outline](https://animeoutline.com/how-to-draw-anime-eyes-from-different-angles)): open the eyes a little more than looks right from the front.
- What hangs over the brow (brim, fringe, hood) hides both eyes sooner than one thinks. Cut it open where the eyes are.
- **It makes every face scowl**, because temples lie further back than the nose and rise in the picture. Eyes and brows that are level from the front are a V from above ([why, and what to do](face-life.md)).

## From all round: one face is not enough

Large flat eyes that are right from the front and from above lie so far ahead that in profile they are the outline, with hardly a nose before them. Build them deeper and the brows hide them from above: she scowls (tried here, taken back). Whoever drew such faces by hand cheated, and films and games in that style build the cheat in:

- *The Peanuts Movie* had a face posed by hand for each way of looking (front, three quarters, profile, up), with features that slide over a head whose shape stays ([Blue Sky at SIGGRAPH](https://history.siggraph.org/learning/its-a-uvn-face-rig-charlie-brown-facial-techniques-for-peanuts-by-burr-gressak-doble-haniszewski-barrios-et-al)). The three-quarter view held for about seven degrees ([fxguide](https://www.fxguide.com/?p=183586)).
- A form that depends on the view is an old idea ([Rademacher 1999](https://www.cs.princeton.edu/courses/archive/fall00/cs597b/papers/rademacher99.pdf)); today it is a shape key driven by the camera's angle ([Digital Production](https://digitalproduction.com/2025/11/28/shapekeys-the-angle-on-your-mesh/)).
- To turn a 3D head into a drawn profile: eyes and brows back into the head, lips off the outline, of the far eye only the lashes ([Clip Studio Tips](https://tips.clip-studio.com/ja-jp/articles/8029?org=1)).

What a drawn profile has ([Clip Studio](https://www.clipstudio.net/oekaki/archives/151365)): the eye a third of the head's radius behind the outline and as high as the ear; the outline deepest at the height of the eye, where the nose begins; the lips midway between nose and chin.

**Here:** two bones, `eyes` and `nose`. Between 28 and 58 degrees the eyes slide back by .060 of the head's height, and the line from brow to chin comes forward, each height by its own amount (`ASIDE` in `taper.py`). The locks at the temples go with the eyes, or they hide them. A steep camera takes the eyes back again, or the brows hide them. Nose, lips and chin come forward from above, too, but only when one sees her from the side.

### A nose has a bone

First only the nose slid forward, by .036. "Her front part looks like it got punched in." Then a little further: "Now she looks like Pinocchio." Both were the same fault, and it was not the nose. What makes a peg is **the way back from its tip to the lips**, and that was .11 of the head while the ridge rose by only .04. Mouth and chin lay too far back.

| What a natural profile has | Who says so | Ours |
| --- | --- | --- |
| The ridge begins between the eyes, in a soft hollow, and goes on out of the forehead without a corner. A pointed triangle is the usual mistake | [Clip Studio](https://www.clipstudio.net/oekaki/archives/176083), [Pose Maniacs](https://www.posemaniacs.com/articles/anatomy-for-better-character-drawing-4-1) | hollow at .44, .02 behind the brow |
| It stands about 30 degrees off the line of the face. Between 21 and 42 people find it right | [a study with drawn profiles](https://researchinnovation.kingston.ac.uk/en/publications/nasofacial-angle-and-nasal-prominence-a-quantitative-investigatio-2/) (excerpt) | 27 |
| Tip, lips and chin touch one straight line. Only a high nose keeps the lips off it | Pose Maniacs, Clip Studio | .015 behind it |
| The way back to the lip is short | measured here | .42 of the length of the ridge; as a peg it was .68 |

So the lips come forward most (.042), then the ridge from nothing between the eyes to .026 at the tip, and the chin (.030). `side_fit.py` measures all of it.

Look at the whole circle, a picture every 15 degrees, with two or three feelings: `around.py`. A fault between front and profile is the one that nobody checks.

## Light and lines on a face

- Arc System Works gives each character a light of its own to keep the face clear, and sets the shades on a face by hand like drawn ones, not as the scene's light falls ([Game Watch](https://game.watch.impress.co.jp/docs/news/20150307_691725.html), [Famitsu](https://www.famitsu.com/news/201503/08073525.html)). Here: one clean shade under the hat that ends above the brows, no computed patches.
- No outlines at lids and lashes; the line of the nose is steered on purpose ([Arc System Works Academy](https://docswell.com/s/ASW_Academy/5LVY67-GG-Toonline-Eng)). Here: lines inside a face are a deeper tone of the skin, only the outline is dark.
- When bones move a face, its shading breaks at brows and folds; Square Enix computes the normals anew there ([CGWORLD](https://cgworld.jp/feature/202012-ffvll-01.html)). In the same game half of the hero's materials are on the head: that is where the work belongs.

## Man, woman, age, temper

- Softer: higher and rounder forehead, larger eyes, short nose, full lips, narrow jaw without corners, thin high brows. Harder: lower brow with a ridge, longer nose, thinner lips, broad jaw and chin, thick neck.
- **Cute and strong together:** the *masses* are soft and round, the *lines* are sharp. Large open eyes with sharp lashes, brows with raised inner ends and one of them higher, a smile with one corner higher. This page once said "heavy flat lids, thin stern brows": that was only cold.
- Age: thinner lips, hollows under the cheekbone, heavier lids, longer ears and nose. Nobody gets old by wrinkles alone.
- Not the same face twice: change jaw, nose, distance of the eyes, brows and lids before you change hair and colour.

## Hair

- Three to five large locks first, then smaller ones on them, single hairs last or never ([CG Cookie](https://cgcookie.com/posts/how-to-model-hair-in-blender), excerpt). They lie on each other, differ in width, thickness and flow ([Blender Studio](https://studio.blender.org/training/stylized-character-workflow/5d3a1c874980f083715e40f4), excerpt), and end in a point.
- Hair has a thickness on the skull. Everything that sits on the head sits on hair **and** goes around the skull.
- Leave gaps where ear, neck and forehead show.
- Every character their own hairstyle, bent towards what a game can show: [Nomura](https://www.nbcnews.com/tech/tech-news/final-fantasy-xvs-director-art-modern-setting-crazy-hair-flna6c10312260). For Final Fantasy XV wigs on dummies were photographed to understand how hair is built ([Inside Games](https://www.inside-games.jp/article/2016/09/05/101560.html)).
- Two or three tones by lock, shine as a shape with an edge.

## Checks

| View | Question |
| --- | --- |
| The game's camera | Is the lower face a bow? Are both eyes, the mouth and some chin free? |
| Front | Are the eyes level, the jaw even, the mouth no wider than it should be? |
| Profile, `side_fit.py` | Forehead, nose, lips, chin: does the ridge begin between the eyes, and do tip, lips and chin touch one line? Is the eye behind the outline, with skin before it, and no lock over it? Is there a skull behind the ear? |
| Three quarters, 30 to 75 degrees in steps | Does the far cheek make one clean line from brow to chin? Does the far eye sit on the round, and go behind the nose before it reaches the outline? |
| From below | One edge of the jaw from ear to ear, a neck that starts behind it |
| Bald, in clay | Is it a good head without hair, hat and colour? |
