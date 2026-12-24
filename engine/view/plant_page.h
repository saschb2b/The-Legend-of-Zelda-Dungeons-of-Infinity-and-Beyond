// The pictures of trees and bushes and of what a meadow is made of, for the lighter qualities, whose graphics processors cannot draw every
// leaf of a forest and work out every blade for each picture.
//
// Each kind of plant is drawn here once with all of its leaves (plants.h), as the camera sees it. The scene shows that on a net of a few
// quads. The wind moves the corners of the net as it moves the boughs, and the light on them is worked out for the crown as a whole. What
// makes each leaf lighter or darker than the crown lies in the picture, and so do the colours of the area. Below them lie the pictures of the
// meadow (meadow_pictures.h). So all that grows is drawn with one shader and one canvas, and a whole forest with its grass goes to the
// graphics processor at once.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/meadow_pictures.h"
#include "view/plants.h"
#include "view/shader_set.h"

namespace beyond {

class PlantPage {
public:
    static constexpr int kWidth = kPlantCanvasWidth;  // in pixels of the game
    static constexpr int kHeight = kPlantCanvasBottom + (MeadowPictures::kCount + MeadowPictures::kInRow - 1) / MeadowPictures::kInRow * MeadowPictures::kHeight;

    PlantPage(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void close();
    // Before they are drawn: from where one sees them. The nets have to be made for the same.
    void look_from(const PlantSight& sight) { sight_ = sight; }
    // Draws all of them, unless they are there already, as fine as the scene is and as wet.
    void draw(const Frame& frame);
    int canvas() const { return canvas_; }
    // Tells the present shader, which is that of nets or of their shadows, where they lie.
    void put_cells() const;

private:
    void draw_plant(const std::vector<Corner>& corners, PlantPicture picture, int variant, const Tree& tree);
    void draw_meadow();

    Graphics& graphics_;
    const ShaderSet& shaders_;
    int canvas_ = 0;
    Density density_;
    float wet_ = 0;
    int floor_ = -1;
    PlantSight sight_;
};

}  // namespace beyond
