#include "view/grove.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>

#include "view/chance.h"
#include "view/grove_shaders.h"
#include "view/kept_floor.h"
#include "view/night_shaders.h"
#include "view/plant_shaders.h"
#include "view/shader_tools.h"
#include "view/shaders.h"
#include "view/wood_shaders.h"

namespace beyond {

namespace {

constexpr double kCell = 32;             // of the ground
constexpr double kFadesFrom = 768, kFadesTo = 1024;  // so far to both sides the rooms' own ground is seen, and one cell further only this one
// Light comes from where the game has the moon, or from behind the castle (lighting.cpp).
constexpr float kFromMoon[3] = {-0.50f, -0.38f, 0.778f}, kFromBehind[3] = {-0.06f, -0.82f, 0.569f};

float number(double value) { return static_cast<float>(value); }
uint32_t part(double value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255)); }
uint32_t packed(double red, double green, double blue, double alpha) { return part(red) | part(green) << 8 | part(blue) << 16 | part(alpha) << 24; }

}  // namespace

// --- Making it -------------------------------------------------------------------------------------------------------

void Grove::open(Quality quality, double unit, const PlantSight& sight) {
    constexpr double kCoarse = 1.8, kLarge = 4;
    const int finer = quality == Quality::kSmallest || unit < kCoarse ? 1 : is_full(quality) && unit > kLarge && graphics_.largest_texture() >= 4096 ? 4 : 2;
    const int width = 1024 * finer, height = 512 * finer;
    if (width != page_width_ || is_full(quality) != is_full(quality_)) close();
    quality_ = quality;
    sight_ = sight;
    page_width_ = width;
    page_height_ = height;
}

void Grove::close() {
    if (page_) graphics_.remove_texture(page_);
    for (const int mesh : {trees_mesh_, ground_mesh_, stem_mesh_}) {
        if (mesh) graphics_.remove_block(mesh);
    }
    for (int kind = 0; kind < 3; kind++) {
        for (int variant = 0; variant < kLobeVariants; variant++) {
            if (leaf_meshes_[kind][variant]) graphics_.remove_block(leaf_meshes_[kind][variant]);
            leaf_meshes_[kind][variant] = 0;
        }
    }
    page_ = trees_mesh_ = ground_mesh_ = stem_mesh_ = stage_ = step_ = piece_ = 0;
    woods_.reset();
    trees_.clear();
    for (std::vector<Corner>* const corners : {&corners_, &rim_corners_, &last_row_[0], &last_row_[1]}) corners->clear();
    crowns_.clear();
    models_.clear();
    is_seen_.clear();
    for (auto& kind : leaves_) {
        for (std::vector<Corner>& leaves : kind) leaves = {};
    }
    stem_ = {};
}

