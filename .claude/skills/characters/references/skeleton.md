# Skeleton: joints that are alive

For the chain from the chest to the finger tips, the skin around it and the order in which it moves. When somebody says "her arms look stiff", the poses are seldom the cause. It is nearly always one of these:

| What one sees | What it is | What helps |
| --- | --- | --- |
| The arm goes up, the shoulder stays | The joint of the arm is nailed to the ribs | A collarbone that goes along, and starts first |
| An arm like a stick | The hand is further away than the arm is long | Give way early: from .88 of its length on the arm gets less and less of what is asked, so the elbow never opens fully (here 30 degrees are left) |
| An upper arm like a wrung towel | The roll of the arm was taken from the point where the elbow should look | Take it from the arm itself: elbow and knee bend round one axis, square to both of their halves |
| An elbow that pops to the other side | Two places are equally good, and each picture chooses by itself | Choose for all pictures of a movement at once: the cheapest way through them, with a price on every change |
| A hand that goes through its own shoulder | Straight lines between two poses | Hands go round their shoulder, on the outside |
| A hand that is there in one picture | One pose says "hand on the grip" in a word, the next one gives numbers, and nothing lies between a word and a number | Work out both places in *every* picture, then blend them. The hand lets go and arrives on a way of its own |
| A broken wrist | The hand was aimed, nobody asked the elbow | The elbow goes where shoulder and wrist are bent least; an empty hand hangs from its forearm |
| Everything starts and stops at once | No order in time | "In time", below |
| Frozen for a moment when the next movement begins | The old pose fades without the speed that it had | "From one movement to the next", below |
| A figure on a turntable | The body turns as one block | What hangs on it stays behind and swings back |
| A shoulder that gets thin when it turns | Skin blended as matrices | "Skin", below |

## The chain

