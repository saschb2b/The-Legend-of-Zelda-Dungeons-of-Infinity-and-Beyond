# Pose and motion

The skeleton, the order of the joints and what happens between two movements have a page of their own: [skeleton](skeleton.md).

## Pose

1. One line runs through the whole body and says what it is about to do. A pose shows strength, temper and speed ([Valve, Dota 2](https://help.steampowered.com/en/faqs/view/0688-7692-4D5A-1935)).
2. No twins: arms, legs, hands and feet of both sides never do the same, and no two limbs lie parallel ([why poses get stiff](https://characterdesignnotes.blogspot.com/2010/11/how-to-kill-great-character-design-part.html)). A rule that a proud or a ceremonial figure may break.
3. Weight first: one hip up, the shoulders against it, the head over the standing foot (hips.md).
4. Head, chest and hips look in three slightly different ways.
5. Work it out in three quarters, not from the front ([Valve, Team Fortress 2](https://cdn.fastly.steamstatic.com/apps/valve/2008/GDC2008_StylizationWithAPurpose_TF2.pdf)), and then from the game's camera. A pose that only works from one side is a picture, not a figure.
6. One must see at once where it looks (Dota 2 guide): face, weapon, feet and what trails say the same. **Who runs looks where they run** ([Zirpolo](https://gamedeveloper.com/art/animating-the-run-cycle)), the head a little down ([Slynyrd](https://www.slynyrd.com/blog/2026/1/26/side-view-run-n-gun), excerpt). To show more of a face, turn it by a quarter of the way at most, in small pictures from above too.

## Motion

1. A blow has a start, a hit and an end. Too long a start feels slow, too short a one has no weight; strong poses are held in the end, that is where the weight is sold ([twelve principles for games](https://www.gamedeveloper.com/production/the-12-principles-of-animation-in-video-games)).
2. What is loose comes later: cloth, plait, straps follow in a wave, and settle after the body stands. The arms do, too: shoulder, elbow, hand, one after the other ([skeleton](skeleton.md)). Nothing makes a figure look stiffer than parts that start and stop together.
3. **Drawn look:** Arc System Works uses poses without smooth in-betweens, close to the rate of drawn animation, and stretches, thickens or shrinks parts in each of them; what comes near the camera gets larger ([Game Watch](https://game.watch.impress.co.jp/docs/news/20150307_691725.html), [Famitsu](https://www.famitsu.com/news/201508/27087024.html)). It needs 400 to 600 bones there ([Famitsu](https://www.famitsu.com/news/201503/08073525.html)). For us: a scale on hand, foot, weapon and head bones buys most of it.
4. Check every blow as black shapes, start, hit and end beside each other. The edge leads from the first picture to the last: when a figure is turned over from right- to left-handed, or a blow runs the other way, the blade has to be turned with it (here it struck with its back).

## An action has phases

Every action is told in four: **wind-up, strike, hold, recovery** ([Cooper](https://www.gamedeveloper.com/production/the-12-principles-of-animation-in-video-games) for games, [Cartwright](https://80.lv/articles/tips-on-making-fluid-and-powerful-animations) for few pictures). In a game they are not equally free:

| Phase | What it is for | How long, for the player's own hero |
| --- | --- | --- |
| Wind-up | One sees that something comes, and it gets its weight | One to three pictures. What is pressed has to happen at once; a single picture already helps. Only foes may take long, because players have to read them |
| Strike | Hips and chest go first, the arm is dragged along and snaps; weapon or hand a little larger in the fastest pictures | As the game has it. The hit stays where and when it is |
| Hold | The end pose, a little past it and back, so that one sees what happened | A tenth of a second and more. A blow without it looks light |
| Recovery | The way back, and the place for **character**: what does only *this* person do now? | Half a second to one second, **and whatever the player does next breaks it off** |

- So the time for expression lies *after* the action, not before it. The player has control back at once; who does nothing sees all of it.
- Look up what the game really shows, picture by picture, before you plan: ours lets the pot go in the first picture of a throw (all strength has to be in the follow-through), and it dies by turning the *standing* figure round twelve times before it falls. Without a movement of its own she turned there with a smile.
- What happens *to* somebody has phases, too: struck (small, folded, one or two pictures), flung (long, open), landed (low), shaken off, up again.
- What lasts gets a beginning: a dip of the knees before the find goes up.
- The thing itself stays where the game has it from the first step on. The body moves under it.
- The face goes along: effort in the wind-up, the shout in the strike, an opinion in the recovery ([face-life](face-life.md)).
- Loose things swing on in the hold and swing back in the recovery.

| Action | Taper's recovery |
| --- | --- |
| Blow | holds it, shakes the blade off to her side, puts it into its sheath without looking, half a smile |
| Spin | caught by one foot, reels, eyes going round, then the sheath |
| Throw | goes on over the front foot, catches herself, stands taller than before |
| Hurt | down on one knee and a hand, shakes her head, up |
| Dying | reels while the world turns, knees, a moment, falls back, a last movement of the hand, one eye after the other |
| Stopping | the heel goes in, coat and plait go on |

## From sculpt to game

1. Reduce only when the figure is agreed. The black shape of the light version laid over the sculpt must not differ by more than a pixel in the game's size.
2. Rings of faces stay around eyes and mouth. Elbow and knee: two to three rings close together on the side that folds, one or two wider ones on the side that stretches; in a stylized figure a little more so ([Novedge](https://novedge.com/blogs/design-news/zbrush-tip-deformation-ready-joint-topology-with-zremesher)). Put the joint in the right place first: rings do not repair a wrong one (general craft, no source).
3. Shoulder: rings around its cap that run into chest and arm, a bone for the collarbone, and one for the cap that does not turn with the arm ([skeleton](skeleton.md)).
4. Bend each joint to its limit and look for a pinched tube, a lost elbow, a shoulder that sinks in.
5. Orders of size, for comparison: a hero of Final Fantasy XV has about 100,000 triangles and 600 joints ([Famitsu](https://www.famitsu.com/news/201608/27114297.html)), one of Guilty Gear Xrd about 40,000 triangles ([Game Watch](https://game.watch.impress.co.jp/docs/news/20150307_691725.html)). Ours are seen at 100 pixels: this-game.md.
6. Compare the light version with the sculpt in the same light before you ask for a better engine; Square Enix does the same with its renderings ([Inside Games](https://www.inside-games.jp/article/2016/09/05/101560.html)).

## Checks

| View | Question |
| --- | --- |
| Black shape, from the game's camera | Standing and in the blow: whom do I see, and where do they look? |
| Side | Would it fall over? |
| All around, eight steps | Does the pose hold from everywhere? |
| At speed, true size | Does one see start, hit and end? |
| A strip of every third picture, from the button to standing still | Wind-up, strike, hold, recovery: can you put a finger on each? |
| The same with another button pressed in the recovery | Does it obey at once, without a jump? |
| Extremes | Every joint at its limit, nothing goes through anything |