bool Grove::prepare(const Props& room, bool gently) {
    enum { kShaders, kWoods, kPage, kLeaves, kStem, kPictures, kSmallerOnes, kTrees, kTreesMesh, kGround, kGroundMesh, kDone };
    if (page_ && graphics_.is_blank(page_)) close();  // lost with the context
    const auto next = [&] {
        stage_++;
        step_ = 0;
        return true;
    };
    switch (stage_) {
        case kShaders: add_shaders(); return next();
        case kWoods: {
            if (!woods_) woods_ = std::make_unique<WoodsBuilder>(room.trunks);
            if (woods_->step()) return true;
            trees_ = woods_->take();
            woods_.reset();
            const std::vector<GroveTree> own = Woods::of_rooms(room.trunks);
            trees_.insert(trees_.end(), own.begin(), own.end());
            std::stable_sort(trees_.begin(), trees_.end(), [](const GroveTree& a, const GroveTree& b) { return a.y < b.y; });
            add_models(room);
            crowns_.clear();
            for (const Props::Trunk& trunk : room.trunks) {
                const double size = Valley::tree_size(trunk.x, trunk.y + large_tree().stands);
                crowns_.push_back({number(trunk.x), number(trunk.y), number(large_tree().high * size), number(large_tree().radius * size)});
            }
            return next();
        }
        case kPage: make_page(); return next();
        case kLeaves: {
            const int kind = step_ / kLobeVariants, variant = step_ % kLobeVariants;
            std::vector<Corner>& leaves = leaves_[kind][variant];
            leaves = grow_lobe(static_cast<LobeKind>(kind), variant, sight_);
            leaf_meshes_[kind][variant] = graphics_.add_mesh(leaves.data(), leaves.size() / 4);
            return ++step_ < 3 * kLobeVariants ? true : next();
        }
        case kStem:
            stem_ = grow_stem(sight_);
            stem_mesh_ = graphics_.add_mesh(stem_.data(), stem_.size() / 4);
            return next();
        case kPictures: {
            constexpr int kWhole = 99;
            const int count = gently && !is_full(quality_) ? 1 : kWhole, from = std::exchange(piece_, piece_ + count);
            if (paint(step_, from, count)) return true;
            piece_ = 0;
            nets_[step_] = weave(step_);
            return ++step_ < kGroveLooks ? true : next();
        }
        case kSmallerOnes:
            graphics_.add_smaller(page_);
            for (auto& kind : leaf_meshes_) {
                for (int& mesh : kind) graphics_.remove_block(std::exchange(mesh, 0));
            }
            graphics_.remove_block(std::exchange(stem_mesh_, 0));
            for (auto& kind : leaves_) {
                for (std::vector<Corner>& leaves : kind) leaves = {};
            }
            stem_ = {};
            corners_.clear();
            firsts_.clear();
            return next();
        case kTrees:
            for (int i = 0; i < 40 && step_ < static_cast<int>(trees_.size()); i++) add_tree(trees_[static_cast<size_t>(step_++)]);
            if (step_ < static_cast<int>(trees_.size())) return true;
            firsts_.push_back(static_cast<uint32_t>(corners_.size() / 4));
            return next();
        case kTreesMesh:
            trees_mesh_ = graphics_.add_mesh(corners_.data(), corners_.size() / 4);
            corners_.clear();
            return next();
        case kGround: {
            const double y = Valley::kNorth + step_++ * kCell;
            add_ground_row(y);
            return y + kCell < Valley::kSlopes ? true : next();
        }
        case kGroundMesh:
            ground_ = static_cast<uint32_t>(corners_.size() / 4);
            rims_ = static_cast<uint32_t>(rim_corners_.size() / 4);
            corners_.insert(corners_.end(), rim_corners_.begin(), rim_corners_.end());
            add_veil();
            veils_ = static_cast<uint32_t>(corners_.size() / 4) - ground_ - rims_;
            ground_mesh_ = graphics_.add_mesh(corners_.data(), corners_.size() / 4);
            for (std::vector<Corner>* const corners : {&corners_, &rim_corners_, &last_row_[0], &last_row_[1]}) *corners = {};
            return next();
        default: return false;
    }
}

std::vector<int> Grove::shaders() {
    add_shaders();
    return {page_shader_, tree_shader_, ground_shader_};
}

void Grove::add_shaders() {
    if (page_shader_ >= 0) return;
    // Graphics only keeps views of the texts.
    const std::string first = kPrecision;
    static const std::string kPageTexts[] = {first + kGusts + kGrowing + kWoodCorner + kPlantCorner + kGrovePageVertex, first + kPlantShape + kGrovePageFragment};
    static const std::string kTreeTexts[] = {first + kGroveLight + kGusts + kNight + kGroveVertex, first + kGroveFragment};
    static const std::string kGroundTexts[] = {first + kGroveLight + kNight + kGroveGroundVertex, first + kGroveGroundFragment};
    // The title and the rooms have a grove each.
    const auto add = [&](const char* name, const std::string (&texts)[2]) {
        const int known = graphics_.find_shader(name);
        return known >= 0 ? known : graphics_.add_shader(name, texts[0], texts[1]);
    };
    page_shader_ = add("pictures of the grove", kPageTexts);
    tree_shader_ = add("grove", kTreeTexts);
    ground_shader_ = add("ground of the grove", kGroundTexts);
}

