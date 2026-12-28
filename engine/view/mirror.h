// What stands on a floor, upside down below its feet, for floors that mirror: water, puddles and polished stone. The shader of the
// relief mixes it into them. There is one picture for each of the two floors, side by side on one canvas, and below them only the walls: all of them at
// water, and at a floor that carries light what is close to it. Indoors it fades with the height of a
// thing over the floor: polished stone is no mirror, and shows best what is close to it.
//
// In the light quality nothing mirrors but the puddles of the forest, and all they show is the castle far behind it. In the smallest they show nothing
// but the sky, and there is no canvas.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/far_castle.h"
#include "view/fireworks_drawing.h"
#include "view/left_out.h"
#include "view/look.h"
#include "view/quality.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/water.h"
#include "view/water_sight.h"

namespace beyond {

class Thinning;

class Mirror {
public:
    Mirror(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms, const Water& water)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), water_(water), castle_(graphics, shaders, rooms), sparks_(graphics, shaders) {}

    // For a camera that shows so much, and a scene of this height. What water mirrors needs no more than half as many pixels.
    void open(Quality quality, int wide, int high, int height, bool in_depth = false);
    void close();
    // Whether anything in this picture mirrors. For an eye that goes around the player it has to be asked before every picture that is drawn: only what the
    // water before that shows is drawn then (water_sight.h).
    bool finds_water(const Frame& frame);
    // `thinning`: for that eye, what is gone before it. Its picture goes as well.
    void draw(const Frame& frame, const Thinning* thinning = nullptr);
    void leave();  // for a picture in which nothing mirrors
    int canvas() const { return canvas_; }  // 0: there is none

private:
    void draw_floor(const Frame& frame, bool upper);
    void draw_stand(const Frame& frame, bool upper, const Stand& stand);
    bool is_seen(const Frame& frame, const Stand& stand) const;
    bool shows(const Rectangle& thing) const;
    void find_hidden(const RoomModel& room);
    void draw_scenery(const Frame& frame, bool upper, double from, double to);
    void draw_body(const Frame& frame, bool upper, const Stand& stand);
    void draw_figure(const Frame& frame, const Stand& stand);
    void draw_meadow(const Frame& frame, bool upper);
    void draw_walls(const Frame& frame, bool upper);
    static ShaderSet::Kind shader_of(Props::Kind kind) { return kind == Props::kPlants ? ShaderSet::kPlantMirrored : ShaderSet::kBodyMirrored; }
    void use(const Frame& frame, bool upper, ShaderSet::Kind shader);
    void end();
    void look_at(const TiltedCamera& camera, const Matrix& view);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    const Water& water_;
    FarCastle castle_;
    FireworksDrawing sparks_;
    WaterSight sight_;               // for an eye that goes around the player,
    struct Hidden {
        const RoomModel* room = nullptr;
        LeftOut quads;
    };
    std::vector<Hidden> hidden_;     // and of each of the rooms that are drawn, of which there are so many, what nobody sees in any water
    size_t shown_ = 0;
    const Thinning* thinning_ = nullptr;
    bool is_around_ = false;
    double north_ = 0, south_ = 0;  // between these rows stands what they show
    bool has_floors_ = false;     // and not only the castle
    bool has_depths_ = false;     // for an eye that goes around the player
    float fades_ = 0;             // for every pixel of height
    int width_ = 0, height_ = 0;  // of the picture of one floor on the canvas
    int canvas_ = 0;
};

}  // namespace beyond
