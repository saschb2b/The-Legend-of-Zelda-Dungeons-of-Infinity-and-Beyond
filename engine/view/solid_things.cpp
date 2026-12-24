#include "view/solid_things.h"

#include <algorithm>

#include "view/plants.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr int kGap = 8;  // between two pictures. The shaders look so far around a pixel

bool is_same(const Solid& a, const Solid& b) {
    return a.body == b.body && a.matter == b.matter && a.left == b.left && a.right == b.right && a.back == b.back && a.top == b.top &&
        a.front == b.front && a.foot == b.foot && a.on == b.on && a.high == b.high;
}
bool is_same(const Form& a, const Form& b) {
    return a.width == b.width && a.height == b.height && a.flags == b.flags && a.below == b.below &&
        std::equal(a.parts, a.parts + Form::kParts, b.parts, [](const Solid& one, const Solid& other) { return is_same(one, other); });
}

// Whether something of it, or of its shadow, may lie in the picture.
bool is_seen(const Stand& stand, const TiltedCamera& camera) {
    constexpr double kAside = 24, kAbove = 40, kBelow = 60;
    return stand.left < camera.x + camera.width() + kAside && stand.left + stand.form->width > camera.x - kAside &&
        stand.top < camera.south() + kAbove && stand.top + stand.form->height > camera.north() - kBelow;
}

}  // namespace

void SolidThings::close() {
    for (const Model& model : models_) graphics_.remove_block(model.mesh);
    models_.clear();
}

int SolidThings::model_of(const Stand& stand) {
    const Form& form = *stand.form;
    const int variant = form.parts[0].matter == Matter::kLeaves ? stand.instance % kTreeVariants : -1;
    for (size_t i = 0; i < models_.size(); i++) {
        if (models_[i].variant == variant && is_same(models_[i].form, form)) return static_cast<int>(i);
    }
    SolidPlace place;
    place.rows = form.rows();
    place.flags = form.flags;
    SolidFaces faces;
    add_solids(form.parts, form.count_parts(), place, faces);
    if (form.below > 0) {
        Solid lying;
        lying.body = Solid::kFlat;
        lying.matter = Matter::kFigure;
        lying.right = form.width;
        lying.back = lying.top = static_cast<uint8_t>(form.rows());
        lying.front = lying.foot = form.height;
        add_solids(&lying, 1, place, faces);
    }
    if (variant >= 0) {
        const std::vector<Corner> plant = (leaves_ ? grow_tree(bush(), variant) : grow_net(bush(), variant)).crown;
        const uint32_t leaves = static_cast<uint32_t>(plant.size() / 4);
        models_.push_back({form, variant, graphics_.add_mesh(plant.data(), leaves), leaves, std::move(faces.feet)});
        return static_cast<int>(models_.size()) - 1;
    }
    // A quad's corners go around it.
    for (size_t i = 0; i + 3 < faces.corners.size(); i += 4) std::swap(faces.corners[i + 2], faces.corners[i + 3]);
    const uint32_t quads = static_cast<uint32_t>(faces.corners.size() / 4);
    models_.push_back({form, -1, graphics_.add_mesh(faces.corners.data(), quads), quads, std::move(faces.feet)});
    return static_cast<int>(models_.size()) - 1;
}

void SolidThings::lay(std::vector<Stand>& stands, const TiltedCamera& camera) {
    // Rings of blocks have many forms. Those of rooms that are far behind are not needed any more.
    constexpr size_t kMostModels = 200;
    if (models_.size() > kMostModels) close();
    int x = 0, y = 0, high = 0;
    for (Stand& stand : stands) {
        stand.cell = {};
        if (!stand.form || !is_seen(stand, camera)) continue;
        const int width = stand.form->width, height = stand.form->height;
        if (x + width > Atlas::kCanvasWidth) {
            x = 0;
            y += high + kGap;
            high = 0;
        }
        if (y + height > Atlas::kCellsHeight) {
            stand.form = nullptr;
            continue;
        }
        stand.cell = {x, Atlas::kCells + y, width, height};
        stand.model = model_of(stand);
        if (grows(stand)) continue;
        graphics_.set_view(static_cast<float>(stand.left), static_cast<float>(stand.top), static_cast<float>(width), static_cast<float>(height), stand.cell);
        graphics_.draw_recording(stand.drawing, {-1, -1, Graphics::Retouch::kNewAlpha, false});
        x += width + kGap;
        high = std::max(high, height);
    }
    height_ = y + high;
}

void SolidThings::draw(const Stand& stand, const TiltedCamera& camera, int flat, How how) const {
    const Model& model = models_[static_cast<size_t>(stand.model)];
    const double rise = std::max(stand.spot.foot - stand.top - model.form.rows(), 0.0) * camera.upright();
    const double back = how == kSeen ? rise * camera.cosine() : 0, high = how == kSeen ? rise * camera.sine() : how == kMirrored ? rise / camera.sine() : 0;
    put(graphics_, "Stands", {static_cast<float>(stand.left + stand.spot.aside), static_cast<float>(stand.spot.y - back),
                              static_cast<float>(stand.spot.z + high)});
    put(graphics_, "Flat", {0, 0, static_cast<float>(stand.cell.x), static_cast<float>(stand.cell.y)});
    graphics_.draw_mesh(model.mesh, 0, model.quads, flat);
}

}  // namespace beyond
