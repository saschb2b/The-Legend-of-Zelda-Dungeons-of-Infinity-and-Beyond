// A film of our own between two rooms of the game. From its beginning to its end three functions run beside the game's events, whatever room
// is open:
//   step()     before every step. It answers what the game does meanwhile: 0 goes on as always, 1 goes on but is not drawn, because the film
//              covers it, 2 stands still. Then nothing in it notices that time goes by. 3 stands still as well but is drawn again and again
//   before()   before every picture, for what is drawn on surfaces
//   over()     onto the window, in its pixels, after the game's own picture if there is one
// The program has functions of its own with these names. A mistake in one of the three ends it.
function NovaPassage_Begin(step, before, over){}
function NovaPassage_End(){}
function NovaPassage_Stood(){}  // So many steps the game has stood still since it began, for whoever counts those of the program

#macro NovaPassage_GoesOn 0
#macro NovaPassage_Unseen 1
#macro NovaPassage_Stands 2
#macro NovaPassage_Seen 3
