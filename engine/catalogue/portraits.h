// Pictures of a body alone, from any side, on a plain ground and in a plain light. Unlike the game this has a depth buffer, so it shows whatever is there, and
// what is missing: the inner side of a face is dark red. Only for the camera of the game it can draw as the game does (Portrait::in_order).
#pragma once

#include "catalogue/bodies.h"
#include "core/png.h"

namespace beyond {

// What the view has painted itself, as it lies on the canvas with the flat pictures from its row Atlas::kRoofsTop on: the stones of the castle's outer wall and
// the colours of the paint box. The screens in the arcade are dark, because only a graphics processor plays on them.
const Pixels& painted_canvas();

// The pictures whose pixels a body shows: the game's drawing of it, and that canvas.
class Paints {
public:
    explicit Paints(Pixels drawing);
    struct Tone {
        float red = 0, green = 0, blue = 0, alpha = 0;
    };
    Tone at(float u, float v) const;
    // Where that is: a pixel of the canvas, and then this is true, or one of the drawing
    static bool place(float u, float v, double& column, double& row);
    const Pixels& drawing() const { return drawing_; }

private:
    Pixels drawing_;
};

// Where a corner is in the room. A card carries the height over its foot in its colour, and a plant as another number.
Vector spot_of(const Corner& corner, bool grows);
// The four colours of a plant, as they are in that area
const float (*shades_of(int colours, const Flora* flora))[3];

// From where: 0 is the south, as in the game, 90 the west, and so many degrees over the horizon.
struct Sight {
    double around = 0, above = 56;
};

struct Portrait {
    int side = 200;     // pixels of the square picture
    double scale = 4;   // so many for one of the game
    Vector middle;      // of the body, which is in the middle of the picture
    double left = 0, top = 0, right = 0, bottom = 0;  // the place of the game's drawing on its ground, which a line goes around
    bool in_order = false;  // without a depth buffer: whatever comes later in Built::seen covers what is there, also if it is further away
};

// How much of what one sees of it are inner sides, which should never be seen, and how much of the picture it takes, both from 0 to 1.
struct Seen {
    double inside = 0, share = 0;
};

// Adds the picture to a larger one, with its upper left corner there. The alpha of a pixel says how much of it the body covers.
Seen take_portrait(const Built& body, const Paints& paints, const Portrait& how, const Sight& sight, Pixels& to, int left, int top);
// Of a hundred parts of what the camera of the game sees of a body so many show something that lies behind what is nearer, only because it is drawn later. From
// any other side, and in its shadow, such a body is another one. Where leaves are among its faces nobody can tell: 0.
double disorder(const Built& body, const Paints& paints, Portrait how, const Sight& sight);
// Only what one would see on it, as if nothing of the body were cut out. That takes a small part of the time.
Seen look_at(const Built& body, const Portrait& how, const Sight& sight);
// The bare form with a line along each edge, each face in the colour of what is wrong with it (Mesh::marks). What nobody ever sees shines through in red.
void take_draft(const Built& body, const std::vector<uint16_t>& marks, const Portrait& how, const Sight& sight, Pixels& to, int left, int top);

}  // namespace beyond
