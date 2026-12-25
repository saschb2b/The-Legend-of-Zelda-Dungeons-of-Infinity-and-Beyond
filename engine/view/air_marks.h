// What is in the air has a mark straight below it, as wide as it is, that says where it is and where it will come down. It lies on the floors and on the
// walls between them, which know it from the canvas of the shadows (moving_shade.h). But that sees them from straight above, and has no place for the tops of
// what stands there: tables, pots and bushes. So their shaders are told which marks lie on them.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/things.h"

namespace beyond {

class RoomModels;

class AirMarks {
public:
    static constexpr double kStarts = 1.5;  // so high something is in the air until it has one
    struct Mark {
        const Stand* whose = nullptr;
        double x = 0, y = 0;                // its middle in the room,
        double half = 0, deep = 0;          // half of its size,
        float dark = 0, core = 0;           // how dark it is, and how much of it is as dark as its middle
        bool on_lower = false, on_upper = false;  // the floors that show it
        bool on_scenery = false;            // and whether something that belongs to the room stands there
    };
    // The one of a thing. False if it has none.
    static bool find(const SolidThings& bodies, const Stand& stand, Mark& mark);

    // Before a picture. The things of the frame have to stay.
    void begin(const Frame& frame, const RoomModels& rooms);
    // For a shader with kMarkAbove: those on a thing, or on the scenery between two rows.
    void put_on(Graphics& graphics, const Frame& frame, const Stand& stand) const;
    void put_on_scenery(Graphics& graphics, double from, double to, bool lower) const;

private:
    template <typename Lies>
    void put(Graphics& graphics, Lies&& lies) const;

    std::vector<Mark> marks_;
};

}  // namespace beyond
