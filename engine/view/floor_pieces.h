// Draws belts, buttons and warps (ground_pieces.h) where the game has them: a picture among those of the floors, and a skin on the canvas with
// theirs (structure.h).
//
// In the best qualities a belt has its pattern in the skin alone, and the shader of the floor moves that, as smoothly as the screen can show
// it. In the lighter ones the picture has it and moves by whole pixels, like the game's own, and the skin only says that it keeps its colours.
#pragma once

#include <cstdint>
#include <memory>

#include "draw/graphics.h"
#include "view/grit.h"
#include "view/ground_styles.h"

namespace beyond {

struct FloorPiece {
    uint8_t kind = GroundStyle::kNothing;  // one of those from GroundStyle::kPieces on
    float phase = 0;                       // how far a belt has gone, in pixels, or the light of a warp on its way to the next ring, from 0 to 1
    Rectangle part;                        // of the engine's room
};

class GroundPainter;

class FloorPieces {
public:
    // The noise of the floors around them
    FloorPieces(Graphics& graphics, const Grit& grit);
    ~FloorPieces();
    void open(bool is_full);
    // Paints a portion of them. False if they are all there. The first floors have none, so there is time for it.
    bool prepare();
    void close();

    // On a flat picture, whose view shows the coordinates of the room.
    void lay(const FloorPiece& piece);
    // The same place on the canvas with the skins. False if there are none.
    bool draw_skin(int kind, const Rectangle& part) const;

private:
    void take_pictures();
    // Draws every square of the part with this one of a texture that has so many side by side and below each other.
    void fill(int texture, const Rectangle& part, int column, int row, int columns, int rows, float gone, bool is_across) const;

    Graphics& graphics_;
    const Grit& grit_;
    std::unique_ptr<GroundPainter> painter_;  // as long as it is not through
    int pictures_ = 0, skins_ = 0;         // textures
    bool is_full_ = false;
};

}  // namespace beyond
