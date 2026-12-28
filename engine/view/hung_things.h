// What hangs on the walls of the rooms and swings when something goes by: banners, webs, a crest, bones on their rings and curtains of roots.
//
// Each hangs still in the model of its room, and is drawn with that. Only while one swings its corners are found out again for every picture and drawn from a
// mesh of our own in their place. Where nothing goes by nothing of this is there.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/draughts.h"
#include "view/hanging_body.h"
#include "view/rooms.h"
#include "view/swings.h"
#include "view/wall_pictures.h"

namespace beyond {

class HungThings {
public:
    HungThings(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    void close();
    void clear() { things_.clear(); }  // Everything hangs still, as in another place.
    // So many steps of the game later, when the draughts know what has gone by in them
    void step(const Draughts& draughts, int passed);

    // The curtains in the picture (wall_things.h). `shape` and `fine` are as for WallPicture::add_faces.
    struct Curtain {
        const WallPicture* picture = nullptr;
        WallFrame frame;
        int shape = 0;
        bool fine = false;
        int gate = 0;  // width of the gate, only after the cut
    };
    void begin_curtains() { curtains_.clear(); }
    void add_curtain(const Curtain& curtain) { curtains_.push_back(curtain); }

    // Before a picture of what lies in this part of the engine's room, `early` steps before the last one
    void begin(const Rectangle& seen, float early);
    // A part of a room's scenery, with the shader that is ready
    void draw(const RoomModel& room, const Props::Range& range, int texture) const;
    // The same for a curtain, whose corners lie around the place that the shader knows. False if it hangs still.
    bool draw(const Curtain& curtain, int texture) const;

private:
    struct Thing {
        // Where it hangs: the number of its room and its tile there, or the place of a curtain in the engine's room and -1
        int room = -1, column = 0, row = 0;
        WallFrame frame;
        Swing swing;
        HangingBody body;
        int serial = -1;                         // RoomModel::serial of what the body is from,
        const WallPicture* picture = nullptr;    // or of a curtain
        uint32_t in_room = 0;                    // the first of its quads there,
        uint32_t first = 0, count = 0;           // and in our mesh. None if it is not in this picture

        bool is_at(int other_room, int other_column, int other_row) const { return room == other_room && column == other_column && row == other_row; }
    };
    void find(const Draughts& draughts);
    void start(const Thing& thing, const Draughts& draughts);
    bool has(int room, int column, int row) const;
    bool prepare(Thing& thing) const;
    static void listen(const Draughts& draughts, const WallFrame& frame, Swing::Air (&air)[Swing::kPlaces]);
    static int number(double place);

    Graphics& graphics_;
    const RoomModels& rooms_;
    std::vector<Thing> things_;  // that swing
    std::vector<Curtain> curtains_;
    std::vector<Corner> corners_;  // of this picture
    int mesh_ = 0;                 // in Graphics, and nothing before the first of them swings
};

}  // namespace beyond
