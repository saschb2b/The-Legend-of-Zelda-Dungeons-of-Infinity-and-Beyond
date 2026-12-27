// What stands on a floor, upside down below its feet, for floors that mirror: water, puddles and polished stone. The shader of the
// relief mixes it into them. There is one picture for each of the two floors, side by side on one canvas, and below them only the walls: all of them at
// water, and at a floor that carries light what is close to it. Indoors it fades with the height of a
// thing over the floor: polished stone is no mirror, and shows best what is close to it.
//
// In the light quality nothing mirrors but the puddles of the forest, and all they show is the castle far behind it. In the smallest they show nothing
// but the sky, and there is no canvas.
#pragma once

#include "draw/graphics.h"
#include "view/far_castle.h"
#include "view/fireworks_drawing.h"
#include "view/look.h"
#include "view/quality.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/water.h"

namespace beyond {

class Mirror {
public:
    Mirror(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms, const Water& water)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), water_(water), castle_(graphics, shaders, rooms), sparks_(graphics, shaders) {}

    // For a camera that shows so much, and a scene of this height. What water mirrors needs no more than half as many pixels.
    void open(Quality quality, const TiltedCamera& camera, int height);
    void close();
    void draw(const Frame& frame);
    void leave();  // for a picture in which nothing mirrors
    int canvas() const { return canvas_; }  // 0: there is none

private:
    void draw_floor(const Frame& frame, bool upper);
    bool is_seen(const Frame& frame, const Stand& stand) const;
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
    bool has_floors_ = false;     // and not only the castle
    float fades_ = 0;             // for every pixel of height
    int width_ = 0, height_ = 0;  // of the picture of one floor on the canvas
    int canvas_ = 0;
};

}  // namespace beyond
