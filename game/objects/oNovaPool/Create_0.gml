// The game at the pool table, as long as somebody plays (NovaPool.gml). `Table` is the author's
Players = []; // structs in the order in which it is their turn (NovaPool_NewPlayer)
Leaving = []; // those of them who walk back to where they came from
Turn = 0;
State = NovaPoolState.Racks;
Time = 0;     // steps since that began
Idle = 0;     // since somebody has touched his cue
Rounds = 0;
Struck = 0;   // strokes of this round
Best = 0;     // and of the best one that somebody has played alone. 0: there is none, or friends play over the wire, where each device has its own
Winner = -1;  // his place
Cheers = 0;   // steps since then
Passed = false; // whoever had the table has gone, and the next one is there already
Tired = false; // the white one has already stepped aside once
Hushed = 0;   // how far the song of the pub has stepped back

AimX = 0;     // where the cue points
AimY = -1;
Drawn = 0;    // how far it is drawn back, 0 to 1
Draws = 0;    // steps
Power = 0;    // of the last stroke
Swings = 5;   // steps until the cue meets the ball
Ready = false; // the button has been up since the last thing that it did
Held = 0;     // steps in which the thumb has pushed
ThumbX = 0;
ThumbY = 0;
Pulls = false; // it was a finger
PullX = 0;     // where it began. Or the white one goes there out of the way
PullY = 0;
CueX = 0;     // the ball that it points at,
CueY = 0;
Tip = 2;      // and how far before that it ends

LineX = 0;    // up to where the white ball rolls freely
LineY = 0;
LineBall = -1;
Loudest = 0;  // what was to be heard in this step
Bumps = 0;
NovaPool_ClearBalls();
