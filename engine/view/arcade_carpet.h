// The carpet of the arcade's hall. It is a thick cloth like every other (ground_cloth.h), into which somebody has sewn threads that shine.
#pragma once

#include <vector>

#include "view/ground_paint.h"

namespace beyond {

// Its pattern comes again and again, and the hall has millions of texels. So all that takes long is asked once for each place of the pattern in a
// row of them, and not by every texel.
class ArcadeCarpet {
public:
    explicit ArcadeCarpet(int fine);  // so many texels lie side by side in a pixel
    void begin_row(int y);            // of texels, from the upper edge of the room
    // The ground, which is the pattern of the author's own carpet: a grey cord that runs aslant, and chips of coloured wool between. And the threads
    // over it. All lines come from tools/arcade_carpet.py, which draws the flat picture along the same ones.
    void sew(const GroundPlace& here, GroundTexel& texel) const;

private:
    // What the pattern does to the colour that is there, and to its height
    struct Stitch {
        float keeps = 1;
        Paint adds;
        float high = 0;
    };
    // The nearest thread to one place
    struct Thread {
        float off = 9;                // how far its middle is, where 1 is its edge,
        float away = 9;               // and in pixels
        float side = 0;               // the same from the left to the right of it, from -1 to 1
        float along = 0;              // how much of it comes before, in pixels
        float strong = 0;             // how much it shines there
        int colour = 0;
    };
    static Stitch stitch_at(float x, float y);
    static Thread find_thread(float x, float y);

    const int fine_;
    std::vector<Stitch> stitches_;    // of a row of the pattern, texel by texel
    std::vector<Thread> threads_;     // and of theirs, which is larger
};

// Beads of cut glass on its hem, a rose one and a turquoise one by turns
void sew_beads(const GroundPlace& here, GroundTexel& texel);
// What lies on it: a mat inside of the door, and one of rubber below each of the racers, with a tube along its edge in the colour of that. They are
// at the places that NovaArcade_Mats() in game/scripts/NovaArcadeHall.gml names.
void lay_mats(const GroundPlace& here, GroundTexel& texel);

}  // namespace beyond