// --- The pictures ----------------------------------------------------------------------------------------------------

void Grove::make_page() {
    page_ = graphics_.add_surface(page_width_, page_height_);
    graphics_.set_target(page_);
    graphics_.clear(0);
    graphics_.reset_target();
}

bool Grove::paint(int number_of_look, int from, int count) {
    const GroveLook& look = kGroveLook[number_of_look];
    const double size = look.far ? kSmaller : 1, sine = sight_.sine, cosine = sight_.cosine;
    const int wide = page_width_ / kInRow, high = page_height_ / kRows;
    const Graphics::Settings before = graphics_.settings();
    graphics_.set_target(page_);
    graphics_.set_view(number(-kCellWide / 2 / size), number(-(kCellHigh - kBelow) / size), number(kCellWide / size), number(kCellHigh / size),
                       {number_of_look % kInRow * wide, number_of_look / kInRow * high, wide, high});
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 2, 6);
    graphics_.set_shader(page_shader_);
    put(graphics_, "Moon", kFromMoon);
    put(graphics_, "Behind", kFromBehind);
    put(graphics_, "Eye", {0, number(sine), number(cosine)});
    put(graphics_, "Wind", {0, 0});
    put(graphics_, "Rain", 0.0f);
    put_texture(graphics_, "Bark", shaders_.pattern(ShaderSet::kBark), Graphics::kFiltered | Graphics::kRepeated);
    const float per_pixel = number(wide / kCellWide * size);
    // So much the other crowns take away from one, or from the trunk: those above it the most.
    const auto put_others = [&](const Lobe* own) {
        float others[16] = {};
        float* to = others;
        for (int i = 0; i < look.count(); i++) {
            const Lobe& other = look.lobes[i];
            if (&other == own || to == others + 16) continue;
            const SightPlace at = seen_from(sight_, {static_cast<double>(other.across), static_cast<double>(other.toward), static_cast<double>(other.up)});
            const bool is_above = !own || other.up > own->up + 4, is_before = own && other.toward > own->toward;
            *to++ = number(at.across);
            *to++ = number(-at.above) + (is_above ? 0.34f : 0.10f) * other.radius;
            *to++ = 1 / other.radius;
            *to++ = !own ? 0.42f : is_above ? 0.62f : is_before ? 0.40f : 0;
        }
        put(graphics_, "Others", others);
    };

    if (from == 0) outline_ = {};
    int piece = 0;
    const auto is_wanted = [&] { return piece++ >= from && piece <= from + count; };
    const auto draw = [&](int mesh, const std::vector<Corner>& corners, const Matrix& place) {
        graphics_.set_matrix(Graphics::kWorld, place);
        graphics_.draw_mesh(mesh, 0, static_cast<uint32_t>(corners.size() / 4), graphics_.plain().texture);
        const auto& at = place.at;
        for (size_t i = 0; i + 4 <= corners.size(); i += 4) {
            SightPlace quad[4];
            for (size_t j = 0; j < 4; j++) {
                const Corner& corner = corners[i + j];
                quad[j] = {static_cast<double>(at[0] * corner.x + at[4] * corner.y + at[8] * corner.z + at[12]), -static_cast<double>(at[1] * corner.x + at[5] * corner.y + at[9] * corner.z + at[13])};
            }
            outline_.add(quad);
        }
    };
    put(graphics_, "Canvas", {0, 0, per_pixel, per_pixel});
    put_others(nullptr);
    for (const GroveLook::Stem& stem : look.stems()) {
        if (!is_wanted()) continue;
        const double across = stem.wide / kStemWide, up = stem.high / kStemHigh, aside = stem.aside / std::max(stem.high, 1.0) * up;
        draw(stem_mesh_, stem_, {{number(across), 0, 0, 0, 0, number(cosine * across), 0, 0, number(aside), number(-sine * up), 0, 0, 0, 0, 0, 1}});
    }
    std::vector<const Lobe*> order;
    for (int i = 0; i < look.count(); i++) order.push_back(&look.lobes[i]);
    std::stable_sort(order.begin(), order.end(), [](const Lobe* a, const Lobe* b) { return a->toward < b->toward; });
    for (size_t i = 0; i < order.size(); i++) {
        if (!is_wanted()) continue;
        const Lobe& lobe = *order[i];
        const int kind = static_cast<int>(look.kind(lobe)), variant = static_cast<int>(static_cast<size_t>(number_of_look) + i) % kLobeVariants;
        const double scale = static_cast<double>(lobe.radius) / lobe_tree(look.kind(lobe)).radius, tall = scale * static_cast<double>(lobe.stretch), turned = (number_of_look + static_cast<int>(i)) % 2 ? -1 : 1;
        const SightPlace at = seen_from(sight_, {static_cast<double>(lobe.across), static_cast<double>(lobe.toward), static_cast<double>(lobe.up)});
        put_others(&lobe);
        put(graphics_, "Canvas", {0, 0, per_pixel * number(scale), per_pixel * number(scale)});
        // The normals of one that is turned around would be wrong for the moon, which stands aside.
        put(graphics_, "Moon", {kFromMoon[0] * number(turned), kFromMoon[1], kFromMoon[2]});
        draw(leaf_meshes_[kind][variant], leaves_[kind][variant], {{number(scale * turned), 0, 0, 0, 0, number(cosine * tall), 0, 0, 0, number(-sine * tall), 0, 0, number(at.across), number(-at.above), 0, 1}});
    }
    graphics_.set_shader(-1);
    graphics_.reset_target();
    graphics_.set_settings(before);
    return piece > from + count;
}

