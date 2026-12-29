// What lies out of reach behind the wall of the title's place: the castle without an end (endless_castle.h), banks of clouds between its
// towers, and the storm above them. On most evenings it is no more than a shade with a few lights. Lightning shows for a moment how large
// it is.
//
// It is drawn from the back to the front, each layer of towers with the clouds before it.
#pragma once

#include <array>
#include <vector>

#include "draw/drawing.h"
#include "view/camera.h"
#include "view/far_builder.h"
#include "view/fireworks.h"
#include "view/fireworks_drawing.h"
#include "view/mood.h"
#include "view/night.h"
#include "view/quality.h"
#include "view/shader_set.h"

namespace beyond {

class Heights {
public:
    // `sprite` is the number of the picture with all parts of the castle (tools/place_far.py).
    Heights(Drawing& drawing, const ShaderSet& shaders, int sprite) : drawing_(drawing), graphics_(drawing.graphics), shaders_(shaders), sprite_(sprite), sparks_(drawing.graphics, shaders) {}

    // Those that it draws with in this quality.
    std::vector<int> shaders(Quality quality);
    // One pixel of the game is so many of the window: a small one shows the castle from a picture that is not as fine.
    void open(Quality quality, double unit);
    void close();
    // A portion of what takes long. False if nothing was left to do.
    bool prepare();

    struct View {
        const TiltedCamera& camera;
        const Night& night;
        double time = 0;    // in steps
        double clouds = 0;  // how many of them hang between the towers, from 0 to 1, for a camera that comes through them,
        double veil = 0;    // and how much of what is behind these it sees no more
        double land = 1;    // the row of the picture where the ground before the castle begins, from 0 to 1
        const Fireworks& fireworks;
        bool steady;
        double aspect = 1;  // how much wider than high the window is
        std::array<double, 4> name{};  // the middle of our logo in parts of the picture, and half its size
    };
    // The light of the air there, which lies before everything that is far away.
    static Colour air(const Night& night, const Fireworks& fireworks);
    // Over the whole view, which has the size of the camera's picture.
    void draw(const View& view);
    // Only its towers, with the air before them, for an eye that looks from any side (horizon.h). For that they are so far away, like the sky.
    static constexpr double kSky = 5990;
    void draw_around(const View& view);

private:
    void add_shaders();
    void make_page();
    void paint_clouds();
    void begin_castle(const View& view, float clear);  // how much more of its light one sees than from the furthest towers
    void draw_castle(double north, double south);
    void draw_storm(const View& view);
    void put_sky(const View& view, const Rectangle& to);
    // From one height to another, at a row of the castle
    void draw_bank(const View& view, double y, double low, double high, double much, const Colour& colour, double above, double below);
    void draw_veil(const View& view);
    // Where a burst opens in the room of the game, how large it gets there, and where the picture shows that.
    struct Opened {
        double x = 0, z = 0, radius = 0;
        TiltedCamera::Point at{};
    };
    static Opened place_of(const View& view, const Fireworks::Burst& burst);
    void draw_fireworks(const View& view);
    void draw_glow(const View& view, const Fireworks::Burst& burst, double strength);

    Drawing& drawing_;
    Graphics& graphics_;
    const ShaderSet& shaders_;
    const int sprite_;
    FireworksDrawing sparks_;
    Quality quality_ = Quality::kSmallest;
    bool is_fine_ = false;
    int stage_ = 0;          // how much of it is made
    int page_ = 0, clouds_ = 0, mesh_ = 0;
    std::vector<FarBuilder::Piece> pieces_;
    int castle_ = -1, painter_ = -1, storm_[2] = {-1, -1}, bank_[2] = {-1, -1};
    Matrix flat_[2];         // the view and the projection for what covers the picture
    Colour air_;             // as bright as it is now
    float row_ = 0;          // that of everything here for the lens (Valley::row_behind)
};

}  // namespace beyond