**Chest, collarbone, cap, upper arm, forearm, hand.** The cap swings with the arm but does not turn round it. So bending and turning are taken apart and each corner of the shoulder can choose; Bandai Namco does the same with many more helpers for the muscles of Tekken 8, and warns that a shoulder joint too close to the arm breaks the muscles of neck and back ([CEDEC 2024](https://speakerdeck.com/bandainamcostudios/cedec2024-tie-quan-8dejin-hua-sitabu-zhu-gu-tosonoying-yong-li-noshao-jie)). Helpers like that are worked out while the game runs, they do not have to be stored in every movement ([Square Enix, CEDEC 2010](https://cedec.cesa.or.jp/2010/en/sessions/VA/C10_P0090.html)).

The collarbone starts beside the pit of the throat, not at the shoulder.

| | People | Taper |
| --- | --- | --- |
| Arm up to 30 degrees | shoulder blade hardly moves ([McClure 2001](https://pages.uoregon.edu/biomech/obl/articles/2001_mcclure_jses2001.pdf)) | collarbone a little down, -7 |
| From there on | one part blade for 1.7 to 2 parts arm (same) | goes up from 47 degrees on |
| Arm level | collarbone 25 up ([Muscolino](https://www-k.abmp.com/massage-and-bodywork-magazine/issues/marchapril-2021/scapulohumeral-rhythm)) | 10 up |
| Arm over the head | collarbone 10 to 30 up, about 20 back (McClure; Inman 1944, named there) | 30 up, 14 back |
| Reaching ahead, across, behind | | 22 ahead, 8 more across, 18 back |

A small figure needs all of it, or nobody sees it. On top of that comes what the person *feels*: up to the ears when frightened, down and back when proud.

## In time

1. **It runs through the arm: shoulder, elbow, wrist, fingers, in the same order there and back** ([Lemay](https://brianlemay.com/Pages/animationschool/animation/1stsemesteranimation/successivebreaking.html), [Animation Apprentice](https://animationapprentice.blogspot.com/2019/04/what-is-successive-breaking-of-joints.html)). Parts that start or arrive together are the usual mistake ([Cooper](https://www.gamedeveloper.com/production/the-12-principles-of-animation-in-video-games)).
2. Lateness, in steps of a sixtieth: hips 2 and chest 1 ahead of the arm, collarbone 2 ahead, elbow 1 behind, a loose hand 3 behind. Animators name one to three pictures from joint to joint ([RebusFarm](https://rebusfarm.net/blog/follow-through-and-overlapping-action-the-animation-principle-that-prevents-stiff-motion)). The same lateness for everything looks like a machine.
3. A hand that holds something is not late: blade and thing are where the game has them.
4. **Running:** chest against hips (here 18 against 9 degrees), shoulders up and down by 6 and to and fro by 12, a little before the arm. Critics of stiff runs ask for exactly that, and for fists that stay beside the ribs ([Polycount](https://polycount.com/discussion/154464/run-cycle)). Much more, and it looks like dancing ([Cursa](https://cursa.app/en/page/character-animation-starter-kit-run-cycles-and-faster-locomotion-basics)).
5. **Standing:** the shoulders breathe, here by 5 degrees; the free hand rises with them.

## From one movement to the next

- The new movement starts at once. What is left of the old pose is a *difference* that dies away, and it starts with the speed that was there. With the pose alone there is a jolt; with the speed alone a fast arm shoots past its aim ([Bollo, Gears of War 4](https://history.siggraph.org/wp-content/uploads/2022/09/2017-Talks-Bollo_High-Performance-Animation-in-Gears-of-War-4.pdf)). So the speed is cut to what the joint may swing on (here 5 degrees for a collarbone, 13 for a shoulder, 20 for an elbow).
- Each bone has its own time: trunk and legs the shortest, then shoulder, elbow, hand, plait, hem. What hangs loose may pass its place once and come back.
- Half of it where hands have to be at a place of the game's, none of it for the arm with the blade.
- Who begins to run starts in the step that is nearest to where the feet are (Bollo does it, too), not always with the same foot.
- Keep it short. Long changes swim ([Holden](https://theorangeduck.com/page/dead-blending)).
- Turning round: a pendulum that is pulled along gives one angle, and plait, coat, wick and the free arm each take their part of it, sideways to where they hang.

## Skin

- **Turn and bend apart.** The turn of an upper arm is shared out along it, from nothing at the cap to all of it above the elbow; the same in the forearm. Bandai Namco gives its three helpers 25, 60 and 100 percent.
- The slope of the neck, the upper chest and the shoulder blade hang on the collarbone, or the shoulder rises out of a hole.
- Blended matrices pinch a joint that turns, and no weights can mend that ([SIGGRAPH course 2014](https://skinning.org/direct-methods.pdf)). **Dual quaternions** keep its volume for a few more steps in the shader, and the skin goes the shorter way round ([Kavan](https://users.cs.utah.edu/~ladislav/dq/)). Bends bulge a little instead. Give each bone the sign that is nearer to its parent's, or skin between them goes the long way round.
- A bone that also changes its size needs that beside it: dual quaternions only turn and move.

## Measure, then look

`python joints.py [MOVE…]` prints for each arm in each movement how far it is raised, wrung in its shoulder, bent at elbow and wrist, and the largest step from one picture to the next. It names what no arm does.

| | Limit here | Who may do more |
| --- | --- | --- |
| Upper arm wrung | 105 degrees from neutral | winding up for a throw |
| Elbow | never straighter than 25 | nobody |
| Wrist | 97 | a hand with a blade that has to be where the game has it |
| Change in a step | 60 degrees, hand 2.5 pixels | blow, throw, being hit |

| View | Question |
| --- | --- |
| Front, near, without the hat, arm down, level, up | Does the slope of the neck rise with it? Is there a hole or a fold at the cap? |
| Side, the end of a blow | Is the elbow still bent? |
| From behind, running | Do the shoulders work against the hips? |
| Real game: run, then let go of the button | Does the arm go on for a moment, or does it stop dead? |
| Real game: run and turn round | Does anything stay behind? |
| Two films side by side, before and now, a third of the speed | Can somebody else say what is different? If not, it is too little |

**Order for the next figure:** places of the joints, chain, one movement through all steps into the game, `joints.py` over all of them, near, then in the game. Weights last: they do not mend a joint in the wrong place.
