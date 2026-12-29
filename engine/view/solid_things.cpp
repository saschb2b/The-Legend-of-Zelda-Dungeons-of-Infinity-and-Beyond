#include "view/solid_things.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/arcade_fair.h"
#include "view/arcade_furniture.h"
#include "view/arcade_machines.h"
#include "view/chest_motion.h"
#include "view/figures.h"
#include "view/flora.h"
#include "view/height_map.h"
#include "view/house_door.h"
#include "view/paint_box.h"
#include "view/pots.h"
#include "view/pumpkins.h"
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

const PotForm& pot_of(const Stand& stand) {
    static constexpr PotForm kAny;
    return stand.pot ? *stand.pot : kAny;
}

// From where today's camera looks at something to where it is seen from now, so that what faced the one faces the other
Turn towards(const Vector& eye) {
    const double up = std::atan2(eye.z, std::hypot(eye.x, eye.y)) - std::atan2(kTowardsZ, kTowardsY);
    return turned(turn_around({1, 0, 0}, up), turn_around({0, 0, 1}, std::atan2(-eye.x, eye.y)));
}

// Whether something of it, or of its shadow, may lie in the picture.
bool is_seen(const Stand& stand, const TiltedCamera& camera) {
    constexpr double kAside = 24, kBelow = 60;
    const double above = is_fair(stand.form->shape) ? 100 : 40;  // the picture of a tower is lower than its body
    return stand.left < camera.last_column(kAside) && stand.left + stand.form->width > camera.first_column(kAside) &&
        stand.top < camera.south() + above && stand.top + stand.form->height > camera.north() - kBelow;
}

