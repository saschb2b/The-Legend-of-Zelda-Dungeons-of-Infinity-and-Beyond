// The HD-2D view belongs to the engine (engine/game/hd2d.c), which takes these functions over.
// On any other player they stay as they are here and describe the flat picture.
function NovaHD_Native() { return false; }
function NovaHD_On() { return false; }
// Where the picture shows a point of the room, in game pixels.
function NovaHD_Point(px, py) { return [px - oCamera.X, py - oCamera.Y]; }
// Moves the player's picture in a screen effect to where the view shows it.
function NovaHD_Follow(px, py) { return matrix_build_identity(); }
// The same around something drawn over the finished picture beside a point of the room.
function NovaHD_Shift(px, py) {}
function NovaHD_Unshift() {}
// Where such a picture beside the player shows a point.
function NovaHD_Beside(px, py) { return [px, py]; }
// Around something that covers the whole picture.
function NovaHD_Cover() {}
function NovaHD_Uncover() {}
