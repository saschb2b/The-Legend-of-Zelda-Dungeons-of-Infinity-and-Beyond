// Things that are solid like the furniture (forms.h). The picture that the game draws of each lies in a place of its own on the canvas of
// the flat pictures, and a model of its form shows it. The shaders are those of scenery. Chests are painted by this view (chest.h), and so are
// clay pots, of which each is a little different (pots.h).
#pragma once

#include <array>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/camera.h"
#include "view/chest.h"
#include "view/kept_cells.h"
#include "view/things.h"
#include "view/vector.h"

namespace beyond {

class SolidThings {
public:
    explicit SolidThings(Graphics& graphics) : graphics_(graphics) {}

    void open(bool full) { full_ = full; }  // or coarser, and plants without every leaf, but nets that show pictures of them (plants.h)
    void close();
    // Each has plants of its own, and in winter and in every other season others. How much one needs lamps there, from 0 to 1, and so many pictures there were
    // up to now. On some days pots are `pumpkins`.
    void enter(int floor, bool snows, float needs_lamps, int64_t pictures, const Season& season = {}, bool pumpkins = false);
    // Gives all that can be seen a place on that canvas and draws their pictures on the target, a canvas of their own that has none of the rows
    // above those places. What has the same picture as before stays there. What finds no place any more stands like a card.
    void lay(std::vector<Stand>& stands, const TiltedCamera& camera, KeptCells& kept);
    int height() const { return height_; }  // rows of pixels that are in use there
    // Whether it is a plant (plants.h), which has shaders of its own and needs no picture.
    bool grows(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].variant >= 0; }
    PlantSet plants_of(const Stand& stand) const;  // the pictures that it shows then
    // Clay pots have a shader of their own (painted_shaders.h). What stands there instead on some days is none.
    bool is_pot(const Stand& stand) const { return stand.form && stand.form->shape == ThingShape::kPot && !pumpkins_; }