// In every row it is as wide as the tree there, because a quad costs the same whether it shows something or not.
std::vector<Grove::Knot> Grove::weave(int number_of_look) const {
    const GroveLook& look = kGroveLook[number_of_look];
    const double size = look.far ? kSmaller : 1, tall = look.high(), edge = kCellWide / 2 / size - 1;
    const int columns = look.far ? 6 : 5, rows = 8;
    const double top = std::min(outline_.top(), (kCellHigh - kBelow) / size - 1), bottom = std::max(outline_.bottom(), 1 - kBelow / size), high = (top - bottom) / rows;
    const auto knot = [&](double across, double above) {
        const Vector at = placed_by(sight_, {across, above, nearness_of(look, sight_, across, above)});
        Knot made;
        made.x = number(at.x);
        made.y = number(at.y);
        made.z = number(std::max(at.z, -4.0));
        made.up = number(std::clamp(at.z / tall, 0.0, 1.0));
        const double cell_wide = page_width_ / kInRow, cell_high = page_height_ / kRows;
        made.u = number((number_of_look % kInRow + across * size / kCellWide + 0.5) * cell_wide / page_width_);
        made.v = number((number_of_look / kInRow + 1 - (above * size + kBelow) / kCellHigh) * cell_high / page_height_);
        return made;
    };
    // Between two lines nothing reaches over the edges, if each is as wide as the widest place beside it.
    std::vector<std::vector<Knot>> lines;
    for (int line = 0; line <= rows; line++) {
        const double above = top - high * line;
        const Silhouette::Span wide = outline_.between(above - high, above + high);
        const double left = std::max(static_cast<double>(wide.left), -edge), right = std::min(static_cast<double>(wide.right), edge);
        std::vector<Knot>& knots = lines.emplace_back();
        for (int column = 0; column <= columns; column++) knots.push_back(knot(left + (right - left) * column / columns, above));
    }
    std::vector<Knot> net;
    for (size_t row = 0; row + 1 < lines.size(); row++) {
        for (size_t column = 0; column + 1 < lines[row].size(); column++) {
            for (const Knot& at : {lines[row][column], lines[row][column + 1], lines[row + 1][column + 1], lines[row + 1][column]}) net.push_back(at);
        }
    }
    return net;
}

// --- What stands there -----------------------------------------------------------------------------------------------

