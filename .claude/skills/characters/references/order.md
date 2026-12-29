# The order of work, the views and the checks

What the short page (`SKILL.md`) only names, in full. Read it before the first figure, and the row of a step before that step.

## Look first, then build

Whoever tries things out first pays for faults that others have already paid for. Before a new part, and before every mend whose cause you do not know for certain:

1. **Say the question as a form or a feeling:** "a wide hat that sits deep and still shows the face", not "better hat".
2. **Find at least three who solved it:** makers of games and films first, then teachers of drawing in several languages (Japanese pages know more about large heads), then studies. Read the page itself, not what a search says about it.
3. **Compare them in a table:** who, what they did, why, what we take, what does not fit our camera. Where they disagree is the choice you have to make.
4. **Write down what you expect**, in numbers where there are some, then build the two or three ideas that lie furthest apart, small and quick, and look at them side by side.
5. The table goes on the page of that part with its links ([posture](posture.md) and [things worn](things.md) have one each), so that nobody has to look twice.

Rules are taken, never a figure, a costume or a pose. What it would have saved us: a hat mended by eye was still an eighth of a head too high until the numbers of others settled it; eyes set deeper in the model were an evening's detour that the makers of *The Peanuts Movie* had already explained; and that a stance ready to fight does not suit everybody is what Blizzard's animators say themselves.

## The steps

Each step ends with a picture that proves it. Do not start the next one while the picture of this one has a fault you can name.

| Step | Make | The picture that proves it | It fails when |
| --- | --- | --- | --- |
| 1 Who, and what they do | Five lines: who, age, trade, temper, what the player has to know at first sight. Camera, size, floors, lights. **The list of all actions and all gear** ([game-states](game-states.md)) | the list | two characters could swap their lines; a thing is always in the hand that the game puts away |
| 2 Black shapes | 8 to 12 shapes from the game's camera and from the front, hands empty, nothing that is earned later. Three chosen that nobody mixes up | all in black at true size | it needs colour or a weapon to be told apart, or one cannot see where it looks |
| 3 Proportions | Heads high, and the height of eyes, chin, shoulders, waist, hips, knees as parts of the whole | a line figure beside one that is already in the game | "too big", "too grown-up", "like a doll" |
| 4 Clay head | Skull, face, eyes as balls behind lids, nose, lips, ears, neck. No hair, no colour | front, three quarters, profile, from below, **from the game's camera** | a feature is only drawn on; any view shows a corner, a dent or a wedge |
| 5 Clay body | One form from neck to ankles, without clothes, in the **neutral A-pose** ([sheet](sheet.md)) | the same views, light from one side | tube neck, no shoulders, no waist, a limb without a joint |
| 6 Poses | [How this one stands](posture.md), and start, hit and end of an action, as angles on the neutral one | black shape of each, beside the others of the cast | the stance would suit anybody; both sides do the same; weight is on no foot; a foot floats |
| 7 Hair, clothes, gear | Big locks, garments with thickness and folds. Every piece of gear is a part of its own with a named place: in the hand, put away, not there | colour without details, in each state | things dangle, hide the face or repeat somebody else's; it looks poor without its weapon |
| 8 Values, then colours | Grey first: dark feet, light chest and head. Two quiet colours and one loud one | grey at true size on each floor | the eye goes to a boot |
| 9 Near details | Seams, wear, stitches, marks, each with a cause | near, part by part | it is noise at true size, or equally dense everywhere |
| 10 Sheet | Turnaround, the game's camera, gear and levels, faces, poses, colours, rendered from the master by a script | the sheet itself | somebody else has to ask before they can go on |
| 11 In the game | In its light, on each floor, in the dark, beside others, in motion | true size and three times as large | it looks like from another game |
| 12 Reduce and rig | Loops at joints; few bones, but a collarbone and a cap for each shoulder ([skeleton](skeleton.md)); near and far version; **the eyes and mouths of every feeling** ([face](face-life.md)) | bent to the limit, black shape beside the sculpt; all feelings in one row at true size | the outline changed; a feeling needs its name to be understood |
| 13 Play it | One standing, one walking, one striking through the whole way into the game; then all other states ([into-the-game](into-the-game.md)) | the real room with real buttons, all directions | a state falls back to standing; feet slide; the blade is not where the game hits |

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
- Show only what the game will draw. A picture of the model alone had a face that nobody sees there, and cost a round of its own.

## Many small mends

When the whole is right it gets better by many small things, not by one large one.

1. **Find them in three ways:** a program that walks through every step of every movement (`audit.py`), the light model beside the master close up, and the real game, near and from above.
2. **First what is in every picture.** Fists in all movements come before one bad moment in a fall.
3. **Mend the cause once**, where all movements get it (a floor on which things lie), not in each pose.
4. The same picture before and after. If nobody can see the difference, leave it; if something else got worse, take it back.
5. Write the rule and its check on the page of that part, then take the next one.

## What was said, and what it was

