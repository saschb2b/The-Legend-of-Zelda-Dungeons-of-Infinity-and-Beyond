// The carpet of the hall and what else lies flat on its floor, or before the door of its house
depth = 1290; // over the tiles of the floor and its water, after which the HD-2D view lays its own ground, and under those of the walls
Pieces = InHall ? NovaArcade_Floor() : [];
Mats = InHall ? NovaArcade_Mats() : [];
Glows = []; // the light on it: picture, place, how wide and which colour
Timer = 0;
IsFlat = false; // the picture in which all this is, and where in it something is seen (NovaArcade_LookAround)
NearLeft = -infinity;
NearTop = -infinity;
NearRight = infinity;
NearEnd = infinity;
Under = -1; // the plate on which the hero stands
Strikes = false; // whether somebody plays at the tower,
Puck = 0;        // how high its puck is,
Cheer = 0;       // for how many steps they clap because its bell has rung,
Rides = false;   // and whether somebody rides the cucco (NovaArcadeFair.gml)
