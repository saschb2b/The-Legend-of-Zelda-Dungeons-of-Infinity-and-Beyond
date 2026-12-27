#include "view/solid_things.h"

#include <algorithm>
#include <cmath>

#include "view/arcade_furniture.h"
#include "view/arcade_machines.h"
#include "view/chest.h"
#include "view/flora.h"
#include "view/height_map.h"
#include "view/shader_tools.h"
#include "view/snow_globes.h"
#include "view/switch_walls.h"
#include "view/village_signs.h"

namespace beyond {

namespace {

constexpr int kGap = 8;  // between two pictures. The shaders look so far around a pixel

bool is_same(const Form& a, const Form& b) {
    return a.width == b.width && a.height == b.height && a.flags == b.flags && a.below == b.below && a.shape == b.shape &&
        a.foot == b.foot && a.aside == b.aside && a.turned == b.turned && a.frame == b.frame && a.mirrored == b.mirrored &&
        std::equal(a.parts, a.parts + Form::kParts, b.parts);
}

SolidPlace place_of(const Form& form) {
    SolidPlace place;
    place.rows = form.rows();
    place.flags = form.flags;
    place.mirrored = form.mirrored ? form.width - 2 * form.aside : 0;
    return place;
}

// With all its signs the other way round it is the same turn, and that says that one sees the lower side of the thing.
void put_turn(Graphics& graphics, const Turn& turn, bool below) {
    const double way = below ? -1 : 1;
    put(graphics, "Tumbled", {static_cast<float>(turn.x * way), static_cast<float>(turn.y * way), static_cast<float>(turn.z * way), static_cast<float>(turn.w * way)});
}

// Whether something of it, or of its shadow, may lie in the picture.
bool is_seen(const Stand& stand, const TiltedCamera& camera) {
    constexpr double kAside = 24, kAbove = 40, kBelow = 60;
    const double aside = camera.aside(kAside);
    return stand.left < camera.x + camera.width() + aside && stand.left + stand.form->width > camera.x - aside &&
        stand.top < camera.south() + kAbove && stand.top + stand.form->height > camera.north() - kBelow;
}

}  // namespace

void SolidThings::close() {
    for (const Model& model : models_) {
        graphics_.remove_block(model.mesh);
        for (const int mesh : model.turned) {
            if (mesh) graphics_.remove_block(mesh);
        }
    }
    models_.clear();
    if (paint_) graphics_.remove_texture(paint_);
    paint_ = 0;
}

int SolidThings::model_of(const Stand& stand) {
    const Form& form = *stand.form;
    const bool blooms = form.frame == kFlowersFrame;
    // A chest has a model for every step of its lid, because the light on that changes with the way it faces.
    const int chest = stand.chest, lid = chest < 0 ? 0 : static_cast<int>(std::lround(stand.open * kLidSteps));
    const int variant = chest < 0 && form.parts[0].matter == Matter::kLeaves ? stand.instance % kTreeVariants + (blooms ? kTreeVariants : 0) : -1;
    for (size_t i = 0; i < models_.size(); i++) {
        const Model& model = models_[i];
        if (model.chest != chest || model.lid != lid || model.variant != variant || (chest < 0 && !is_same(model.form, form))) continue;
        return static_cast<int>(i);
    }
    if (chest >= 0) {
        models_.push_back(make_chest(stand, lid));
    } else if (variant < 0) {
        models_.push_back(make_model(form));
    } else {
        Tree kind = plant_of(variant);
        kind.snows = snows_;
        const std::vector<Corner> plant = (full_ ? grow_tree(kind, variant % kTreeVariants) : grow_net(kind, variant % kTreeVariants)).crown;
        SolidFaces faces;
        add_solids(form.parts, form.count_parts(), place_of(form), faces);
        Model model;
        model.form = form;
        model.variant = variant;
        model.seen = model.solid = model.mirrored = static_cast<uint32_t>(plant.size() / 4);
        model.mesh = graphics_.add_mesh(plant.data(), model.seen);
        model.hull = hull_of(plant, model.seen, true);
        model.feet = std::move(faces.feet);
        models_.push_back(std::move(model));
    }
    return static_cast<int>(models_.size()) - 1;
}

const Tree& SolidThings::plant_of(int variant) const { return variant < kTreeVariants ? flora_of(floor_).bush : flora_of(floor_).flowers; }

PlantSet SolidThings::plants_of(const Stand& stand) const { return grows(stand) ? only(plant_of(models_[static_cast<size_t>(stand.model)].variant).picture) : kNoPlants; }

SolidThings::Model SolidThings::make_model(const Form& form) const {
    const SolidPlace place = place_of(form);
    SolidFaces faces;
    ShapeFaces shape;
    if (form.below > 0) {
        Solid lying;
        lying.body = Solid::kFlat;
        lying.matter = Matter::kFigure;
        lying.right = form.width;
        lying.back = lying.top = static_cast<uint8_t>(form.rows());
        lying.front = lying.foot = form.height;
        add_solids(&lying, 1, place, faces);
    }
    add_solids(form.parts, form.count_parts(), place, faces);
    SolidPlace inside = place;
    inside.x = inside.u = form.aside;
    const bool is_of_arcade = is_arcade_machine(form.shape) || is_arcade_furniture(form.shape);
    if (is_of_arcade) inside.scene = form.frame;
    const int detail = full_ ? kFineShapes : kCoarseShapes;
    if (form.shape == ThingShape::kRoller) add_roller(form.width, form.height, static_cast<double>(form.turned) / Form::kTurns, form.frame, inside, detail, shape);
    else if (form.shape == ThingShape::kSwitchWall) add_switch_wall({form.width, form.height, (form.turned & 1) != 0, (form.turned & 2) != 0, form.frame}, inside, full_, shape);
    else if (form.shape == ThingShape::kStoreSign || form.shape == ThingShape::kHouseDoor) add_village_thing(form.shape, form.frame, full_, shape, snows_);
    else add_shape(form.shape, inside, detail, shape, form.frame);
    Model model;
    model.form = form;
    model.feet = std::move(faces.feet);
    // Many buttons, bulbs and prizes are on those, and nobody finds one of them in a shadow. Up to four lamps ask for that.
    ShapeFaces shade;
    if (full_ && (is_of_arcade || form.shape == ThingShape::kFairyPost)) add_shape(form.shape, inside, kCoarseShapes, shade, form.frame);
    add_faces(faces.corners, shape, shade.seen.empty() ? nullptr : &shade, model);
    return model;
}

// Which of the ways to look at something the nearest one is: straight at a side of it, or at an edge or a corner between them.
int SolidThings::way_of(const Turn& turn, double (&eye)[3]) {
    const Vector way = turned(Vector{0, kTowardsY, kTowardsZ}, Turn{-turn.x, -turn.y, -turn.z, turn.w});
    const double most = std::max({std::fabs(way.x), std::fabs(way.y), std::fabs(way.z)});
    int number = 0, at = 0;
    for (const double part : {way.x, way.y, way.z}) {
        const long nearest = std::lround(part / most);
        eye[at++] = static_cast<double>(nearest);
        number = number * 3 + static_cast<int>(nearest) + 1;
    }
    return number;
}

void SolidThings::add_order(Model& model, const Turn& turn) const {
    if (!has_orders(model.form)) return;
    SolidPlace place = place_of(model.form);
    int& mesh = model.turned[static_cast<size_t>(way_of(turn, place.eye))];
    if (mesh) return;
    place.x = place.u = model.form.aside;
    ShapeFaces shape;
    add_shape(model.form.shape, place, full_ ? kFineShapes : kCoarseShapes, shape, model.form.frame);
    for (size_t i = 0; i + 3 < shape.seen.size(); i += 4) std::swap(shape.seen[i + 2], shape.seen[i + 3]);  // around the face
    model.turned_faces = static_cast<uint32_t>(shape.seen.size() / 4);
    mesh = graphics_.add_mesh(shape.seen.data(), model.turned_faces);
}

SolidThings::Model SolidThings::make_chest(const Stand& stand, int lid) const {
    ShapeFaces shape;
    add_chest(kChestTable[stand.chest], lid / static_cast<double>(kLidSteps), shape);
    Model model;
    model.form = *stand.form;
    model.chest = stand.chest;
    model.lid = lid;
    std::vector<Corner> corners;
    add_faces(corners, shape, nullptr, model);
    return model;
}

// What is there already is seen from everywhere.
void SolidThings::add_faces(std::vector<Corner>& corners, const ShapeFaces& shape, const ShapeFaces* shade, Model& model) const {
    const auto add = [&](const std::vector<Corner>& more) {
        corners.insert(corners.end(), more.begin(), more.end());
        return static_cast<uint32_t>(corners.size() / 4);
    };
    model.seen = add(shape.seen);
    if (shade) model.solid_from = model.seen, add(shade->seen);
    uint32_t quads = add(shade ? shade->behind : shape.behind);
    model.solid = quads - model.solid_from;
    model.mirrored_from = shape.mirrored.empty() ? 0 : quads;
    quads = add(shape.mirrored);
    model.mirrored = quads - model.mirrored_from;
    model.flakes_from = shape.flakes.empty() ? 0 : quads;
    quads = add(shape.flakes);
    model.feet.insert(model.feet.end(), shape.feet.begin(), shape.feet.end());
    // A quad's corners go around it.
    for (size_t i = 0; i + 3 < corners.size(); i += 4) std::swap(corners[i + 2], corners[i + 3]);
    model.mesh = graphics_.add_mesh(corners.data(), quads);
    model.hull = hull_of(corners, model.solid, false);
}

// Around everything that is higher than a doormat. Its corners say whether it is round, and most of it lies as high as the top.
SolidThings::Hull SolidThings::hull_of(const std::vector<Corner>& corners, uint32_t quads, bool grows) {
    constexpr float kLow = 1.2f, kReach = 64;
    HeightMap heights({-kReach, -kReach, 2 * kReach, kReach / 2}, 0);
    heights.add(corners.data(), quads, grows ? HeightMap::kPlants : HeightMap::kBodies);
    int left = heights.width, top = heights.height, right = -1, bottom = -1;
    std::vector<float> all;
    for (int row = 0; row < heights.height; row++) {
        for (int column = 0; column < heights.width; column++) {
            const float high = heights.at(static_cast<double>(heights.x) + column, static_cast<double>(heights.y) + row);
            if (high < kLow) continue;
            all.push_back(high);
            left = std::min(left, column);
            right = std::max(right, column);
            top = std::min(top, row);
            bottom = std::max(bottom, row);
        }
    }
    if (all.empty()) return {};
    const size_t near_top = all.size() * 4 / 5;
    std::nth_element(all.begin(), all.begin() + static_cast<ptrdiff_t>(near_top), all.end());
    Hull hull;
    hull.wide = static_cast<float>(right - left + 1) / 2;
    hull.deep = static_cast<float>(bottom - top + 1) / 2;
    hull.x = heights.x + static_cast<float>(left) + hull.wide;
    hull.y = heights.y + static_cast<float>(top) + hull.deep;
    hull.tall = all[near_top];
    // A round one leaves a fifth of the box around it empty.
    hull.is_round = static_cast<float>(all.size()) < 0.90f * 4 * hull.wide * hull.deep && hull.wide < 2 * hull.deep && hull.deep < 2 * hull.wide;
    return hull;
}

void SolidThings::enter(int floor, bool snows, int64_t pictures) {
    if (floor != floor_ || snows != snows_) close();
    floor_ = floor;
    snows_ = snows;
    pictures_ = pictures;
}

void SolidThings::lay(std::vector<Stand>& stands, const TiltedCamera& camera, KeptCells& kept) {
    // Rings of blocks have many forms. Those of rooms that are far behind are not needed any more.
    constexpr size_t kMostModels = 200;
    if (models_.size() > kMostModels) close();
    int x = 0, y = 0, high = 0;
    const auto find_cell = [&](int width, int height) -> Area {
        if (x + width > Atlas::kCanvasWidth) {
            x = 0;
            y += high + kGap;
            high = 0;
        }
        return y + height > Atlas::kCellsHeight ? Area{} : Area{x, Atlas::kCells + y, width, height};
    };
    const auto take = [&](const Area& cell) {
        x += cell.width + kGap;
        high = std::max(high, cell.height);
    };
    const auto look_at = [&](double left, double top, const Area& cell) {
        const Area on{cell.x, cell.y - Atlas::kCells, cell.width, cell.height};
        empty_cell(graphics_, on, kGap);
        graphics_.set_view(static_cast<float>(left), static_cast<float>(top), static_cast<float>(cell.width), static_cast<float>(cell.height), on);
    };
    kept.begin();
    Area paint;  // that all chests share
    for (Stand& stand : stands) {
        stand.cell = {};
        if (!stand.form || !is_seen(stand, camera)) continue;
        const bool is_chest = stand.chest >= 0;
        const int width = is_chest ? kChestPaintWide : stand.form->width, height = is_chest ? kChestPaintTall : stand.form->height;
        stand.cell = is_chest && paint.width > 0 ? paint : find_cell(width, height);
        if (stand.cell.width == 0) {
            stand.form = nullptr;
            continue;
        }
        stand.model = model_of(stand);
        if (!stand.turn.is_none()) add_order(models_[static_cast<size_t>(stand.model)], stand.turn);
        if (grows(stand) || (is_chest && paint.width > 0)) continue;
        take(stand.cell);
        if (is_chest) {
            if (!paint_) paint_ = graphics_.add_texture(paint_chests());
            paint = stand.cell;
            if (kept.keep(paint, 1)) continue;
            look_at(0, 0, paint);
            put_picture(graphics_, paint_, {0, 0, static_cast<float>(width), static_cast<float>(height)});
            continue;
        }
        if (kept.keep(stand.cell, graphics_.picture_of(stand.drawing, stand.left, stand.top))) continue;
        look_at(stand.left, stand.top, stand.cell);
        graphics_.draw_recording(stand.drawing, {-1, -1, Graphics::Retouch::kNewAlpha, false});
    }
    height_ = y + high;
}

Vector SolidThings::place_as(const Stand& stand, int rows, const TiltedCamera& camera, How how) {
    const double rise = std::max(stand.spot.foot - stand.top - rows, 0.0) * camera.upright();
    const double back = how == kSeen ? rise * camera.cosine() : 0, high = how == kSeen ? rise * camera.sine() : how == kMirrored ? rise / camera.sine() : 0;
    return {stand.left + stand.spot.aside, stand.spot.y - back, stand.spot.z + high};
}

Vector SolidThings::corner_of(const Stand& stand, const TiltedCamera& camera, How how) const {
    const Model& model = models_[static_cast<size_t>(stand.model)];
    const Vector at = place_as(stand, model.form.rows(), camera, how);
    if (stand.turn.is_none()) return at;
    // It turns around its middle.
    const Vector middle{static_cast<double>(model.hull.x), static_cast<double>(model.hull.y), static_cast<double>(model.hull.tall) / 2};
    return at + middle - turned(middle, stand.turn);
}

void SolidThings::draw(const Stand& stand, const TiltedCamera& camera, int flat, How how) const {
    const Model& model = models_[static_cast<size_t>(stand.model)];
    const Vector at = corner_of(stand, camera, how);
    // One sees the other sides of what is turned. Nothing else gets to know of that.
    const bool is_turned = !stand.turn.is_none();
    int order = 0;
    if (is_turned) {
        double eye[3];
        order = model.turned[static_cast<size_t>(way_of(stand.turn, eye))];
        put_turn(graphics_, stand.turn, order && eye[2] < 0);
    }
    put(graphics_, "Stands", {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)});
    put(graphics_, "Flat", {0, 0, static_cast<float>(stand.cell.x), static_cast<float>(stand.cell.y)});
    const bool is_long = model.form.shape == ThingShape::kSwitchWall;
    if (is_long) put(graphics_, "LentFrom", {static_cast<float>(stand.left), static_cast<float>(stand.top)});
    if (how == kSeen) {
        if (order) graphics_.draw_mesh(order, 0, model.turned_faces, flat);
        else graphics_.draw_mesh(model.mesh, 0, model.seen, flat);
        // Each globe is somewhere else on the way.
        constexpr int kPace = 5, kApart = 17;
        const auto step = static_cast<uint32_t>((pictures_ / kPace + stand.instance % kFlakeSteps * kApart) % kFlakeSteps);
        if (model.flakes_from) graphics_.draw_mesh(model.mesh, model.flakes_from + step * kFlakes, kFlakes, flat);
    } else if (how == kShaded) graphics_.draw_mesh(model.mesh, model.solid_from, model.solid, flat);
    else graphics_.draw_mesh(model.mesh, model.mirrored_from, model.mirrored, flat);
    if (is_turned) put_turn(graphics_, {}, false);
    if (is_long) put(graphics_, "LentFrom", {0, 0});
}

}  // namespace beyond
