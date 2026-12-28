// Draws the windows in the walls of the rooms (windows.h): a frame, the recess, and small panes in it with the sky behind them. Those that the game has
// drawn get a body here as well, so that all of them are one family.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

struct WindowLook;

class WindowDrawing {
public:
    WindowDrawing(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void close();
    void draw(const Frame& frame);  // right after the walls

private:
    void begin(const Frame& frame);
    void draw_window(const RoomWindow& window, const Lighting::Room& light, const WindowLook& look, float sun);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int plane_ = 0, rows_ = 0;  // a mesh that all of them share, and in how many pieces one above the other
};

}  // namespace beyond