    // Draws one with the present shader, which gets to know where it stands and where its picture lies. What is carried or thrown is seen as
    // high as in the flat picture. Its shadow lies below it, where it would come down, and a floor mirrors it there.
    // `kSoft`: only what lies on it as a shade or light, once more, for an eye that goes around the player.
    enum How { kSeen, kSoft, kShaded, kMirrored };
    bool has_soft(const Stand& stand) const { return models_[static_cast<size_t>(stand.model)].has_soft(); }
    void draw(const Stand& stand, const TiltedCamera& camera, int flat, How how) const;
    // So far from its place on the floor something is for each row that the game's picture has it higher: it leans back as all that is drawn does.
    static Vector leaning(const TiltedCamera& camera) {
        const TiltedCamera::Way lean = camera.lean();
        return {static_cast<double>(lean.x), static_cast<double>(lean.y), static_cast<double>(lean.z)};
    }
    // What he has in his hands (Stand::in_hands). An eye that goes around him always sees his drawing from the front, and the middle of a body is as far behind that
    // as for today's eye, which looks to the north: `deep` is where, less than 0.
    static Vector in_hands(const Stand& stand, double deep, const TiltedCamera& camera);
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
    // Exact 3D bounds of the model in world coordinates, optionally including its floor reflection.
    void bounds(const Stand& stand, const TiltedCamera& camera, bool mirrored, float (&low)[3], float (&high)[3]) const;
    // So many pixels nearer is what he has in his hands for such an eye, for its depth only, so that his drawing hides nothing of it.
    static double nearer_in_hands(const Stand& stand, const Hull& hull, const TiltedCamera& camera) { return nearer_in_hands(stand, static_cast<double>(hull.y), static_cast<double>(hull.tall), camera); }
    static double nearer_in_hands(const Stand& stand, double deep, double tall, const TiltedCamera& camera);  // the same with only what counts of that

private:
    struct Model {
        Form form;
        int variant = -1;                       // of a plant. Those of flowers follow after those of bushes
        int chest = -1, lid = 0;                // which kind of chest, and which of the ways that its lid can stand (kLids),
        ChestPieces::Eye eye = ChestPieces::kOver;  // for an eye there (chest.h)
        std::array<ChestPieces::Block, ChestPieces::kPieces> pieces[3];  // Of that: the blocks of faces that move by themselves, in the ranges below,
        std::array<Vector, ChestPieces::kPieces> hinges{};               // and what each turns around (chest.h)
        bool is_painted = false;                // or a clay pot (painted_shaders.h)
        uint8_t crystal = 0;                    // 0: no Matter::kCrystal, 1: crystal/jewel, 2: crystal globe
        bool has_window = false;                // whether any face is painted with of_window()
        bool has_pool = false;                  // whether any face has Matter::kWet with flags >= 128
        bool lit = false;                       // of a door: whether one sees through its heart that a lamp burns behind it
        int pumpkin = -1;                       // which one of them (pumpkins.h)
        int mesh = 0;
        uint32_t seen = 0;                      // so many of its first faces the camera sees,
        uint32_t soft_from = 0;                 // and for an eye that goes around from here on those without a form of their own (is_soft)
        uint32_t solid = 0, solid_from = 0;     // those that throw a shadow
        uint32_t mirrored = 0, mirrored_from = 0;  // and those that a floor below it shows
        uint32_t flakes_from = 0, glass = 0;       // of a globe with snow: what sinks in it (snow_globes.h), 0: none, and the light on its glass behind that
        // One that is turned shows other faces, and in another order. There is a mesh for each way to look at it, as soon as somebody does. 0: not yet
        static constexpr int kWays = 27;
        std::array<int, kWays> turned{};
        uint32_t turned_faces = 0;
        std::vector<SolidFaces::Foot> feet;
        Hull hull;
        float low[3] = {}, high[3] = {};
        bool has_soft() const { return seen > soft_from || flakes_from; }
    };
    static Hull hull_of(const std::vector<Corner>& corners, uint32_t first, uint32_t quads, bool grows);
    static Vector place_as(const Stand& stand, int rows, const TiltedCamera& camera, How how);
    void draw_globe(const Model& model, const Stand& stand, const TiltedCamera& camera, const Vector& at, int flat) const;
    int model_of(const Stand& stand, const TiltedCamera& camera);
    Model make_model(const Form& form, bool lit, int pumpkin) const;
    void add_order(Model& model, const Turn& turn) const;
    static bool has_orders(const Form& form) { return form.shape == ThingShape::kPot || form.shape == ThingShape::kSkull; }
    static int way_of(const Turn& turn, double (&eye)[3]);
    // A pumpkin that he holds upright does not light the ground at its foot any more, as one that is turned.
    static bool is_in_air(const Stand& stand, const Model& model) { return !stand.turn.is_none() || (stand.borne && model.pumpkin >= 0); }
    bool is_one_sided(int chest) const;
    Model make_chest(const Stand& stand, int lid, ChestPieces::Eye eye) const;
    Model make_pot(const Form& form) const;
    enum Range { kForSeen, kForSoft, kForMirror };
    void draw_chest(const Model& model, const Stand& stand, const Vector& at, int flat, Range range) const;
    // `shade` is a coarser shape of it, if that is enough for its shadow.
    void add_faces(std::vector<Corner>& corners, const ShapeFaces& shape, const ShapeFaces* shade, Model& model, const ChestPieces* pieces = nullptr) const;

    Graphics& graphics_;
    const Tree& plant_of(int variant) const;

    bool full_ = true;
    int floor_ = -1;             // whose plants the models are (flora.h),
    bool snows_ = false;         // and whether snow lies on them
    float needs_lamps_ = 0;
    bool around_ = false;        // They have all their sides (all_around.h)
    Season season_;
    bool pumpkins_ = false;      // they stand in the place of pots
    int64_t pictures_ = 0;
    std::vector<Model> models_;  // of all forms that have been seen
    int height_ = 0;
    int paint_ = 0;              // the picture of what chests are painted with
};

}  // namespace beyond
