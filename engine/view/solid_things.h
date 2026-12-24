// Things that are solid like the furniture (forms.h). The picture that the game draws of each lies in a place of its own on the canvas of
// the flat pictures, and a model of its form shows it. The shaders are those of scenery.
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

    void open(bool leaves) { leaves_ = leaves; }  // whether plants have every leaf, or are nets that show pictures of them (plants.h)
    void close();
    // Gives all that can be seen a place on that canvas, which is the target, and draws their pictures there. What finds no place any
    // more stands like a card.
    void lay(std::vector<Stand>& stands, const TiltedCamera& camera);
    int height() const { return height_; }  // rows of pixels that are in use there
    // Whether it is a plant (plants.h), which has shaders of its own and needs no picture.
    bool grows(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].variant >= 0; }

    // Draws one with the present shader, which gets to know where it stands and where its picture lies. What is carried or thrown is seen as
    // high as in the flat picture. Its shadow lies below it, where it would come down, and a floor mirrors it there.
    enum How { kSeen, kShaded, kMirrored };
    void draw(const Stand& stand, const TiltedCamera& camera, int flat, How how) const;
    // Where it touches the floor, from the left end of its picture and from its foot.
    const std::vector<SolidFaces::Foot>& feet(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].feet; }

private:
    struct Model {
        Form form;
        int variant = -1;  // of a plant
        int mesh = 0;
        uint32_t quads = 0;
        std::vector<SolidFaces::Foot> feet;
    };
    int model_of(const Stand& stand);

    Graphics& graphics_;
    bool leaves_ = true;
    std::vector<Model> models_;  // of all forms that have been seen
    int height_ = 0;
};

}  // namespace beyond
