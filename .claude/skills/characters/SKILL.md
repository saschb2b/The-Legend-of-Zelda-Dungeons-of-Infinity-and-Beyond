---
name: characters
description: Design, model, polish or judge a stylized 3D character, from the black shape and the clay head to hands, boots, clothes, things carried, pose, values and the check in the game. Rules by body part from Valve, Arc System Works, Square Enix, figure drawing and anime, joined with what was learned here by trial and error. Use it for every wish like "make a hero/villager/boss in 3D", "the face looks off", "the neck is a tube", "she looks like a man", "it looks weird from above", "her arms look stiff", "polish them", "more chibi / cute / badass / expressive", "make a character sheet", "turnaround", "T-pose", "where does the sword go when it is put away", "show the upgrades on the weapon", for a new pose, movement, attack or costume, for reviewing a figure, and to bring a finished figure into the game: light model, skeleton, movements, export, a hero one can choose.
---

# Model a character

A character does not have to be lifelike. It has to be **believable**: one body with weight, joints where joints are, cloth that hangs from something, things that are held by something, and one person who would dress and stand like that.

Read this page before each figure. Look up the part you are about to build or judge:
[head](references/head.md) · [a living face](references/face-life.md) · [alive while nothing happens](references/alive.md) · [ears](references/ears.md) · [neck and shoulders](references/neck-shoulders.md) · [torso](references/torso.md) · [hips](references/hips.md) · [arms and hands](references/arms-hands.md) · [legs and feet](references/legs-feet.md) · [clothes](references/clothes.md) · [things worn](references/things.md) · [colour and value](references/colour-value.md) · [pose and motion](references/motion.md) · [skeleton and joints](references/skeleton.md)
**Before you design:** [what the game does with a character](references/game-states.md). **To hand it on:** [character sheet and master](references/sheet.md). **To play it:** [from the figure into the game](references/into-the-game.md).
This game's actions, gear, numbers, tools and past mistakes: [this-game.md](references/this-game.md). Where the rules come from and how far each source was read: [sources.md](references/sources.md).

## Six rules above all others

1. **The game's camera decides.** Every form is judged from the view in which it is played, at its true size, and only then from the front. A face that was right from the front was a triangle from above.
2. **Big before small.** Black shape, then masses, then planes, then details. No detail saves a wrong mass, and nobody sees details at 100 pixels.
3. **One form, not parts stuck together.** Jaw into neck, neck into shoulders, ribs into waist into hips, wrist into hand. Where two parts meet there is a transition that you could describe, or the seam is hidden on purpose by a collar, a cuff or a belt.
4. **One character at a time, until they are right.** Each has a person of their own: age, trade, temper, one habit. Every choice answers "why does *she* have this?"
5. **Detail is a spice.** Few areas with detail, at head, chest and hands; large calm areas everywhere else.
6. **Own, never traced.** From references only the rules are taken (proportion, planes, line, light), never a figure, costume, weapon, sign or pose. Say what was taken.

## The order of work

Each step ends with a picture that proves it. Do not start the next one while the picture of this one has a fault you can name.

| Step | Make | The picture that proves it | It fails when |
| --- | --- | --- | --- |
| 1 Who, and what they do | Five lines: who, age, trade, temper, what the player has to know at first sight. Camera, size, floors, lights. **The list of all actions and all gear** ([game-states](references/game-states.md)) | the list | two characters could swap their lines; a thing is always in the hand that the game puts away |
| 2 Black shapes | 8 to 12 shapes from the game's camera and from the front, hands empty, nothing that is earned later. Three chosen that nobody mixes up | all in black at true size | it needs colour or a weapon to be told apart, or one cannot see where it looks |
| 3 Proportions | Heads high, and the height of eyes, chin, shoulders, waist, hips, knees as parts of the whole | a line figure beside one that is already in the game | "too big", "too grown-up", "like a doll" |
| 4 Clay head | Skull, face, eyes as balls behind lids, nose, lips, ears, neck. No hair, no colour | front, three quarters, profile, from below, **from the game's camera** | a feature is only drawn on; any view shows a corner, a dent or a wedge |
| 5 Clay body | One form from neck to ankles, without clothes, in the **neutral A-pose** ([sheet](references/sheet.md)) | the same views, light from one side | tube neck, no shoulders, no waist, a limb without a joint |
| 6 Poses | Rest, and start, hit and end of an action, as angles on the neutral one | black shape of each | both sides do the same; weight is on no foot; a foot floats |
| 7 Hair, clothes, gear | Big locks, garments with thickness and folds. Every piece of gear is a part of its own with a named place: in the hand, put away, not there | colour without details, in each state | things dangle, hide the face or repeat somebody else's; it looks poor without its weapon |
| 8 Values, then colours | Grey first: dark feet, light chest and head. Two quiet colours and one loud one | grey at true size on each floor | the eye goes to a boot |
| 9 Near details | Seams, wear, stitches, marks, each with a cause | near, part by part | it is noise at true size, or equally dense everywhere |
| 10 Sheet | Turnaround, the game's camera, gear and levels, faces, poses, colours, rendered from the master by a script | the sheet itself | somebody else has to ask before they can go on |
| 11 In the game | In its light, on each floor, in the dark, beside others, in motion | true size and three times as large | it looks like from another game |
| 12 Reduce and rig | Loops at joints; few bones, but a collarbone and a cap for each shoulder ([skeleton](references/skeleton.md)); near and far version; **the eyes and mouths of every feeling** ([face](references/face-life.md)) | bent to the limit, black shape beside the sculpt; all feelings in one row at true size | the outline changed; a feeling needs its name to be understood |
| 13 Play it | One standing, one walking, one striking through the whole way into the game; then all other states ([into-the-game](references/into-the-game.md)) | the real room with real buttons, all directions | a state falls back to standing; feet slide; the blade is not where the game hits |

