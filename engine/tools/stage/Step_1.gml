Steps++;
Frame = Steps + NovaPassage_Stood();
if (Clock != undefined) global.NovaClock = Clock + (Frame - ClockFrom) / 5184000;
NovaBot_Step(Frame);
