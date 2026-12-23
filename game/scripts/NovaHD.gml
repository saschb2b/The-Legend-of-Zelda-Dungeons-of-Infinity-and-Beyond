//The HD-2D view belongs to the engine, which puts functions of its own in the place of these when the view is on.
//The ones here describe the flat picture.

function NovaHD_Native(){ return false; }
function NovaHD_On(){ return false; }

//Where the picture shows a point of the room, in pixels of the game
function NovaHD_Point(X, Y){ return [X - oCamera.X, Y - oCamera.Y]; }

//Moves Link in a screen effect to where the view shows him
function NovaHD_Follow(X, Y){ return matrix_build_identity(); }

//Around something that is drawn over the finished picture beside a point of the room
function NovaHD_Shift(X, Y){}
function NovaHD_Unshift(){}

//Where such a picture beside Link shows a point
function NovaHD_Beside(X, Y){ return [X, Y]; }

//Around something that covers the whole picture
function NovaHD_Cover(){}
function NovaHD_Uncover(){}
