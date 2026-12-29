#pragma once

#include "view/look.h"

namespace beyond {

class IceDrawing {
public:
    IceDrawing(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}
    ~IceDrawing();
    IceDrawing(const IceDrawing&) = delete;
    IceDrawing& operator=(const IceDrawing&) = delete;
    void draw(const Frame& frame, float mark);

private:
    Graphics& graphics_;
    const ShaderSet& shaders_;
    int mesh_ = 0;
    std::vector<Corner> corners_;
};

}  // namespace beyond