// Which quads of the room are which tree
void Grove::add_models(const Props& room) {
    models_.clear();
    is_seen_.clear();
    const auto stands = [](const auto& tree, const Props::Grown& one) { return std::fabs(tree.x - one.x) <= 1 && std::fabs(tree.y - one.y) <= 1; };
    for (const Props::Grown& one : room.grown) {
        const auto tree = std::find_if(trees_.begin(), trees_.end(), [&](const GroveTree& at) { return stands(at, one); });
        const bool is_pair = std::any_of(room.grown.begin(), room.grown.end(), [&](const Props::Grown& at) { return at.later != one.later && stands(at, one); });
        const int x = static_cast<int>(one.x), y = static_cast<int>(one.y);
        models_.push_back({one.first, one.count, static_cast<size_t>(tree - trees_.begin()), one.later, is_pair, number(chance(x, y, 264))});
    }
    std::sort(models_.begin(), models_.end(), [](const Model& a, const Model& b) { return a.first < b.first; });
}

// Where rain meets a tree
void Grove::add_crowns(const GroveTree& tree) {
    const GroveLook& look = kGroveLook[tree.look];
    const size_t first = crowns_.size();
    crowns_.push_back({number(tree.x), number(tree.y), number(tree.z + look.high() * tree.size / 2), 0, look.count()});
    for (int i = 0; i < look.count(); i++) {
        const Lobe& lobe = look.lobes[i];
        const double up = static_cast<double>(lobe.up) * tree.size;
        const Valley::Crown crown{number(tree.x + static_cast<double>(lobe.across) * tree.size + tree.leans * up), number(tree.y + static_cast<double>(lobe.toward) * tree.size), number(tree.z + up),
                                  lobe.radius * number(tree.size)};
        Valley::Crown& all = crowns_[first];
        all.wide = std::max(all.wide, std::hypot(crown.x - all.x, crown.y - all.y, crown.z - all.z) + crown.wide);
        crowns_.push_back(crown);
    }
}

void Grove::add_tree(const GroveTree& tree) {
    constexpr double kMistHigh = 30, kNear = 1000;
    firsts_.push_back(static_cast<uint32_t>(corners_.size() / 4));
    if (tree.y > kNear && tree.stands <= 0) add_crowns(tree);
    // In the best qualities those in the rooms and beside the way are models.
    if ((tree.of_room || tree.beside) && is_full(quality_)) return;
    const int x = static_cast<int>(tree.x), y = static_cast<int>(tree.y);
    const double mist = Valley::haze(tree.x, tree.y), own = 0.498 * chance(x, y, 262) + (tree.of_room ? 0.502 : 0), tone = 0.5 + 0.5 * tree.tone;
    for (const Knot& at : nets_[tree.look]) {
        const double z = static_cast<double>(at.z) * tree.size;
        corners_.push_back({number(tree.x + static_cast<double>(at.x) * tree.size + tree.leans * z), number(tree.y - tree.stands + static_cast<double>(at.y) * tree.size), number(tree.z + z),
                            packed(static_cast<double>(at.up), mist * std::exp(-std::max(z, 0.0) / kMistHigh), tone, own), at.u, at.v});
    }
}