| What was said | What it was |
| --- | --- |
| "eyes are just textured on, no nose" | features drawn on a plane; they need balls behind lids, a wedge, lips with a volume |
| "she looks more like a man" | hard planes, wide jaw and neck, straight waist, shoulders wider than hips |
| "the neck is just a tube", "shoulders are not present" | a cylinder between two finished parts |
| "chin too far out" | the profile ran forward below the lips |
| "looks like a giraffe" | more visible neck than a third of the face |
| "it doesn't sit fully on her head", "so much air, you could still pat it down" | the hat rested on the hair, not around the skull; mended once by eye and still an eighth of a head too high, until it was measured against the bald skull ([hats](things.md#hats-and-what-sits-on-a-head)) |
| nobody said it, the view from behind did | the brim was cut open for the face with a point left at each side: horns |
| nobody said it, running away from the near camera did | the hat leans back for the face; from behind it stood before her like a plate |
| "her face is very static and cold" | brows and eyes in a V from the game's camera, shade over both, and one face for everything: no blinking, no glance, no feelings |
| "I still see angles where her face looks somehow off" | front, above and profile had been looked at, but nothing between. From the side the eyes were the outline and the nose was gone ([from all round](head.md#from-all-round-one-face-is-not-enough)) |
| "her front part looks like it got punched in", then "now she looks like Pinocchio" | one fault, twice: mouth and chin lay too far back, so a small nose looked flat and a larger one was a peg ([a nose has a bone](head.md#a-nose-has-a-bone)) |
| "the neck goes further into the back" | its foot lay before its upper end, and a collar in a colour near the skin was taken for a part of it ([neck](neck-shoulders.md)) |
| "the sheath looks like it's floating, really wobbly" | held at one point, 42 degrees off the body, with 8 pixels of air under it ([sheaths](things.md#sheaths-and-whatever-hangs-on-a-body)) |
| "when she runs from left to right her face looks way too much into my camera" | her head was turned half the way to who plays, a crutch from the time when a hat hid her face. Nobody had looked at it again after the hat was mended ([who runs looks where they run](motion.md#pose)) |
| "all of the heroes are sharing a cohesive cloth" | she had an open blue coat; the nine others all have a closed green tunic with a light collar and a gold belt |
| "I want her to really feel alive" | four pictures of her standing loop were the same; nothing in it was only hers |
| "her posture is always this lightly bent knees position" | the hips had been lowered to keep both feet on the floor, and nobody had asked who stands like that ([posture](posture.md)) |
| "her shoulder and arm joints still seem a bit stiff" | arms hung on the ribs instead of on collarbones, elbows locked, and everything started and stopped in the same picture |
| "from above it's a triangle" | the sections of the lower face got narrower, but not shorter |
| "too big" | 4.5 heads where the game has 3 |
| "she's floating a little bit" | from the near camera her soles were 1.4 pixels above the line at which shadow and reflection begin ([the row about it](into-the-game.md)) |
| "the lamp on that rod looks weird" | a thing with no place on the body, held by nothing |
| "every character needs a unique place for such objects" | the usual belt with pouches, on everybody |

## Before you call it done

- [ ] Told apart in black, from above, at true size, and one sees where it looks
- [ ] Head: no wedge, no dent, no drawn-on feature from any of the six views
- [ ] The resting face is friendly from the game's camera, and it blinks, looks around and answers to what happens
- [ ] Neck, shoulders, waist and hips read as one body, also under the clothes
- [ ] It stands like nobody else ([posture](posture.md)), and only danger, a load or age bends its knees
- [ ] Both feet carry it, or one clearly does; nothing sinks into the floor or floats
- [ ] In a blow the sharp edge leads, in every picture of it
- [ ] Standing it breathes, changes the leg it stands on, and has habits that nobody else would have; each is broken off at once ([alive](alive.md))
- [ ] The shoulders go along with the arms and breathe; joints move one after the other; nothing stops dead when the movement changes
- [ ] Empty hands hang open, and every movement says how far each hand is closed; `audit.py` names nothing but the blows
- [ ] Hands hold what they hold: fingers round it, thumb across, no gap, no arm through a shield
- [ ] A load stands on something, and both hands that hold it are seen from the front, the side, behind and above
- [ ] Good with empty hands, weapon put away and nothing earned yet, and with everything at its highest level
- [ ] The weapon hangs where its blow begins; each level is seen from behind while it hangs there
- [ ] Every thing carried has one place, is fastened, has a use, and belongs to this character only
- [ ] Darker below, lighter above, the strongest contrast at face, chest and hands
- [ ] Large calm areas; the details that are left still say who this is
- [ ] Two quiet colours, one loud one, none of them the colour of the floors
- [ ] In one row with all who are there already it belongs to them: same garment, same colours of what is earned, and still told apart in black
- [ ] Seen in the game: every floor, day, dark, lamp, fire, beside an old figure
- [ ] The people who will play it have seen it from the game's camera, not only from the front
