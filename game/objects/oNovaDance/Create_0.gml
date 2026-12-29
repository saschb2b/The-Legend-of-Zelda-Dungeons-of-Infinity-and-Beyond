// The hall keeps time even while nobody dances. A round follows its tune, including a round already under way.
Floor = Table.Floor;
NovaPlay_Start(Floor.x + 255.5, Floor.y + 380, 52, 33);
Beat = Floor.Timer div NovaDanceBeat;
First = Beat div 32;
Rounds = 0;
Together = 0;
Streak = 0;
Last = -1;
