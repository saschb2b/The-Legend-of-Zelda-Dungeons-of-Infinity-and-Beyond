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
#include "view/fitting.h"
#include "view/look.h"
#include "view/meadow_pictures.h"
#include "view/plants.h"
#include "view/shader_set.h"

namespace beyond {

class PlantPage {
public:
    static constexpr int kWidth = kPlantCanvasWidth;  // in pixels of the game
    static constexpr int kMeadowBottom = kPlantCanvasBottom + (MeadowPictures::kCount + MeadowPictures::kInRow - 1) / MeadowPictures::kInRow * MeadowPictures::kHeight;
    static_assert(kMeadowBottom == kForestCanvasTop);
    static constexpr int height(int floor) { return floor == 0 ? kForestCanvasBottom : kMeadowBottom; }

    PlantPage(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void close();
    // Before they are drawn: from where one sees them. The nets have to be made for the same.
    void look_from(const PlantSight& sight) { sight_ = sight; }
    // What they are drawn for: as fine as this scene is, which has so many rows, as wet as it is there, and with the green of a floor of the game.
    // For a camera that looks far over the land, and shows them in all sizes, only the rows count, and there are smaller copies as well.
    struct Kind {
        Density density;
        int rows = 0;
        float wet = 0;
        int floor = 0;
        bool snows = false;  // on that floor
        Season season = {};  // there, too
    };
    void begin();  // a picture: lets go of what only the last one needed
    // From now on they are for this. Those for something else go.
    void draw_for(const Kind& kind);
    // Draws some of them, unless they are there already.
    void draw(PlantSet wanted) {
        while (prepare(wanted)) {}
    }
    // The same before anybody sees them, one plant each time. False if nothing was left to do.
    bool prepare(PlantSet wanted);
    bool lacks(PlantSet wanted) const;  // whether one of these is missing
    int canvas() const { return canvas_; }
    // Tells the present shader, which is that of nets or of their shadows, where they lie.
    void put_cells() const;

private:
    struct Part {
        Tree tree;                                  // whose picture is the hedge's if it is one of these
        int variant = 0;
        bool has_foot = false, has_crown = false;   // Some trees have the same tub.
        int wood = 0;                               // the trunk it stands on
        PlantSet pictures() const { return (has_foot ? only(tree.foot) : kNoPlants) | (has_crown ? only(tree.picture) : kNoPlants); }
    };
    // The title has other trees (grove.h). It shows these only at the end of its way into the game, from where that sees them.
    PlantSight sight_of(const Tree& tree) const { return tree.trunk > 0 ? PlantSight() : sight_; }
    void list_parts();
    void draw_part(const Part& part);
    void draw_plant(const std::vector<Corner>& corners, PlantPicture picture, int variant, const Tree& tree);
    void draw_meadow();

    Graphics& graphics_;
    const ShaderSet& shaders_;
    int canvas_ = 0;
    Density density_;
    float wet_ = 0;
    int floor_ = -1;
    bool snows_ = false;
    Season season_;
    PlantSight sight_;
    std::vector<Part> parts_;  // that are still missing, the first one last. The meadow comes after them
    bool has_meadow_ = false;
    std::vector<int> drawn_;   // models. Until the picture is sent the graphics still need them
};

}  // namespace beyond
