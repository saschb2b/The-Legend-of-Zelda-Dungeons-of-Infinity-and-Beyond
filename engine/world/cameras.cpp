#include "world/cameras.h"

namespace beyond {

Camera& Cameras::make(float x, float y, float width, float height) {
    cameras_.push_back(std::make_unique<Camera>());
    Camera& camera = *cameras_.back();
    camera = {static_cast<int>(cameras_.size()) - 1, x, y, width, height, 0};
    return camera;
}

void Cameras::remove(int id) {
    if (find(id)) cameras_[static_cast<size_t>(id)].reset();
}

Camera* Cameras::find(int id) {
    const size_t place = static_cast<size_t>(id);
    return place < cameras_.size() ? cameras_[place].get() : nullptr;
}

}  // namespace beyond
