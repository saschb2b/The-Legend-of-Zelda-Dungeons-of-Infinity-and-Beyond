#include "view/afloat.h"

#include <algorithm>

#include "view/camera.h"

namespace beyond {

float Afloat::there(double far) {
    constexpr double kFades = 34;
    const double part = std::clamp((far - kNearest) / kFades, 0.0, 1.0);
    return static_cast<float>(part * part * (3 - 2 * part));
}

void Afloat::put(Graphics& graphics, double far) {
    Matrix projection = graphics.matrix(Graphics::kProjection);
    projection.at[6] = 0;
    projection.at[14] = static_cast<float>(2 * TiltedCamera::depth_at(far) - 1);
    graphics.set_matrix(Graphics::kProjection, projection);
}

void Afloat::put_on_floor(Graphics& graphics, const TiltedCamera& camera, double height) {
    Matrix projection = graphics.matrix(Graphics::kProjection);
    camera.put_on_floor(projection, height);
    graphics.set_matrix(Graphics::kProjection, projection);
}

Vertex* Afloat::add(double far) {
    all_.emplace_back();
    all_.back().far = far;
    return all_.back().corners;
}

void Afloat::draw(Graphics& graphics, int texture) {
    constexpr double kTogether = 0.93;  // What is nearly as far away is drawn at once.
    order_.resize(all_.size());
    for (size_t i = 0; i < order_.size(); i++) order_[i] = static_cast<int>(i);
    const auto quad = [&](size_t at) -> const Quad& { return all_[static_cast<size_t>(order_[at])]; };
    std::stable_sort(order_.begin(), order_.end(), [&](int a, int b) { return all_[static_cast<size_t>(a)].far > all_[static_cast<size_t>(b)].far; });
    for (size_t first = 0, last = 0; first < order_.size(); first = last) {
        while (last < order_.size() && quad(last).far >= quad(first).far * kTogether) last++;
        put(graphics, (quad(first).far + quad(last - 1).far) / 2);
        Vertex* const to = graphics.quads(static_cast<int>(last - first), texture);
        for (size_t i = first; i < last; i++) std::copy(quad(i).corners, quad(i).corners + 4, to + 4 * (i - first));
    }
    clear();
}

}  // namespace beyond
