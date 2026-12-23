// What stands on a floor, upside down below its feet, for floors that mirror: water, puddles and polished stone. The shader of the
// relief mixes it into them. There is one picture for each of the two floors, side by side on one canvas.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/camera.h"
#include "view/rooms.h"
#include "view/scenery_look.h"
#include "view/shader_set.h"
#include "view/things.h"

namespace beyond {

class Mirror {
public:
    Mirror(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    // `scale` is that of the scene. What water mirrors needs no more than half as many pixels.
    void open(int scale);
    void close();

    struct Sources {
        const TiltedCamera& camera;
        const Atlas& atlas;
        int flat;  // the canvas with the flat pictures
        const std::vector<Stand>& stands;
        const SceneryLook& scenery;
    };
    void draw(const Sources& from);
    int canvas() const { return canvas_; }  // 0 while nothing mirrors

private:
    void draw_scenery(const Sources& from, bool upper, double first, double last);
    void look(const TiltedCamera& camera, const Matrix& view);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int density_ = 1;  // pixels in a row for each one of the flat picture
    int canvas_ = 0;
};

}  // namespace beyond
