// The page of figures: the picture of everybody who stands like a card, in a cell of its own where one pixel is one of the game, and what
// is worked out from these pictures: how the parts of a body are rounded, and its colours without the black lines around it.
//
// So all that an object draws becomes one picture. The game's palettes and dark rooms are worked out once for a pixel of the game and not for
// each of the screen, and the scene, the shadows and the mirrors only need one quad for everybody.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/quality.h"
#include "view/shader_set.h"
#include "view/things.h"

namespace beyond {

class FigurePage {
public:
    static constexpr int kWidth = 512, kHeight = 384;

    FigurePage(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void open(Quality quality);
    void close();
    // Gives those that can be seen a cell and draws their pictures there. Whoever finds none is drawn by its own Draw event.
    void draw(std::vector<Stand>& stands, const TiltedCamera& camera);

    // The player with all that he holds in one picture, or nullptr if he holds nothing. Where both of them shine through something, he must not
    // shine through his sword.
    const Stand* bearer() const { return bearer_.figure.cell.width > 0 ? &bearer_ : nullptr; }

    int colours() const { return canvases_[kColours]; }
    int shapes() const { return canvases_[kShapes]; }  // or 0
    // The part of the page with this figure, from 0 to 1, and where that lies in the flat picture.
    static Rectangle part_of(const Stand& stand);
    static Rectangle place_of(const Stand& stand);

private:
    enum Canvas { kDrawn, kColours, kHeights, kShapes, kCanvases };
    void lay(std::vector<Stand>& stands, const TiltedCamera& camera);
    void lay_bearer(const std::vector<Stand>& stands);
    bool find_cell(Stand& stand, const Graphics::Extent& extent);
    void use_cell(const Stand& stand);
    void add_corners(const Stand& stand);
    void work_out(Canvas to, ShaderSet::Kind shader, Canvas from);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    int canvases_[kCanvases] = {};
    int x_ = 0, y_ = 0, high_ = 0;  // where the next cell goes, and how high this row of them is
    std::vector<Vertex> corners_;   // of all cells, on the page
    Stand bearer_;
    Graphics::Extent borne_;        // the size of that picture
    int bearers_ = 0;               // how many drawings it has
};

}  // namespace beyond