Steps 4 and 5 are where characters are won or lost. If a face is off, no hat, hair or colour repairs it: go back to clay.

## Look at it properly

**Before anybody sees a figure, look at it from all of these, in the size of the game** (here one command: `views.py`):

| View | What it shows that the others hide |
| --- | --- |
| The game's camera, towards you | Wedge-shaped face, hidden eyes, hat like an egg, things that cover the hands |
| The game's camera, away from you | The view the player has for hours: is the back designed? Is it clear where they look? |
| Front | Level eyes, shoulders, weight on one leg |
| Side | Chin, lean of the neck, how a hat sits, board or S, heel |
| Back | Hairline, shoulder blades, how things are fastened |
| Black shape | Whether it is this character and nobody else |
| Grey | Where the eye goes first |

- A head also in profile, from below, and bald in clay.
- Work on one part alone, near and quick, then look at the whole again. A part that is beautiful alone can be too loud.
- When a form is wrong, draw its outline from the camera by numbers, try several, build the best one.
- After your own rounds ask somebody else for ten weaknesses, ranked, and for what must *not* be touched.
- Show before and after from the same camera at the same size, and say the cause in one sentence.

## Many small mends

When the whole is right it gets better by many small things, not by one large one.

1. **Find them in three ways:** a program that walks through every step of every movement (`audit.py`), the light model beside the master close up, and the real game, near and from above.
2. **First what is in every picture.** Fists in all movements come before one bad moment in a fall.
3. **Mend the cause once**, where all movements get it (a floor on which things lie), not in each pose.
4. The same picture before and after. If nobody can see the difference, leave it; if something else got worse, take it back.
5. Write the rule and its check on the page of that part, then take the next one.

## When somebody says "it looks off"

1. Look from the view in which they saw it. Do not defend another view.
2. Name the cause as a form, not as a feeling: "the front of the lower face stays while its width shrinks", not "the chin is weird".
3. Change that one thing, compare, and check the other views for harm.
4. If it can happen again, add it to the page of that part, with the view that shows it.

| What was said | What it was |
| --- | --- |
| "eyes are just textured on, no nose" | features drawn on a plane; they need balls behind lids, a wedge, lips with a volume |
| "she looks more like a man" | hard planes, wide jaw and neck, straight waist, shoulders wider than hips |
| "the neck is just a tube", "shoulders are not present" | a cylinder between two finished parts |
| "chin too far out" | the profile ran forward below the lips |
| "looks like a giraffe" | more visible neck than a third of the face |
| "it doesn't sit fully on her head" | the hat rested on the hair, not around the skull |
| "her face is very static and cold" | brows and eyes in a V from the game's camera, shade over both, and one face for everything: no blinking, no glance, no feelings |
| "I want her to really feel alive" | four pictures of her standing loop were the same; nothing in it was only hers |
| "her shoulder and arm joints still seem a bit stiff" | arms hung on the ribs instead of on collarbones, elbows locked, and everything started and stopped in the same picture |
| "from above it's a triangle" | the sections of the lower face got narrower, but not shorter |
| "too big" | 4.5 heads where the game has 3 |
| "the lamp on that rod looks weird" | a thing with no place on the body, held by nothing |
| "every character needs a unique place for such objects" | the usual belt with pouches, on everybody |

## Before you call it done

- [ ] Told apart in black, from above, at true size, and one sees where it looks
- [ ] Head: no wedge, no dent, no drawn-on feature from any of the six views
- [ ] The resting face is friendly from the game's camera, and it blinks, looks around and answers to what happens
- [ ] Neck, shoulders, waist and hips read as one body, also under the clothes
- [ ] Both feet carry it, or one clearly does; nothing sinks into the floor or floats
- [ ] In a blow the sharp edge leads, in every picture of it
- [ ] Standing it breathes, changes the leg it stands on, and has habits that nobody else would have; each is broken off at once ([alive](references/alive.md))
- [ ] The shoulders go along with the arms and breathe; joints move one after the other; nothing stops dead when the movement changes
- [ ] Empty hands hang open, and every movement says how far each hand is closed; `audit.py` names nothing but the blows
- [ ] Hands hold what they hold: fingers round it, thumb across, no gap, no arm through a shield
- [ ] Good with empty hands, weapon put away and nothing earned yet, and with everything at its highest level
- [ ] The weapon hangs where its blow begins; each level is seen from behind while it hangs there
- [ ] Every thing carried has one place, is fastened, has a use, and belongs to this character only
- [ ] Darker below, lighter above, the strongest contrast at face, chest and hands
- [ ] Large calm areas; the details that are left still say who this is
- [ ] Two quiet colours, one loud one, none of them the colour of the floors
- [ ] Seen in the game: every floor, day, dark, lamp, fire, beside an old figure
- [ ] The people who will play it have seen it from the game's camera, not only from the front
