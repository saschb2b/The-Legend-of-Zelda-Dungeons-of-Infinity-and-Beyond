#include "view/wall_meshes.h"

#include <utility>

#include "view/props.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {
bool is_same(const CarvingSpot& a, const CarvingSpot& b) {
    return a.along == b.along && a.down == b.down && a.out == b.out && a.stretch == b.stretch && a.first == b.first && a.last == b.last &&
        a.shaded == b.shaded;
}
}  // namespace

void WallMeshes::close() {
    for (const Entry& entry : entries_) graphics_.remove_block(entry.mesh.number);
    entries_.clear();
}

const WallMeshes::Mesh* WallMeshes::find(const void* what, const WallFrame& frame, const CarvingSpot& spot) const {
    for (const Entry& entry : entries_) {
        if (entry.what == what && is_same(entry.spot, spot) && entry.frame.is_like(frame)) return &entry.mesh;
    }
    return nullptr;
}

void WallMeshes::go_around(std::vector<Corner>& corners) {
    for (size_t i = 0; i + 3 < corners.size(); i += 4) std::swap(corners[i + 2], corners[i + 3]);
}

const WallMeshes::Mesh& WallMeshes::keep(const void* what, const WallFrame& frame, const CarvingSpot& spot, std::vector<Corner> corners,
                                         std::vector<uint32_t> ends) {
    go_around(corners);
    entries_.push_back({what, spot, frame, {graphics_.add_mesh(corners.data(), corners.size() / 4), std::move(ends)}});
    return entries_.back().mesh;
}

const WallMeshes::Mesh& WallMeshes::carving(const Carving& carving, const WallFrame& frame, const CarvingSpot& spot) {
    const WallFrame own = from_corner(frame);
    if (const Mesh* const known = find(&carving, own, spot)) return *known;
    std::vector<Corner> corners;
    std::vector<uint32_t> ends = add_carving(carving, own, spot, static_cast<double>(Props::kOverhead), corners);
    return keep(&carving, own, spot, std::move(corners), std::move(ends));
}

const WallMeshes::Mesh& WallMeshes::opening(const WallFrame& frame, const Rectangle& part) {
    const WallFrame own = from_corner(frame);
    const CarvingSpot spot{static_cast<double>(part.left), static_cast<double>(part.top), 0, static_cast<double>(part.right)};
    if (const Mesh* const known = find(nullptr, own, spot)) return *known;
    std::vector<Corner> corners;
    for (int i = 0; i < 4; i++) {
        const WallFrame::Place at = own.at(static_cast<double>(i % 2 ? part.right : part.left), static_cast<double>(i / 2 ? part.bottom : part.top), 0);
        corners.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), 0xffffffff, 0, 0});
    }
    return keep(nullptr, own, spot, std::move(corners), {1});
}

void WallMeshes::put_place(const WallFrame& frame, const Atlas& atlas) const {
    const float left = static_cast<float>(frame.left()), top = static_cast<float>(frame.top());
    const Area area = atlas.area(Atlas::kScenery);
    put(graphics_, "Stands", {left, top, 0});
    put(graphics_, "Flat", {atlas.x - left, atlas.y - top, static_cast<float>(area.x), static_cast<float>(area.y)});
}

}  // namespace beyond
