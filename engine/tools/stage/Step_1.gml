Steps++;
Frame = Steps + NovaPassage_Stood();
if (Clock != undefined) global.NovaClock = Clock + (Frame - ClockFrom) / 5184000;
if (HourPace != 0) global.NovaHourSet = Hour + (Frame - HourFrom) * HourPace / 60;
NovaBot_StepAll(Frame);
NovaPilot_Step(Frame);
NovaPilot_Watch(Frame);