void Grove::add_ground_row(double y) {
    const auto corner = [&](double x, double at_y) {
        constexpr double kStep = 2, kDark = 0.62, kReach = 34;
        const double rise_x = (Valley::ground(x + kStep, at_y) - Valley::ground(x - kStep, at_y)) / (2 * kStep), rise_y = (Valley::ground(x, at_y + kStep) - Valley::ground(x, at_y - kStep)) / (2 * kStep);
        const double length = std::sqrt(1 + rise_x * rise_x + rise_y * rise_y);
        double open = 1;
        for (auto tree = trees_.begin() + static_cast<ptrdiff_t>(find(at_y - 2 * kReach)); tree != trees_.end() && tree->y < at_y + 2 * kReach; ++tree) {
            if (tree->of_room && is_full(quality_)) continue;
            constexpr double kNothing = 2.6;  // so far away it keeps less than a thousandth of the light
            const double wide = std::max(kGroveLook[tree->look].wide() * tree->size * 0.62, kReach * 0.5), across = (tree->x - x) / wide, down = (tree->y - at_y) / wide;
            if (std::fabs(across) < kNothing) open *= 1 - kDark * std::exp(-across * across - down * down);
        }
        const double patch = 0.5 + 0.5 * std::sin(x * 0.017 + 1.7 * std::sin(at_y * 0.011)) * std::sin(at_y * 0.023 + 1.1 * std::sin(x * 0.013));
        const double there = x < kFadesFrom || x > kFadesTo ? 1 : 0;
        return Corner{number(x), number(at_y), number(Valley::ground(x, at_y)), packed(open, Valley::haze(x, at_y), patch, there), number(-rise_x / length), number(-rise_y / length)};
    };
    const auto add = [&](std::vector<Corner>& upper, double from, double to) {
        if (y + kCell <= Valley::wall_line(from) - kCell) return;  // behind the wall
        const auto row = [&](double at_y) {
            std::vector<Corner> corners;
            for (double x = from; x <= to; x += kCell) corners.push_back(corner(x, at_y));
            return corners;
        };
        if (upper.empty()) upper = row(y);
        std::vector<Corner> lower = row(y + kCell);
        for (size_t i = 1; i < upper.size(); i++) {
            const double x = from + static_cast<double>(i) * kCell;
            std::vector<Corner>& all = x == kFadesFrom || x - kCell == kFadesTo ? rim_corners_ : corners_;
            for (const Corner& at : {upper[i - 1], upper[i], lower[i], lower[i - 1]}) all.push_back(at);
        }
        upper = std::move(lower);
    };
    add(last_row_[0], Valley::kWest, kFadesFrom);
    add(last_row_[1], kFadesTo, Valley::kEast);
}

// The air before the rooms' own ground.
void Grove::add_veil() {
    constexpr double kFrom = KeptFloor::kWallY, kTo = Valley::kClear;
    const auto corner = [](double x, double y) { return Corner{number(x), number(y), 0, packed(0, 0, 0, 1), 0, 0}; };
    for (double y = kFrom; y < kTo; y += kCell) {
        const double next = std::min(y + kCell, kTo);
        for (const Corner& at : {corner(kFadesFrom - kCell, y), corner(kFadesTo + kCell, y), corner(kFadesTo + kCell, next), corner(kFadesFrom - kCell, next)}) corners_.push_back(at);
    }
}

size_t Grove::find(double row) const {
    return static_cast<size_t>(std::lower_bound(trees_.begin(), trees_.end(), row, [](const GroveTree& tree, double at) { return tree.y < at; }) - trees_.begin());
}

// --- Drawing it ------------------------------------------------------------------------------------------------------

void Grove::use(const Frame& frame, int shader) {
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_filter(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shader);
}

// Nothing has to be done for a camera that stands still.
void Grove::look_for_trees(const TiltedCamera& camera) {
    const TiltedCamera::Way eye = camera.eye();
    const std::array<double, 9> now{static_cast<double>(eye.x), static_cast<double>(eye.y), static_cast<double>(eye.z), camera.sine(), camera.focal(), camera.width(), camera.height(), camera.x, camera.y};
    if (is_seen_.size() == trees_.size() && now == seen_by_) return;
    seen_by_ = now;
    is_seen_.clear();
    for (const GroveTree& tree : trees_) is_seen_.push_back(Woods::is_seen(tree, camera));
}

// In the better qualities each of the game's trees takes the place of another one at a moment of its own, or all of their leaves would be there
// twice for a while.
void Grove::change_trees(double passed) {
    constexpr double kEach = 0.25;
    for (Model& model : models_) {
        const bool is_seen = model.tree >= trees_.size() || is_seen_[model.tree];
        const double part = std::clamp((passed - static_cast<double>(model.moment) * (1 - kEach)) / kEach, 0.0, 1.0);
        model.there = !is_seen ? 0 : !model.is_pair ? 1 : model.later ? number(part) : part < 1 ? 1 : 0;
    }
}

