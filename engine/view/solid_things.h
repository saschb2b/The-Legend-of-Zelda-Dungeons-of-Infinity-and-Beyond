// Things that are solid like the furniture (forms.h). The picture that the game draws of each lies in a place of its own on the canvas of
// the flat pictures, and a model of its form shows it. The shaders are those of scenery. A chest is painted by this view (chest.h).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/camera.h"
#include "view/things.h"

namespace beyond {

class SolidThings {
public:
    explicit SolidThings(Graphics& graphics) : graphics_(graphics) {}

    void open(bool full) { full_ = full; }  // or coarser, and plants without every leaf, but nets that show pictures of them (plants.h)
    void close();
    void enter(int floor);  // Each has plants of its own.
    // Gives all that can be seen a place on that canvas, which is the target, and draws their pictures there. What finds no place any
    // more stands like a card. A target of their own has none of the rows that lie above those places.
    void lay(std::vector<Stand>& stands, const TiltedCamera& camera, int above = 0);
    int height() const { return height_; }  // rows of pixels that are in use there
    // Whether it is a plant (plants.h), which has shaders of its own and needs no picture.
    bool grows(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].variant >= 0; }

    static constexpr int kLidSteps = 16;  // the pictures in which the lid of a chest opens

    // Draws one with the present shader, which gets to know where it stands and where its picture lies. What is carried or thrown is seen as
    // high as in the flat picture. Its shadow lies below it, where it would come down, and a floor mirrors it there.
    enum How { kSeen, kShaded, kMirrored };
    void draw(const Stand& stand, const TiltedCamera& camera, int flat, How how) const;
    // Where it touches the floor, from the left end of its picture and from its foot.
    const std::vector<SolidFaces::Foot>& feet(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].feet; }

private:
    struct Model {
        Form form;
        int variant = -1;                       // of a plant. Those of flowers follow after those of bushes
        int chest = -1, lid = 0;                // which kind of chest, and how many steps its lid has gone
        int mesh = 0;
        uint32_t seen = 0, solid = 0;           // so many of its first faces the camera sees, and so many throw a shadow
        uint32_t mirrored = 0, mirrored_from = 0;  // those that a floor below it shows
        std::vector<SolidFaces::Foot> feet;
    };
    int model_of(const Stand& stand);
    Model make_model(const Form& form) const;
    Model make_chest(const Stand& stand, int lid) const;
    void add_faces(std::vector<Corner>& corners, const ShapeFaces& shape, Model& model) const;

    Graphics& graphics_;
    bool full_ = true;
    int floor_ = -1;             // whose plants the models are (flora.h)
    std::vector<Model> models_;  // of all forms that have been seen
    int height_ = 0;
    int paint_ = 0;              // the picture of what chests are painted with
};

}  // namespace beyond
