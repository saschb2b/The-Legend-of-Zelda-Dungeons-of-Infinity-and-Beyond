// The page of figures: the picture of everybody who stands like a card, in a cell of its own where one pixel is one of the game, and what
// is worked out from these pictures: how the parts of a body are rounded, and its colours without the black lines around it.
//
// So all that an object draws becomes one picture. The game's palettes and dark rooms are worked out once for a pixel of the game and not for
// each of the screen, and the scene, the shadows and the mirrors only need one quad for everybody.
#pragma once

#include <array>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/mood.h"
#include "view/quality.h"
#include "view/shader_set.h"
#include "view/hero_figure.h"
#include "view/heroes.h"
#include "view/kept_cells.h"
#include "view/things.h"

namespace beyond {

class FigurePage {
public:
    static constexpr int kWidth = 512, kHeight = 384;  // without heroes of our own, whose cells lie below that, two of them side by side.

    FigurePage(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders), own_(each_with(graphics, std::make_index_sequence<Heroes::kMost>())) {}

    void open(Quality quality);
    void close();
    // Gives those that can be seen a cell and draws their pictures there. Whoever finds none is drawn by its own Draw event. The light from
    // everywhere gives their black lines its colour.
    // `passed`: steps since the last picture. `dense`: how many pixels of the picture one of the game is wide
    void draw(std::vector<Stand>& stands, const TiltedCamera& camera, const Colour& light, int passed = 1, float dense = 1);
    // Who is drawn in 3D as this one of the players (hero_figure.h)
    HeroFigure& own(int hero) { return own_[static_cast<size_t>(hero)]; }

    // The hollow of his hat in the last picture, from the foot of the drawing.
    HeroFigure::Crown crown(int hero) const;

    // This hero with all that he holds in one picture, or nullptr if he holds nothing. Where both of them shine through something, he must not
    // shine through his sword.
    const Stand* bearer(int hero) const;
    // They have been moved since then.
    void follow(const std::vector<Stand>& stands);

    int colours() const { return canvases_[kColours]; }
    int shapes() const { return canvases_[kShapes]; }  // or 0
    int width() const { return wide_; }  // of both
    int height() const { return tall_; }
    // The part of the page with this figure, from 0 to 1, and where that lies in the flat picture.
    Rectangle part_of(const Stand& stand) const { return part_of(stand, wide_, tall_); }
    static Rectangle part_of(const Stand& stand, int width, int height);  // of a page with this size
    static Rectangle place_of(const Stand& stand);

private:
    template <size_t... kEach>
    static std::array<HeroFigure, sizeof...(kEach)> each_with(Graphics& graphics, std::index_sequence<kEach...>) { return {(static_cast<void>(kEach), HeroFigure(graphics))...}; }
    enum Canvas { kDrawn, kColours, kHeights, kShapes, kCanvases };
    void lay(std::vector<Stand>& stands, const TiltedCamera& camera);
    struct Bearer {
        Stand stand;
        Graphics::Extent borne;     // the size of that picture
        int count = 0;              // how many drawings it has
    };
    void lay_bearer(int hero, const std::vector<Stand>& stands);
    bool find_cell(Stand& stand, const Graphics::Extent& extent);
    HeroFigure* own_of(const Stand& stand);  // or nullptr
    void find_cell_of_own(Stand& stand, const HeroFigure& figure, bool from_behind) const;
    int count_own(size_t before = Heroes::kMost) const;  // of our own that are there. Only they have a cell, in the order of the players.
    float feet_of(const Stand& stand) const;  // the row with the middle between his feet
    void cut_at_doorway(Stand& stand, bool from_behind) const;  // once he is painted
    void cut_to(Stand& stand, const Area& window) const;
    int fine_for(const std::vector<Stand>& stands, const TiltedCamera& camera, float dense);
    void fit(int fine, int count);
    // Whether something has to be drawn there, or else its picture is there already.
    bool use_cell(const Stand& stand, uint64_t picture);
    uint64_t picture_of(const Stand& stand, const Stand& whose) const;
    void draw_on_page(const Graphics::Recording& drawing);
    void add_corners(const Stand& stand, std::vector<Vertex>& to) const;
    void work_out(Canvas to, ShaderSet::Kind shader, Canvas from, const std::vector<Vertex>& corners, const Colour& shade = {});

    Graphics& graphics_;
    const ShaderSet& shaders_;
    int canvases_[kCanvases] = {};
    int x_ = 0, y_ = 0, high_ = 0;  // where the next cell goes, and how high this row of them is
    KeptCells kept_;                // what lies in them
    std::array<HeroFigure, Heroes::kMost> own_;
    float steep_ = 1;  // how steeply the eye looks down at them, 1 for the game's own
    int wide_ = kWidth, tall_ = kHeight, fine_ = 0;
    std::vector<Vertex> corners_, changed_;  // of all cells, on the page, and of those with another picture than before
    Colour shade_{-1, -1, -1};      // of the lines, as they are there
    std::vector<Bearer> bearers_;   // each hero
};

}  // namespace beyond