void Grove::begin(const Frame& frame, const Colour& air) {
    if (!trees_mesh_) return;
    look_for_trees(frame.camera);
    air_ = air;
    clear_ = Valley::clear_to(frame.camera);
    low_ = quality_ == Quality::kSmallest ? frame.camera.low() : 0;
    // First the game's trees appear before the others, and then these go.
    constexpr double kAppear = 0.80, kThere = 0.62, kGone = 0.44;
    const auto passed = [&](double from, double to) { return std::clamp((from - frame.camera.low()) / (from - to), 0.0, 1.0); };
    const auto softly = [](double part) { return number(part * part * (3 - 2 * part)); };
    near_ = softly(is_full(quality_) ? std::ceil(passed(kAppear, kGone)) : passed(kAppear, kThere));
    change_trees(passed(kAppear, kGone));
    const Look look(graphics_, shaders_, frame);
    const Lighting& lighting = frame.lighting;
    const Mood& mood = lighting.mood();
    const float low = number(frame.camera.low());
    for (const int shader : {tree_shader_, ground_shader_}) {
        // The ground of the rooms is as light where one goes over into the other, and so are the models of trees.
        const float bright = mood.exposure * (is_full(quality_) ? shader == tree_shader_ ? 1.0f : 1.12f : shader == tree_shader_ ? 1.35f : 1.30f);
        const Colour key = mood.key * bright;
        graphics_.set_shader(shader);
        put(graphics_, "Around", mood.ambient * bright);
        put(graphics_, "Main", key * (1 - low));
        put(graphics_, "Behind", key * low);
        put(graphics_, "Haze", air);
        put(graphics_, "Far", {number(Valley::clear_to(frame.camera)), number(1 / Valley::kHazy), quality_ == Quality::kSmallest ? low : 0});
        put(graphics_, "Rows", frame.camera.rows().at);
        look.put_lamps();
        put(graphics_, "Night", {lighting.sky(), lighting.clouds(), lighting.wet(), frame.time});
        put(graphics_, "Wind", {frame.time, mood.wind});
        put(graphics_, "OfRooms", 1 - softly(passed(kThere, kGone)));
        put(graphics_, "KeyFrom", lighting.sun().from);
    }
    graphics_.set_shader(-1);
}

void Grove::draw_ground(const Frame& frame) {
    if (!ground_mesh_) return;
    use(frame, ground_shader_);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    put(graphics_, "Whole", 1.0f);
    graphics_.set_blending(false);
    graphics_.draw_mesh(ground_mesh_, 0, ground_, graphics_.plain().texture);
    graphics_.set_blending(true);
    put(graphics_, "Whole", 0.0f);
    graphics_.draw_mesh(ground_mesh_, ground_, rims_, graphics_.plain().texture);
    if (low_ > 0) {
        put(graphics_, "Whole", -1.0f);
        graphics_.draw_mesh(ground_mesh_, ground_ + rims_, veils_, graphics_.plain().texture);
    }
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

// As the shaders have it.
Grove::Air Grove::air(double row) const {
    constexpr float kShown = 0.8f;
    return {air_ * kShown, number(low_ * (1 - std::exp(std::min(row - clear_, 0.0) / Valley::kHazy)))};
}

bool Grove::has(double from, double to) const {
    for (size_t i = find(from); i < trees_.size() && trees_[i].y < to; i++) {
        if (firsts_[i + 1] > firsts_[i] && is_seen_[i]) return true;
    }
    return false;
}

void Grove::draw(const Frame& frame, double from, double to, float mark) {
    constexpr int kMostBeside = 4;  // cost less in the same piece than two pieces do
    use(frame, tree_shader_);
    graphics_.set_alpha_mark(mark);
    const size_t end = find(to);
    for (size_t i = find(from); i < end; i++) {
        if (!is_seen_[i]) continue;
        const size_t first = i;
        size_t last = i;
        for (int beside = 0; ++i < end && beside <= kMostBeside;) {
            if (is_seen_[i]) last = i, beside = 0;
            else beside++;
        }
        i = last;
        if (firsts_[last + 1] > firsts_[first]) graphics_.draw_mesh(trees_mesh_, firsts_[first], firsts_[last + 1] - firsts_[first], page_);
    }
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

}  // namespace beyond