// A lamp is lit behind the door of a house when it gets dark, and behind each at a time of its own.
bool is_lit(const Stand& stand, float needs_lamps) {
    constexpr double kFirst = 0.35, kLast = 0.65, kApart = 0.618034;
    const double own = stand.instance * kApart;
    return stand.form->shape == ThingShape::kHouseDoor && needs_lamps > kFirst + (kLast - kFirst) * (own - std::floor(own));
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

int SolidThings::model_of(const Stand& stand, const TiltedCamera& camera) {
    const Form& form = *stand.form;
    const bool blooms = form.frame == kFlowersFrame;
    const int chest = stand.chest, lid = chest < 0 ? 0 : lid_near(pose_of(kChestTable[chest], stand.opened).lid / open_of(kChestTable[chest]));
    const ChestPieces::Eye eye = is_one_sided(chest) ? eye_on(kChestTable[chest], stand.middle - camera.middle()) : ChestPieces::kOver;
    const bool lit = is_lit(stand, needs_lamps_);
    const int variant = chest < 0 && form.parts[0].matter == Matter::kLeaves ? stand.instance % kTreeVariants + (blooms ? kTreeVariants : 0) : -1;
    const int pumpkin = pumpkins_ && chest < 0 && has_orders(form) ? stand.instance % kPumpkins : -1;
    for (size_t i = 0; i < models_.size(); i++) {
        const Model& model = models_[i];
        if (model.chest != chest || model.lid != lid || model.eye != eye || model.variant != variant || model.lit != lit || model.pumpkin != pumpkin || (chest < 0 && !is_same(model.form, form))) continue;
        return static_cast<int>(i);
    }
    if (chest >= 0) {
        models_.push_back(make_chest(stand, lid, eye));
    } else if (is_pot(stand)) {
        models_.push_back(make_pot(form));
    } else if (variant < 0) {
        models_.push_back(make_model(form, lit, pumpkin));
    } else {
        Tree kind = plant_of(variant);
        kind.snows = snows_;
        kind.season = season_;
        if (around_ && !full_) kind = with_large_leaves(kind);
        const std::vector<Corner> plant = (full_ || around_ ? grow_tree(kind, variant % kTreeVariants) : grow_net(kind, variant % kTreeVariants)).crown;
        SolidFaces faces;
        add_solids(form.parts, form.count_parts(), place_of(form), faces);
        Model model;
        model.form = form;
        model.variant = variant;
        model.seen = model.solid = model.mirrored = static_cast<uint32_t>(plant.size() / 4);
        model.mesh = graphics_.add_mesh(plant.data(), model.seen);
        model.hull = hull_of(plant, 0, model.seen, true);
        model.feet = std::move(faces.feet);
        models_.push_back(std::move(model));
    }
    return static_cast<int>(models_.size()) - 1;
}

const Tree& SolidThings::plant_of(int variant) const { return variant < kTreeVariants ? flora_of(floor_).bush : flora_of(floor_).flowers; }

PlantSet SolidThings::plants_of(const Stand& stand) const { return grows(stand) && !around_ ? only(plant_of(models_[static_cast<size_t>(stand.model)].variant).picture) : kNoPlants; }

SolidThings::Model SolidThings::make_model(const Form& form, bool lit, int pumpkin) const {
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
    const bool is_of_arcade = is_arcade_machine(form.shape) || is_arcade_furniture(form.shape) || is_fair(form.shape);
    if (is_of_arcade) inside.scene = form.frame;
    const int detail = full_ ? kFineShapes : kCoarseShapes;
    if (pumpkin >= 0) add_pumpkin(pumpkin, inside, full_, shape);
    else if (form.shape == ThingShape::kRoller) add_roller(form.width, form.height, static_cast<double>(form.turned) / Form::kTurns, form.frame, inside, detail, shape);
    else if (form.shape == ThingShape::kSwitchWall) add_switch_wall({form.width, form.height, (form.turned & 1) != 0, (form.turned & 2) != 0, form.frame}, inside, full_, shape);
    else if (form.shape == ThingShape::kStoreSign || form.shape == ThingShape::kHouseDoor) add_village_thing(form.shape, form.frame, full_, shape, lit, HouseDoor::size());
    else add_shape(form.shape, inside, detail, shape, form.frame);
    Model model;
    model.form = form;
    model.lit = lit;
    model.pumpkin = pumpkin;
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
    constexpr double kBetween = 0.55;  // the sine of what is furthest from all of those ways
    if (model.pumpkin >= 0) add_pumpkin(model.pumpkin, place, full_, shape);
    else if (model.is_painted) shape.seen = paint_pot({place.eye[0], place.eye[1], place.eye[2]}, kBetween, full_);
    else add_shape(model.form.shape, place, full_ ? kFineShapes : kCoarseShapes, shape, model.form.frame);
    for (size_t i = 0; i + 3 < shape.seen.size(); i += 4) {
        std::swap(shape.seen[i + 2], shape.seen[i + 3]);  // around the face
        if (model.is_painted) std::swap(shape.seen[i + 1], shape.seen[i + 3]);
    }
    mesh = graphics_.add_mesh(shape.seen.data(), shape.seen.size() / 4, model.is_painted);
}

// The one of an open chest is also that from which its lid comes back, and those between have their way in the middle of what they stand for.
// Today's camera looks from over the middle of the picture. So of a chest beside that it sees one end from inside and the other one from outside. Without depths only the way that
// a face looks tells these apart, and from which side the eye comes says what hides what. A present has its own order.
bool SolidThings::is_one_sided(int chest) const { return chest >= 0 && !around_ && !kChestTable[chest].is_present; }

SolidThings::Model SolidThings::make_chest(const Stand& stand, int lid, ChestPieces::Eye eye) const {
    ShapeFaces shape;
    const ChestPieces pieces = add_chest(kChestTable[stand.chest], part_of(lid), shape, full_, eye);
    Model model;
    model.form = *stand.form;
    model.chest = stand.chest;
    model.lid = lid;
    model.eye = eye;
    std::copy(std::begin(pieces.hinges), std::end(pieces.hinges), model.hinges.begin());
    std::vector<Corner> corners;
    add_faces(corners, shape, nullptr, model, &pieces);
    return model;
}

// All pots have the same one, and each is turned its own way. A coarser one throws its shadow, and is what a floor mirrors.
SolidThings::Model SolidThings::make_pot(const Form& form) const {
    ShapeFaces shape, shade;
    add_pot(place_of(form), {}, false, shade);
    constexpr double kAside = 0.3;  // of the eye above, for what stands at the sides of the picture
    shape.seen = paint_pot(around_ ? Vector{} : Vector{0, kTowardsY, kTowardsZ}, kAside, full_);
    shape.mirrored = shade.mirrored;
    shape.feet = shade.feet;
    Model model;
    model.form = form;
    model.is_painted = true;
    std::vector<Corner> corners;
    add_faces(corners, shape, &shade, model);
    return model;
}

// What is there already is seen from everywhere.
void SolidThings::add_faces(std::vector<Corner>& corners, const ShapeFaces& shape, const ShapeFaces* shade, Model& model, const ChestPieces* pieces) const {
    const auto add = [&](const std::vector<Corner>& more) {
        corners.insert(corners.end(), more.begin(), more.end());
        return static_cast<uint32_t>(corners.size() / 4);
    };
    if (around_) {
        for (const bool soft : {false, true}) {
            size_t place = 0;
            auto& blocks = model.pieces[soft ? kForSoft : kForSeen];
            for (size_t i = 0; i + 3 < shape.seen.size(); i += 4) {
                if (is_soft(shape.seen[i]) != soft) continue;
                if (pieces) {
                    const auto& order = ChestPieces::kSeenOrder[model.eye];
                    while (i / 4 >= pieces->seen[order[place]].from + pieces->seen[order[place]].count) place++;
                    ChestPieces::Block& block = blocks[order[place]];
                    if (block.count++ == 0) block.from = static_cast<uint32_t>(corners.size() / 4);
                }
                corners.insert(corners.end(), &shape.seen[i], &shape.seen[i] + 4);
            }
            (soft ? model.seen : model.soft_from) = static_cast<uint32_t>(corners.size() / 4);
        }
    } else {
        if (pieces) std::copy(std::begin(pieces->seen), std::end(pieces->seen), model.pieces[kForSeen].begin());
        model.seen = add(shape.seen);
    }
    if (shade) model.solid_from = model.seen, add(shade->seen);
    uint32_t quads = add(shade ? shade->behind : shape.behind);
    model.solid = quads - model.solid_from;
    model.mirrored_from = shape.mirrored.empty() ? 0 : quads;
    for (size_t piece = 0; pieces && piece < ChestPieces::kPieces; piece++) model.pieces[kForMirror][piece] = {quads + pieces->mirrored[piece].from, pieces->mirrored[piece].count};
    quads = add(shape.mirrored);
    model.mirrored = quads - model.mirrored_from;
    model.flakes_from = shape.flakes.empty() ? 0 : quads;
    quads = add(shape.flakes);
    if (model.flakes_from) model.glass = quads - model.flakes_from - kFlakes * kFlakeSteps;
    model.feet.insert(model.feet.end(), shape.feet.begin(), shape.feet.end());
    // A quad's corners go around it, and where that says which side of it one sees, the other way around.
    for (size_t i = 0; i + 3 < corners.size(); i += 4) std::swap(corners[i + 2], corners[i + 3]);
    const bool one_sided = model.is_painted || is_one_sided(model.chest);
    for (size_t i = 0; one_sided && i + 3 < corners.size(); i += 4) std::swap(corners[i + 1], corners[i + 3]);
    model.crystal = 0;
    model.has_window = model.has_pool = false;
    bool has_box = false;
    for (const Corner& corner : corners) {
        if (!has_box) {
            model.low[0] = model.high[0] = corner.x;
            model.low[1] = model.high[1] = corner.y;
            model.low[2] = model.high[2] = corner.z;
            has_box = true;
        } else {
            model.low[0] = std::min(model.low[0], corner.x);
            model.low[1] = std::min(model.low[1], corner.y);
            model.low[2] = std::min(model.low[2], corner.z);
            model.high[0] = std::max(model.high[0], corner.x);
            model.high[1] = std::max(model.high[1], corner.y);
            model.high[2] = std::max(model.high[2], corner.z);
        }
        const uint32_t flags = (corner.colour >> 24) & 255u;
        const uint32_t kind = flags & 31u;
        if (kind == Matter::kCrystal) model.crystal = std::max<uint8_t>(model.crystal, (flags & 0xc0u) == 0x80u ? 2 : 1);
        else if (kind == Matter::kWet && flags >= 128u) model.has_pool = true;
        if (corner.u >= 98304.0f) {
            float v = corner.v;
            if (v >= 32768.0f) {
                v -= 65536.0f;
                if (v >= 65536.0f) v -= std::floor(v / 65536.0f) * 65536.0f;
            }
            if (v >= static_cast<float>(Atlas::kPaints) - 0.5f && v <= static_cast<float>(Atlas::kPaints) + 2.5f) model.has_window = true;
        }
    }
    model.mesh = graphics_.add_mesh(corners.data(), quads, one_sided);  // Its two triangles go around it the same way.
    // Of a machine with other faces for its shadow the first ones are only a part of it: too little for whoever goes around it (Thinning).
    model.hull = hull_of(corners, around_ || model.is_painted ? model.solid_from : 0, model.solid, false);
}

// Around everything that is higher than a doormat. Its corners say whether it is round, and most of it lies as high as the top.
SolidThings::Hull SolidThings::hull_of(const std::vector<Corner>& corners, uint32_t first, uint32_t quads, bool grows) {
    constexpr float kLow = 1.2f, kReach = 64;
    HeightMap heights({-kReach, -kReach, 2 * kReach, kReach / 2}, 0);
    heights.add(corners.data() + 4 * size_t{first}, quads, grows ? HeightMap::kPlants : HeightMap::kBodies);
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

void SolidThings::enter(int floor, bool snows, float needs_lamps, int64_t pictures, const Season& season, bool pumpkins) {
    if (floor != floor_ || snows != snows_ || season != season_ || pumpkins != pumpkins_ || around_ != AllAround::is_on()) close();
    around_ = AllAround::is_on();
    floor_ = floor;
    snows_ = snows;
    needs_lamps_ = needs_lamps;
    season_ = season;
    pumpkins_ = pumpkins;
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
        if (is_pot(stand)) {
            // Its picture is not one of these.
            stand.cell = {0, Atlas::kCells, 1, 1};
            stand.model = model_of(stand, camera);
            if (!stand.turn.is_none() && !around_) add_order(models_[static_cast<size_t>(stand.model)], stand.turn);
            continue;
        }
        const bool is_chest = stand.chest >= 0;
        const int width = is_chest ? kChestPaintWide : stand.form->width, height = is_chest ? kChestPaintTall : stand.form->height;
        stand.cell = is_chest && paint.width > 0 ? paint : find_cell(width, height);
        if (stand.cell.width == 0) {
            stand.form = nullptr;
            continue;
        }
        stand.model = model_of(stand, camera);
        if (Model& model = models_[static_cast<size_t>(stand.model)]; is_in_air(stand, model) && !around_) add_order(model, stand.turn);  // or all its faces are there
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
    const double up = std::max(stand.spot.foot - stand.top - rows, 0.0);
    const Vector at{stand.left + stand.spot.aside, stand.spot.y, stand.spot.z};
    return how == kSeen ? at + leaning(camera) * up : at + Vector{0, 0, how == kMirrored ? up * camera.upright() / camera.sine() : 0};
}

Vector SolidThings::in_hands(const Stand& stand, double deep, const TiltedCamera& camera) {
    if (stand.in_hands <= 0 || !camera.is_around()) return {};
    return Vector{static_cast<double>(camera.ahead().x), static_cast<double>(camera.ahead().y) + 1, 0} * (-deep * stand.in_hands);
}

double SolidThings::nearer_in_hands(const Stand& stand, double deep, double tall, const TiltedCamera& camera) {
    if (stand.in_hands <= 0 || stand.behind_him || !camera.is_around()) return 0;
    // For its depth his drawing stands upright, so his head is nearer than his feet (TiltedCamera::standing).
    constexpr double kHead = 20;
    const double up = stand.spot.foot - stand.top - (stand.form ? stand.form->rows() : 0) + tall;
    return (Figures::kBefore + 1 - deep * camera.sine() + std::min(up, kHead) * camera.cosine() / std::max(camera.sine(), 0.3)) * stand.in_hands;
}

Vector SolidThings::corner_of(const Stand& stand, const TiltedCamera& camera, How how) const {
    const Model& model = models_[static_cast<size_t>(stand.model)];
    const Vector at = place_as(stand, model.form.rows(), camera, how) + in_hands(stand, static_cast<double>(model.hull.y), camera);
    if (stand.turn.is_none()) return at;
    // It turns around its middle. What rocks does so over the edge of its foot to which it leans.
    Vector middle{static_cast<double>(model.hull.x), static_cast<double>(model.hull.y), static_cast<double>(model.hull.tall) / 2};
    if (stand.rocks) {
        const Vector leans = turned(Vector{0, 0, 1}, stand.turn);
        const double far = std::max(std::hypot(leans.x, leans.y), 1e-6), wide = PotLine::at(0).wide;
        middle = {kPotX + leans.x / far * wide, kPotY + leans.y / far * wide, 0};
    }
    return at + middle - turned(middle, stand.turn);
}

void SolidThings::bounds(const Stand& stand, const TiltedCamera& camera, bool mirrored, float (&low)[3], float (&high)[3]) const {
    const Model& model = models_[static_cast<size_t>(stand.model)];
    const Vector at = corner_of(stand, camera, kSeen);
    const float pad = is_fair(model.form.shape) ? 10.0f : 3.0f;
    low[0] = static_cast<float>(at.x) + model.low[0] - pad;
    low[1] = static_cast<float>(at.y) + model.low[1] - pad;
    low[2] = static_cast<float>(at.z) + model.low[2] - pad;
    high[0] = static_cast<float>(at.x) + model.high[0] + pad;
    high[1] = static_cast<float>(at.y) + model.high[1] + pad;
    high[2] = static_cast<float>(at.z) + model.high[2] + pad;
    if (mirrored) {
        const float floor = stand.low ? static_cast<float>(kLowerFloor) : 0.0f;
        low[2] = std::min(low[2], 2.0f * floor - high[2]);
    }
}

// The flakes in its ball, and for an eye that goes around the light on it. Each globe is somewhere else on the way.
void SolidThings::draw_globe(const Model& model, const Stand& stand, const TiltedCamera& camera, const Vector& at, int flat) const {
    constexpr int kPace = 5, kApart = 17;
    const auto step = static_cast<uint32_t>((pictures_ / kPace + stand.instance % kFlakeSteps * kApart) % kFlakeSteps);
    if (camera.is_around()) {
        const TiltedCamera::Way eye = camera.eye();
        const Vector middle = at + turned(kGlobeMiddle, stand.turn);
        const Turn turn = towards(Vector{eye.x, eye.y, eye.z} - middle);
        const Vector corner = middle - turned(kGlobeMiddle, turn);
        put(graphics_, "Stands", {static_cast<float>(corner.x), static_cast<float>(corner.y), static_cast<float>(corner.z)});
        put_turn(graphics_, turn, false);
    }
    graphics_.draw_mesh(model.mesh, model.flakes_from + step * kFlakes, kFlakes, flat);
    if (model.glass) graphics_.draw_mesh(model.mesh, model.flakes_from + kFlakeSteps * kFlakes, model.glass, flat);
    if (camera.is_around()) put_turn(graphics_, {}, false);
}

// The pieces that move, each around its hinge. That of the hasp goes with the lid.
void SolidThings::draw_chest(const Model& model, const Stand& stand, const Vector& at, int flat, Range range) const {
    const ChestKind& kind = kChestTable[model.chest];
    const ChestPose pose = pose_of(kind, stand.opened);
    for (const ChestPieces::Piece piece : range == kForMirror ? ChestPieces::kMirroredOrder : ChestPieces::kSeenOrder[model.eye]) {
        const bool is_of_lid = piece == ChestPieces::kLid || piece == ChestPieces::kHasp;
        if (range != kForMirror && stand.shows != Stand::kWhole && is_of_lid != (stand.shows == Stand::kLid)) continue;
        const ChestPieces::Block& block = model.pieces[range][piece];
        if (block.count == 0) continue;
        const ChestPlace place = place_in(pose, part_of(model.lid) * open_of(kind), piece, model.hinges.data());
        const Vector corner = at + place.moved;
        put(graphics_, "Stands", {static_cast<float>(corner.x), static_cast<float>(corner.y), static_cast<float>(corner.z)});
        put_turn(graphics_, place.turn, false);
        graphics_.draw_mesh(model.mesh, block.from, block.count, flat);
    }
    put_turn(graphics_, {}, false);
}

void SolidThings::draw(const Stand& stand, const TiltedCamera& camera, int flat, How how) const {
    if (stand.shows == Stand::kLid && (how == kShaded || how == kMirrored)) return;  // The other half has that of both.
    const Model& model = models_[static_cast<size_t>(stand.model)];
    const Vector at = corner_of(stand, camera, how == kSoft ? kSeen : how);
    // One sees the other sides of what is turned. Nothing else gets to know of that.
    const bool is_turned = is_in_air(stand, model);
    int order = 0;
    if (is_turned) {
        double eye[3];
        order = model.turned[static_cast<size_t>(way_of(stand.turn, eye))];
        put_turn(graphics_, stand.turn, order && eye[2] < 0);
    }
    put(graphics_, "Stands", {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)});
    put(graphics_, "Flat", {0, 0, static_cast<float>(stand.cell.x), static_cast<float>(stand.cell.y)});
    const bool fair = is_fair(model.form.shape);
    if (fair) {
        const Motion motion = motion_of(model.form.shape, stand.moved);
        put(graphics_, "Vane", {motion.x, motion.z, motion.turned, motion.risen});
    }
    const bool is_long = model.form.shape == ThingShape::kSwitchWall;
    if (is_long) put(graphics_, "LentFrom", {static_cast<float>(stand.left), static_cast<float>(stand.top)});
    const bool has_flags = model.crystal || model.has_window || model.has_pool;
    if (has_flags) put(graphics_, "BodyFlags", {static_cast<float>(model.crystal), model.has_window ? 1.0f : 0.0f, model.has_pool ? 1.0f : 0.0f});
    // Its shadow is that of the model. Nobody sees there how the hasp swings.
    const bool opens = model.chest >= 0 && stand.opened > 0 && stand.opened < kChestCalm;
    const uint32_t depth = graphics_.depth();
    if (how == kSeen && (model.is_painted || is_one_sided(model.chest))) graphics_.set_depth(depth | Graphics::kOneSided);
    if (model.is_painted) {
        // The hero is already painted into a cell. Let the rolled edge of the crown hide the foot of the pot.
        constexpr float kFold = 1.32f;
        put(graphics_, "Phase", {static_cast<float>(8.0 * pot_of(stand).turned / PotForm::kSides) + stand.spun, stand.on_hat ? kFold : 0.0f});
        put(graphics_, "Middle", {static_cast<float>(kPotX), static_cast<float>(kPotY), static_cast<float>(PotLine::profile().middle)});
    }
    if (opens && how != kShaded) {
        draw_chest(model, stand, at, flat, how == kMirrored ? kForMirror : how == kSoft ? kForSoft : kForSeen);
    } else if (how == kSeen || how == kSoft) {
        const uint32_t from = how == kSoft ? model.soft_from : 0;
        // Each way of looking at a pot has its own number of faces. The last ones close the lip over its dark inside.
        if (order) graphics_.draw_block(order, flat);
        else if (model.seen > from) graphics_.draw_mesh(model.mesh, from, model.seen - from, flat);
        if (model.flakes_from && (how == kSoft || !around_)) draw_globe(model, stand, camera, at, flat);
    } else if (how == kShaded) graphics_.draw_mesh(model.mesh, model.solid_from, model.solid, flat);
    else graphics_.draw_mesh(model.mesh, model.mirrored_from, model.mirrored, flat);
    if (graphics_.depth() != depth) graphics_.set_depth(depth);
    if (is_turned) put_turn(graphics_, {}, false);
    if (fair) put(graphics_, "Vane", {0, 0, 0, 0});
    if (has_flags) put(graphics_, "BodyFlags", {0, 0, 0});
    if (is_long) put(graphics_, "LentFrom", {0, 0});
}

}  // namespace beyond
