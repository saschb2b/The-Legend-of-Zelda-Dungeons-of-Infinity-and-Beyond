// What happens to the finished scene: the focus of a lens, everything that shines in the air, dark corners and grading.
#pragma once

#include <array>
#include <cstdint>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/fitting.h"
#include "view/lighting.h"
#include "view/shader_set.h"
#include "view/stage.h"
#include "view/strikes.h"
#include "view/upper_storey.h"
#include "view/window_picture.h"

namespace beyond {

class Lens {
public:
    Lens(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // The canvases, for a scene of this size in pixels of the game. Those of the widest blur are `wide` times smaller than that.
    void open(int width = 256, int height = 224, int wide = 2);
    void fit(int width, int height);  // others in their place, for one of another size. It goes on where it was
    void close();

    // Keeps the middle of the picture sharp and the surroundings of two rows, from 0 to 1: the player's, and that of the boss who is
    // furthest away. Between `walls` (1) more of the far end is sharp than outside (0). `part` is how much of the way there the lens turns in
    // this picture.
    void focus(double first, double last, double boss, double walls, double part);
    // The rows that are sharp, from 0 to 1, and how far from them the blur has all of its strength
    struct Rows {
        double first = 0.27, last = 0.80, way = 0.30;  // whatever the player does
    };
    void focus_on(const Rows& rows) { rows_ = rows; }  // these at once
    // Those of the game's picture where a window shows so much more above and below it. With `full`, a tall window keeps the extended view sharp too.
    static Rows within(const TiltedCamera::Sides& around, const Rows& rows, bool full = false);
    // Where a crown before the castle covers only a part of a pixel, the row of that pixel is between those of both (Graphics::set_alpha_mark). It has as
    // much air before it as there is of the crown in it, or a black line would run around that: none up to this row, and all of it 1 / `part` after that.
    struct Edge {
        double row, part;
    };
    static Edge edge_before(const TiltedCamera& camera);

    struct Sources {
        int scene;    // its canvas
        const TiltedCamera& camera;
        const Lighting& lighting;
        const Stage& stage;
        int64_t time;
        double blur;  // how strong, from 0 to 1
        // For a camera that looks far over the land (valley.h): the light of the air before that
        Colour air = {};
        float glow = 1, behind = -1;  // how much of the light around lamps can be seen that are further back than this row of the land
        // A scene with very few pixels gets all this in its own size, which takes far less time, and is enlarged after that: so many times, for pixels that
        // stay sharp, or 1 for soft ones. 0: it has enough of them.
        Density enlarged = {0, 0};
        float early = 0;  // so many steps before that time (between.h)
        int depths = 0;  // of the scene, for an eye that goes around the player (TiltedCamera::Follow): how far away everything is
        // Where that sees the horizon the air begins so far away, 1 / the way after which most of it is there, and how much there is at most (Horizon::Air)
        struct Far {
            float begins = 0, thicker = 0, most = 0;
        } far = {};
        const WindowPicture* around = nullptr;  // what the window shows of it beside the game's picture, if it does
        bool full_view = false;                 // whether the extended view stays bright and sharp to the edges of the window
        const Strikes* strikes = nullptr;       // what comes at the player from where such an eye does not look
        float light = 1;                 // what is left on the way through the dark between two rooms
        std::array<UpperStorey::Pillar, 2> pillars{};  // which stand before the room, and hide the light in the air behind them. Those without any height are not there
    };
    // Draws the game's own picture into this part of the room, as the present view shows it.
    void draw(const Sources& from, const Rectangle& to);
    // A canvas with the last scene, softly, for what water mirrors in the next one. 0 if there was none, or it went with the context.
    int blurred() const { return graphics_.is_blank(canvases_[kSoft]) ? 0 : canvases_[kSoft]; }

private:
    // The scene, blurred in two steps, and from that a much wider blur: of everything, or of what shines together with the rest of the
    // air. They are as large on every screen, so the blur looks the same everywhere.
    // The two after that are only drawn while a moment is staged, and blur the first ones once more. The last two are only there for a display with
    // HDR: what is brighter than white, as blurred as the first ones.
    enum Canvas { kSoftAcross, kSoft, kWideAcross, kWide, kSofterAcross, kSofter, kLightAcross, kLight, kCanvases };

    int add_canvas(int width, int height);
    int reduce(const Sources& from, bool is_far);
    int gather(int scene, int& canvas, ShaderSet::Kind shader, float most = 0, const Sources* far = nullptr, Canvas as_large_as = kSoft);
    void enlarge(const Sources& from, const Rectangle& to);
    void show(const Sources& from, int picture, const Rectangle& to, int cells);
    int soften(int source, Canvas canvas, ShaderSet::Kind shader, float step, const Sources* from = nullptr);
    void put_pillars(const Sources& from);
    void use_air(const Sources& from);
    void put_far(const Sources& from);
    void put_stage(const Sources& from, int softer);
    void put_depths(const Sources& from);
    void put_strikes(const Sources& from);
    void draw_strikes(const Sources& from, const Rectangle& to);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    int canvases_[kCanvases] = {}, reduced_ = 0, light_ = 0, small_ = 0, shining_ = 0, wide_ = 2;
    int soft_ = 0;                  // the one with the soft scene of this picture
    Rows rows_;                     // of the game's picture
};

}  // namespace beyond
