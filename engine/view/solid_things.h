// Things that are solid like the furniture (forms.h). The picture that the game draws of each lies in a place of its own on the canvas of
// the flat pictures, and a model of its form shows it. The shaders are those of scenery. A chest is painted by this view (chest.h).
#pragma once

#include <array>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/camera.h"
#include "view/kept_cells.h"
#include "view/things.h"
#include "view/vector.h"

namespace beyond {

class SolidThings {
public:
    explicit SolidThings(Graphics& graphics) : graphics_(graphics) {}

    void open(bool full) { full_ = full; }  // or coarser, and plants without every leaf, but nets that show pictures of them (plants.h)
    void close();
    void enter(int floor, bool snows, int64_t pictures);  // Each has plants of its own, and in winter others. So many pictures there were up to now.
    // Gives all that can be seen a place on that canvas and draws their pictures on the target, a canvas of their own that has none of the rows
    // above those places. What has the same picture as before stays there. What finds no place any more stands like a card.
    void lay(std::vector<Stand>& stands, const TiltedCamera& camera, KeptCells& kept);
    int height() const { return height_; }  // rows of pixels that are in use there
    // Whether it is a plant (plants.h), which has shaders of its own and needs no picture.
    bool grows(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].variant >= 0; }
    PlantSet plants_of(const Stand& stand) const;  // the pictures that it shows then

    static constexpr int kLidSteps = 16;  // the pictures in which the lid of a chest opens

    // Draws one with the present shader, which gets to know where it stands and where its picture lies. What is carried or thrown is seen as
    // high as in the flat picture. Its shadow lies below it, where it would come down, and a floor mirrors it there.
    enum How { kSeen, kShaded, kMirrored };
    void draw(const Stand& stand, const TiltedCamera& camera, int flat, How how) const;
    // Where the corner lies from which its body is given: the left end of its picture and the row of its foot
    static Vector seen_at(const Stand& stand, const TiltedCamera& camera) { return place_as(stand, stand.form->rows(), camera, kSeen); }
    // The same if it is turned: whatever lies on it is turned around that (turn.h).
    Vector corner_of(const Stand& stand, const TiltedCamera& camera, How how = kSeen) const;
    // Whether it looks right from everywhere, and may turn over in the air. A snow globe has no other side yet.
    static bool is_whole(const Form& form) { return has_orders(form) || form.parts[0].matter == Matter::kLeaves; }
    // Where it touches the floor, from the left end of its picture and from its foot.
    const std::vector<SolidFaces::Foot>& feet(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].feet; }
    // The simple body that throws its shadow (moving_shade.h): its middle from there as well, half of its size on the floor and its height. 0: it throws none.
    struct Hull {
        float x = 0, y = 0, wide = 0, deep = 0, tall = 0;
        bool is_round = false;
    };
    const Hull& hull(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].hull; }

private:
    struct Model {
        Form form;
        int variant = -1;                       // of a plant. Those of flowers follow after those of bushes
        int chest = -1, lid = 0;                // which kind of chest, and how many steps its lid has gone
        int mesh = 0;
        uint32_t seen = 0;                      // so many of its first faces the camera sees
        uint32_t solid = 0, solid_from = 0;     // those that throw a shadow
        uint32_t mirrored = 0, mirrored_from = 0;  // and those that a floor below it shows
        uint32_t flakes_from = 0;                  // of a globe with snow: what sinks in it (snow_globes.h). 0: none
        // One that is turned shows other faces, and in another order. There is a mesh for each way to look at it, as soon as somebody does. 0: not yet
        static constexpr int kWays = 27;
        std::array<int, kWays> turned{};
        uint32_t turned_faces = 0;
        std::vector<SolidFaces::Foot> feet;
        Hull hull;
    };
    static Hull hull_of(const std::vector<Corner>& corners, uint32_t quads, bool grows);
    static Vector place_as(const Stand& stand, int rows, const TiltedCamera& camera, How how);
    int model_of(const Stand& stand);
    Model make_model(const Form& form) const;
    void add_order(Model& model, const Turn& turn) const;
    static bool has_orders(const Form& form) { return form.shape == ThingShape::kPot || form.shape == ThingShape::kSkull; }
    static int way_of(const Turn& turn, double (&eye)[3]);
    Model make_chest(const Stand& stand, int lid) const;
    // `shade` is a coarser shape of it, if that is enough for its shadow.
    void add_faces(std::vector<Corner>& corners, const ShapeFaces& shape, const ShapeFaces* shade, Model& model) const;

    Graphics& graphics_;
    const Tree& plant_of(int variant) const;

    bool full_ = true;
    int floor_ = -1;             // whose plants the models are (flora.h),
    bool snows_ = false;         // and whether snow lies on them. Then lamps are lit in the houses
    int64_t pictures_ = 0;
    std::vector<Model> models_;  // of all forms that have been seen
    int height_ = 0;
    int paint_ = 0;              // the picture of what chests are painted with
};

}  // namespace beyond
