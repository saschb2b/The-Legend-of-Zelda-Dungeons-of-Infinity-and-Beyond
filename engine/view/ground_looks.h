// What the ground looks like at one place: the colour of a stone and how its edge falls, moss in a joint, the fibres of a board. ground_painter.h
// asks for every texel. ground_soft.h and ground_cloth.h do the same for sand and earth, and for carpets and inlays.
//
// Which stones lie there and what hue they have is the game's (ground_slabs.h). Here they get their body, and ground_styles.h has all numbers of that.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "view/grit.h"
#include "view/ground.h"
#include "view/ground_age.h"
#include "view/ground_boards.h"
#include "view/ground_carving.h"
#include "view/ground_cloth.h"
#include "view/ground_paint.h"
#include "view/ground_silt.h"
#include "view/ground_slabs.h"

namespace beyond {

class GroundLooks {
public:
    // Both have to stay. `fine` texels lie side by side in a pixel.
    GroundLooks(const GroundPlan& ground, const Grit& grit, int fine);

    // Reads the drawing in these rows of pixels, and a little around them. `shade` wants that to be done.
    void read(int top, int bottom);
    // `edge` is how far inside of the slab the place lies, or below 0 how far outside of the next one, if there is any.
    GroundTexel shade(const GroundPlace& here, float edge, const Slab* slab, uint8_t ground) const;
    const GroundStyle* dusty() const { return dusty_; }  // the ground whose dust lies on all of this floor, or nothing

private:
    GroundTexel shade_stone(const GroundPlace& here, float edge, const Slab& slab) const;
    GroundTexel shade_joint(const GroundPlace& here, float edge, const GroundStyle& style) const;
    GroundTexel shade_earth(const GroundPlace& here, float edge) const;
    GroundTexel shade_teeth(const GroundPlace& here) const;
    void carve(const GroundPlace& here, const GroundStyle& style, float worn, GroundTexel& texel) const;
    void add_verge(const GroundPlace& here, float wide, GroundTexel& texel) const;
    // How much of what lies around a place each piece of an inlay has, and how strong the lines of a drawing are there, from 0 to 1
    void weigh(const GroundPlace& here, float (&votes)[kKerbPieces]) const;
    float mark_at(const GroundPlace& here) const;

    const GroundPlan& ground_;
    const Grit& grit_;
    const int fine_;
    const float calm_;  // The lighter qualities paint what light does on slopes (GroundPainter::finish_row). So much of light and shade that a drawing has as well is enough there.
    const GroundStyle* beside_;          // a path: the soil of a garden, the clay of a cave or the rock of a mine
    float weights_[4][3];                // of every texel of a pixel: how much the pixel before it counts, its own and the next one
    std::vector<uint8_t> read_;          // which rows of pixels are read
    std::vector<uint8_t> marks_;         // of every pixel: which piece of an inlay it shows, or how bright it is in its drawing,
    std::vector<uint8_t> inner_;         // and whether the same kind of ground lies all around it
    std::unique_ptr<GroundCarving> carving_;  // in the catacombs
    std::unique_ptr<GroundSilt> silt_;        // in the sewers
    std::unique_ptr<BorderBoards> border_;    // in the houses of the village
    const GroundStyle* dusty_ = nullptr;      // the ground whose dust lies on all of this floor
    const GroundTraces traces_;
};

}  // namespace beyond
