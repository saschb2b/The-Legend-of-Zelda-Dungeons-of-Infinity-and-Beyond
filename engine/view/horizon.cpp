#include "view/horizon.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>

#include "view/afloat.h"
#include "view/chance.h"
#include "view/grove_shaders.h"
#include "view/horizon_shaders.h"
#include "view/hours.h"
#include "view/plant_shaders.h"
#include "view/shader_tools.h"
#include "view/season_leaves.h"
#include "view/shaders.h"
#include "view/sky_star_shaders.h"
#include "view/sky_weather.h"
#include "view/soft_noise.h"
#include "view/wind.h"
#include "view/stage.h"
#include "view/valley.h"
#include "view/wood_maker.h"
#include "view/wood_shaders.h"

namespace beyond {

namespace {

// From where the trees are painted: nearly from the side, a little from above.
constexpr PlantSight kSide{0.156, 0.988};
constexpr int kPageWide = 4096, kPageHigh = 2048, kInRow = 7, kRows = 3;
constexpr double kCellWide = 112, kCellHigh = 128, kBelow = 18, kSmaller = 0.5;  // as in grove.h
constexpr double kRimWide = kRim * kTile;
constexpr double kLargest = 5;    // of a tree, as its colour says it
constexpr double kOver = 14;      // so far the land of the forest grows over the edge of the rooms, here more and there less
constexpr float kInEarth = -0.72f;  // and what lies under one lacks so much of its light, which is 0.8 of all elsewhere

float number(double value) { return static_cast<float>(value); }
uint32_t part(double value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255)); }
uint32_t packed(double red, double green, double blue, double alpha) { return part(red) | part(green) << 8 | part(blue) << 16 | part(alpha) << 24; }
double smooth(double low, double high, double at) {
    const double share = std::clamp((at - low) / (high - low), 0.0, 1.0);
    return share * share * (3 - 2 * share);
}

// From 0 to 1, softly from place to place, with cells so wide
double waves(double x, double y, double cell, int which) {
    static const NoiseField fields[] = {NoiseField(64, 64, 901), NoiseField(64, 64, 902), NoiseField(64, 64, 903), NoiseField(64, 64, 904), NoiseField(64, 64, 905)};
    constexpr double kFar = 64 * 1000;
    return fields[which % static_cast<int>(std::size(fields))].at(x / cell + kFar + which * 7.3, y / cell + kFar + which * 3.1);
}

}  // namespace

double Horizon::Room::away(double x, double y) const { return std::hypot(std::max({left - x, x - right, 0.0}), std::max({top - y, y - bottom, 0.0})); }

double Horizon::away(double x, double y) const {
    double least = 1e9;
    for (const Room& room : rooms_) least = std::min(least, room.away(x, y));
    return least;
}

double Horizon::inside(double x, double y) const {
    double least = kOver;
    for (const Room& room : rooms_) {
        if (room.away(x, y) > 0) continue;
        const auto look = [&](double far, double out_x, double out_y) {
            if (away(out_x, out_y) > 0) least = std::min(least, far);
        };
        look(x - room.left, room.left - 1, y);
        look(room.right - x, room.right + 1, y);
        look(y - room.top, x, room.top - 1);
        look(room.bottom - y, x, room.bottom + 1);
    }
    return least;
}

// --- What there is at this time --------------------------------------------------------------------------------------

namespace {

const Hour& noon_of(bool winter) {
    static const Hour kNoon[2] = {hour_at(12), hour_at(12, 0, true)};
    return kNoon[winter ? 1 : 0];
}

}  // namespace

bool Horizon::is_there(const RoomModels& rooms) { return rooms.current() && rooms.is_open_to_sky(rooms.current()->place); }

bool Horizon::is_near(const RoomModels& rooms) {
    constexpr int kVillage = 6;
    return is_forest(rooms) || rooms.floor() == kVillage;
}

void Horizon::close() {
    castle_.close();
    clouds_.close(graphics_);
    stars_.close(graphics_);
    if (page_) graphics_.remove_texture(page_);
    for (int* const mesh : {&land_, &trees_mesh_}) {
        if (*mesh) graphics_.remove_block(*mesh);
        *mesh = 0;
    }
    forget_shapes();
    page_ = painted_ = 0;
    rooms_.clear();
}

// The colours are as far from those of noon as the sky of that hour is from its own at noon. Before a shower they are those of the hour itself: clouds without
// any blue behind them. While the sun is low none of them is so bright that the lens would take its hue away.
Horizon::Look Horizon::at_hour(const Look& noon, const Hour& hour) {
    const Hour& day = noon_of(hour.winter);
    Mood even{};
    even.exposure = 1;
    const float bright = beyond::at_hour(even, hour).exposure, grey = grey_of(hour);
    const float low = 1 - part_of(hour.sun.way[2], 0.32f, 0.72f);
    const auto strongest = [](const Colour& of) { return std::max({of.red, of.green, of.blue, 0.01f}); };
    const auto like = [&](const Colour& mine, const Colour& now, const Colour& then, float most, const Colour& in_clouds) {
        const Colour other = both(mine, Colour{now.red / then.red, now.green / then.green, now.blue / then.blue}) * bright;
        return mix(other * std::min(mix(std::max(strongest(mine), most), most, low) / strongest(other), 1.0f), in_clouds * bright, grey);
    };
    Look look = noon;
    look.low = like(noon.low, hour.horizon, day.horizon, 0.86f, hour.horizon * 0.92f);
    look.high = like(noon.high, hour.zenith, day.zenith, 0.86f, hour.zenith * 0.80f);
    look.sun = like(noon.sun, hour.glow, day.glow, 1.15f, hour.horizon);
    look.glows = part_of(strongest(hour.glow), 0.01f, 0.5f);
    look.wind = noon.wind * (1 + 1.2f * hour.rain);
    return look;
}

// The woods turn with the trees of the village (season_leaves.h), and in spring many of them blossom.
Horizon::Look Horizon::in_season(const Look& usual, const Season& season) {
    struct Colours {
        Colour grass, meadow, wood;
        float leaves[4][4];
        float others;
    };
    constexpr Colours kSpring{{0.185f, 0.375f, 0.090f}, {0.330f, 0.470f, 0.125f}, {0.120f, 0.235f, 0.070f},
                              {{0.165f, 0.345f, 0.070f, 0.40f}, {0.275f, 0.415f, 0.080f, 0.36f}, {0.860f, 0.470f, 0.570f, 0.14f}, {0.880f, 0.800f, 0.790f, 0.12f}}, 0.24f};
    constexpr Colours kAutumn{{0.250f, 0.300f, 0.092f}, {0.400f, 0.360f, 0.120f}, {0.270f, 0.165f, 0.050f},
                              {{0.480f, 0.300f, 0.060f, 0.40f}, {0.440f, 0.190f, 0.050f, 0.40f}, {0.430f, 0.105f, 0.060f, 0.30f}, {0.215f, 0.285f, 0.070f, 0.36f}}, 0.20f};
    const bool blossoms = season.is(Season::kSpring);
    const float much = static_cast<float>(blossoms ? open_by(season) : turned_by(season));
    if (much <= 0) return usual;
    const Colours& there = blossoms ? kSpring : kAutumn;
    Look look = usual;
    look.grass = mix(usual.grass, there.grass, much);
    look.meadow = mix(usual.meadow, there.meadow, much);
    look.wood = mix(usual.wood, there.wood, much);
    look.others = there.others * much;
    for (int kind = 0; kind < 4; kind++) {
        for (int part = 0; part < 4; part++) look.leaves[kind][part] = mix(usual.leaves[kind][part], there.leaves[kind][part], much);
    }
    return look;
}

Horizon::Look Horizon::look_of(const Lighting& lighting, const RoomModels& rooms) {
    if (is_forest(rooms)) {
        const Night& night = lighting.night();
        const float flash = night.flash();
        return {Colour{0.150f, 0.215f, 0.315f} + Colour{0.26f, 0.29f, 0.32f} * flash, Colour{0.040f, 0.060f, 0.105f} + Colour{0.08f, 0.10f, 0.15f} * flash, {0.42f, 0.52f, 0.68f},
                {0.065f, 0.150f, 0.075f}, {0.105f, 0.185f, 0.075f}, {0.030f, 0.070f, 0.050f}, 1.3f,
                {{0.060f, 0.185f, 0.120f, 0.45f}, {0.085f, 0.215f, 0.110f, 0.40f}, {0.050f, 0.160f, 0.125f, 0.40f}, {0.075f, 0.170f, 0.090f, 0.40f}},
                2.2f};
    }
    const RoomModel* const here = rooms.current();
    if (here && here->evening) {
        return {{0.42f, 0.44f, 0.62f}, {0.07f, 0.11f, 0.26f}, {0.95f, 0.62f, 0.50f},
                {0.80f, 0.86f, 0.98f}, {0.88f, 0.93f, 1.00f}, {0.34f, 0.42f, 0.50f}, 0,
                {{0.40f, 0.50f, 0.54f, 0.2f}, {0.62f, 0.68f, 0.74f, 0.2f}, {0.30f, 0.42f, 0.44f, 0.2f}, {0.70f, 0.75f, 0.82f, 0.2f}},
                0.5f};
    }
    const auto now = [&](const Look& noon) { return here && Lighting::has_hours(*here) ? at_hour(noon, lighting.hour()) : noon; };
    if (here && here->snows) {
        return now({{0.92f, 0.93f, 0.98f}, {0.26f, 0.50f, 0.84f}, {1.15f, 0.94f, 0.68f},
                {0.92f, 0.86f, 0.82f}, {0.98f, 0.92f, 0.86f}, {0.38f, 0.45f, 0.48f}, 0,
                {{0.42f, 0.52f, 0.52f, 0.2f}, {0.66f, 0.71f, 0.76f, 0.2f}, {0.32f, 0.44f, 0.42f, 0.2f}, {0.74f, 0.78f, 0.84f, 0.2f}},
                0.5f});
    }
    const Look usual{{0.82f, 0.91f, 1.00f}, {0.15f, 0.40f, 0.86f}, {1.25f, 1.02f, 0.68f},
                     {0.170f, 0.330f, 0.095f}, {0.300f, 0.420f, 0.120f}, {0.085f, 0.185f, 0.055f}, 0.15f,
                     {{0.115f, 0.260f, 0.050f, 0.42f}, {0.215f, 0.330f, 0.055f, 0.40f}, {0.720f, 0.360f, 0.430f, 0.16f}, {0.700f, 0.430f, 0.090f, 0.20f}},
                     1.1f};
    return now(in_season(usual, lighting.season()));
}

Horizon::Air Horizon::air(const Lighting& lighting, const RoomModels& rooms, const TiltedCamera& camera) {
    const Look look = look_of(lighting, rooms);
    if (is_forest(rooms)) return {Heights::air(lighting.night(), lighting.fireworks()), 160, 1 / 900.0f, 0.86f};
    // It is warm towards the sun. Mist and rain are nearer and thicker.
    const Lighting::Sun& sun = lighting.sun();
    const float to_sun = (camera.ahead().x * sun.from[0] + camera.ahead().y * sun.from[1]) / std::hypot(sun.from[0], sun.from[1]), warm = (0.06f + 0.34f * std::pow(std::max(to_sun, 0.0f), 2.0f)) * look.glows;
    const float mist = std::min(lighting.mist() + 0.5f * lighting.shower(), 1.0f);
    return {(look.low * 0.66f + look.high * 0.24f) * (1 - warm) + look.sun * (0.80f * warm), 220 * (1 - 0.55f * mist), (1 + 2.5f * mist) / 2300.0f, 0.88f};
}

// --- Making it -------------------------------------------------------------------------------------------------------

void Horizon::add_shaders() {
    if (page_shader_ >= 0) return;
    // Graphics only keeps views of the texts.
    const std::string first = kPrecision;
    static const std::string kPage[] = {first + kGusts + kGrowing + kWoodCorner + kPlantCorner + kGrovePageVertex, first + kPlantShape + kSidePageFragment};
    static const std::string kTree[] = {first + kSideTreeVertex, first + kSideTreeFragment};
    static const std::string kLand[] = {first + kLandVertex, first + kLandFragment};
    static const std::string kSky[] = {first + kPlainVertex, first + "#define LIGHT\n" + kSkyStars + kSkyFragment, first + kSkyStars + kSkyFragment};
    page_shader_ = graphics_.add_shader("trees from the side", kPage[0], kPage[1]);
    tree_shader_ = graphics_.add_shader("trees around", kTree[0], kTree[1]);
    land_shader_ = graphics_.add_shader("land around", kLand[0], kLand[1]);
    for (const bool is_full : {false, true}) sky_shaders_[is_full] = graphics_.add_shader(is_full ? "sky around" : "sky around, small", kSky[0], kSky[is_full ? 2 : 1]);
}

std::vector<int> Horizon::shaders(Quality quality) {
    add_shaders();
    std::vector<int> all = castle_.shaders(quality);
    all.insert(all.end(), {page_shader_, tree_shader_, land_shader_, sky_shaders_[is_full(quality)]});
    return all;
}

bool Horizon::make_next(const RoomModels& rooms) {
    add_shaders();
    if (page_ && !is_as_painted()) close();
    if (paint_next()) return true;
    if (!is_forest(rooms)) return false;
    castle_.open(shaders_.quality(), 4);
    return castle_.prepare();
}

bool Horizon::is_as_painted() const { return !graphics_.is_blank(page_) && (page_wide_ == kPageWide) == is_full(shaders_.quality()); }

// One step of the trees' pictures: first the leaves of each kind, then a trunk with its roots, piece by piece, then one tree after the other. WoodStock keeps the
// trunks of the title, which has another camera.
bool Horizon::paint_next() {
    constexpr int kKinds = kLobeKinds, kFirst = kKinds + 1, kLast = kFirst + kGroveLooks;
    if (painted_ == kLast) return false;
    if (painted_ < kKinds) {
        for (int variant = 0; variant < variants_of(static_cast<LobeKind>(painted_)); variant++) {
            std::vector<Corner>& leaves = leaves_[painted_][variant];
            leaves = grow_lobe(static_cast<LobeKind>(painted_), variant, kSide);
            leaf_meshes_[painted_][variant] = graphics_.add_mesh(leaves.data(), leaves.size() / 4);
        }
    } else if (painted_ == kKinds) {
        if (!maker_) maker_.emplace(large_tree(), 0, kSide);
        if (maker_->step()) return true;
        stem_ = maker_->take();
        maker_.reset();
        for (Corner& corner : stem_) {
            corner.x -= number(large_tree().middle);
            corner.y += number(large_tree().stands);
        }
        stem_mesh_ = graphics_.add_mesh(stem_.data(), stem_.size() / 4);
    } else {
        constexpr double kSoft = 0.02;  // From far away its edges are wider.
        const int look = painted_ - kFirst;
        const double size = kGroveLook[look].far ? kSmaller : 1;
        if (look == 0) {
            // In the lighter qualities these pictures are half as large, because the whole one is.
            const int smaller = is_full(shaders_.quality()) ? 1 : 2;
            page_wide_ = kPageWide / smaller, page_high_ = kPageHigh / smaller;
            page_ = graphics_.add_surface(page_wide_, page_high_);
        }
        const Graphics::Settings before = graphics_.settings();
        graphics_.set_target(page_);
        graphics_.set_depth(0);
        if (look == 0) graphics_.clear(0);
        Silhouette outline;
        paint(look, outline);
        const Silhouette::Span wide = outline.between(outline.bottom(), outline.top());
        const double beside = std::max(-static_cast<double>(wide.left), static_cast<double>(wide.right)) * size / kCellWide;
        filled_[look] = {std::min(beside + kSoft, 0.5), std::max((outline.bottom() * size + kBelow) / kCellHigh - kSoft, 0.0), std::min((outline.top() * size + kBelow) / kCellHigh + kSoft, 1.0)};
        graphics_.set_shader(-1);
        graphics_.reset_target();
        graphics_.set_settings(before);
        if (painted_ == kLast - 1) {
            graphics_.add_smaller(page_);
            forget_shapes();
        }
    }
    painted_++;
    return true;
}

void Horizon::forget_shapes() {
    for (auto& kind : leaf_meshes_) {
        for (int& mesh : kind) {
            if (mesh) graphics_.remove_block(std::exchange(mesh, 0));
        }
    }
    if (stem_mesh_) graphics_.remove_block(std::exchange(stem_mesh_, 0));
    for (auto& kind : leaves_) {
        for (std::vector<Corner>& leaves : kind) leaves = {};
    }
    stem_ = {};
    maker_.reset();
}

// As Grove::paint does it for the title's camera
void Horizon::paint(int number_of_look, Silhouette& outline) {
    constexpr double kLeft[3] = {-0.72, 0.30, 0.62};  // the light: to the right, to the eye and up
    const GroveLook& look = kGroveLook[number_of_look];
    const double size = look.far ? kSmaller : 1, sine = kSide.sine, cosine = kSide.cosine;
    const int wide = page_wide_ / kInRow, high = page_high_ / kRows;
    graphics_.set_view(number(-kCellWide / 2 / size), number(-(kCellHigh - kBelow) / size), number(kCellWide / size), number(kCellHigh / size),
                       {number_of_look % kInRow * wide, number_of_look / kInRow * high, wide, high});
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 2, 6);
    graphics_.set_shader(page_shader_);
    put(graphics_, "Eye", {0, number(sine), number(cosine)});
    put(graphics_, "Wind", {0, 0});
    put(graphics_, "Rain", 0.0f);
    put_texture(graphics_, "Bark", shaders_.pattern(ShaderSet::kBark), Graphics::kFiltered | Graphics::kRepeated);
    const float per_pixel = number(wide / kCellWide * size);
    const auto put_others = [&](const Lobe* own) {
        float others[16] = {};
        float* to = others;
        for (int i = 0; i < look.count(); i++) {
            const Lobe& other = look.lobes[i];
            if (&other == own || to == others + 16) continue;
            const SightPlace at = seen_from(kSide, {static_cast<double>(other.across), static_cast<double>(other.toward), static_cast<double>(other.up)});
            const bool is_above = !own || other.up > own->up + 4, is_before = own && other.toward > own->toward;
            *to++ = number(at.across);
            *to++ = number(-at.above) + (is_above ? 0.34f : 0.10f) * other.radius;
            *to++ = 1 / other.radius;
            *to++ = !own ? 0.42f : is_above ? 0.62f : is_before ? 0.40f : 0;
        }
        put(graphics_, "Others", others);
    };
    const auto draw = [&](int mesh, const std::vector<Corner>& corners, const Matrix& place) {
        graphics_.set_matrix(Graphics::kWorld, place);
        graphics_.draw_mesh(mesh, 0, static_cast<uint32_t>(corners.size() / 4), graphics_.plain().texture);
        outline.add(corners, place);
    };
    const auto put_lights = [&](double turned) {
        put(graphics_, "LightLeft", {number(kLeft[0] * turned), number(kLeft[1]), number(kLeft[2])});
        put(graphics_, "LightRight", {number(-kLeft[0] * turned), number(kLeft[1]), number(kLeft[2])});
    };
    put(graphics_, "Canvas", {0, 0, per_pixel, per_pixel});
    put_others(nullptr);
    put_lights(1);
    for (const GroveLook::Stem& stem : look.stems()) {
        const double across = stem.wide / kStemWide, up = stem.high / kStemHigh, aside = stem.aside / std::max(stem.high, 1.0) * up;
        draw(stem_mesh_, stem_, {{number(across), 0, 0, 0, 0, number(cosine * across), 0, 0, number(aside), number(-sine * up), 0, 0, 0, 0, 0, 1}});
    }
    std::vector<const Lobe*> order;
    for (int i = 0; i < look.count(); i++) order.push_back(&look.lobes[i]);
    std::stable_sort(order.begin(), order.end(), [](const Lobe* a, const Lobe* b) { return a->toward < b->toward; });
    for (size_t i = 0; i < order.size(); i++) {
        const Lobe& lobe = *order[i];
        const int kind = static_cast<int>(look.kind(lobe)), variant = static_cast<int>(static_cast<size_t>(number_of_look) + i) % variants_of(look.kind(lobe));
        const double scale = static_cast<double>(lobe.radius) / lobe_tree(look.kind(lobe)).radius, tall = is_whole(look.kind(lobe)) ? scale : scale * static_cast<double>(lobe.stretch), turned = (number_of_look + static_cast<int>(i)) % 2 ? -1 : 1;
        const SightPlace at = seen_from(kSide, {static_cast<double>(lobe.across), static_cast<double>(lobe.toward), static_cast<double>(lobe.up)});
        put_others(&lobe);
        put(graphics_, "Canvas", {0, 0, per_pixel * number(scale), per_pixel * number(scale)});
        put_lights(turned);
        draw(leaf_meshes_[kind][variant], leaves_[kind][variant], {{number(scale * turned), 0, 0, 0, 0, number(cosine * tall), 0, 0, 0, number(-sine * tall), 0, 0, number(at.across), number(-at.above), 0, 1}});
    }
}

// How high the rim of the nearest room is at a place on it, or next to it.
double Horizon::edge(const RoomModels& rooms, double x, double y) const {
    constexpr double kInside = 5;
    double least = 1e9, high = level_;
    rooms.each([&](const RoomModel& room) {
        if (!rooms.is_open_to_sky(room.place)) return;
        const Room place{room.left, room.top, room.right, room.bottom};
        const double far = place.away(x, y);
        if (far >= least) return;
        least = far;
        const double at_x = std::clamp(x, place.left - kRimWide + kInside, place.right + kRimWide - kInside), at_y = std::clamp(y, place.top - kRimWide + kInside, place.bottom + kRimWide - kInside);
        high = room.relief.height_at(at_x, at_y, rooms.is_low(std::clamp(at_x, place.left + 1, place.right - 1), std::clamp(at_y, place.top + 1, place.bottom - 1)));
    });
    return high;
}

// The land without the rooms
double Horizon::ground(double x, double y, double far) const {
    if (forest_) {
        const double hills = 60 * smooth(300, 1200, far) * waves(x, y, 420, 0) + 260 * smooth(900, 3600, far) * waves(x, y, 1100, 1);
        return level_ + Valley::ground(x, std::clamp(y, Valley::kNorth, Valley::kSouth)) * smooth(0, 60, far) + hills * (y < rooms_.front().top ? 0.4 : 1.0);
    }
    // Each of them begins further away than the last one.
    double high = level_;
    if (far > 20) high += 9 * smooth(20, 160, far) * (waves(x, y, 130, 0) - 0.35);
    if (far > 140) high += smooth(140, 1000, far) * (10 + 95 * waves(x, y, 480, 1));
    if (far > 700) high += smooth(700, 2700, far) * (30 + 330 * waves(x, y, 1050, 2) * waves(x, y, 1900, 3));
    if (far > 2500) high += smooth(2500, 5200, far) * (60 + 760 * std::pow(waves(x, y, 2100, 4), 2));
    return high;
}

double Horizon::land_at(const RoomModels& rooms, double x, double y, double far) const {
    // In the forest the banks at its rooms go down so slowly that nobody sees a crest before the trees.
    const double land = ground(x, y, far), own = smooth(kRimWide + 4, kRimWide + (forest_ ? 420 : 90), far);
    return own < 1 ? (edge(rooms, x, y) + 1.2) * (1 - own) + land * own : land;
}

double Horizon::woods(double x, double y, double far) const {
    if (forest_) return 1;
    const double clumps = waves(x, y, 260, 3) * 0.6 + waves(x, y, 110, 4) * 0.4;
    return smooth(0.42, 0.62, clumps + 0.20 * smooth(500, 2200, far) - 0.10 * smooth(300, 0, far));
}

// Where the trees stand: in every cell one, or none
void Horizon::grow() {
    trees_.clear();
    Room all = rooms_.front();
    for (const Room& room : rooms_) all = {std::min(all.left, room.left), std::min(all.top, room.top), std::max(all.right, room.right), std::max(all.bottom, room.bottom)};
    struct Belt {
        double from, to, cell, least, most;
        int first, last;             // looks
        double much;
    };
    constexpr Belt kForest[] = {{14, 330, 40, 1.35, 2.05, kLimeTree, kStoreyTree, 0.94}, {330, 1100, 76, 1.5, 2.2, kLimeTree, kFarHigh, 0.92}, {1100, 2600, 170, 1.7, 2.6, kFarThree, kFarFirs, 0.90}};
    constexpr Belt kLand[] = {{16, 130, 38, 0.85, 1.35, kOwnTree, kThicket, 0.62}, {130, 900, 74, 0.95, 1.6, kOwnTree, kFarHigh, 0.80}, {900, 2300, 128, 1.1, 1.8, kFarThree, kFarBroad, 0.92},
                              {2300, 4300, 230, 1.6, 2.5, kFarThree, kFarBroad, 0.92}};
    const auto fill = [&](const Belt& belt, int number_of_belt) {
        const int left = static_cast<int>(std::floor((all.left - belt.to) / belt.cell)), right = static_cast<int>(std::ceil((all.right + belt.to) / belt.cell));
        const int top = static_cast<int>(std::floor((all.top - belt.to) / belt.cell)), bottom = static_cast<int>(std::ceil((all.bottom + belt.to) / belt.cell));
        for (int row = top; row <= bottom; row++) {
            for (int column = left; column <= right; column++) {
                const auto own = [&](int which) { return chance(column + 512, row + 512, which + 20 * number_of_belt + 700); };
                Tree tree;
                tree.x = (column + (row & 1) * 0.5 + 0.8 * (own(0) - 0.5)) * belt.cell;
                tree.y = (row + 0.8 * (own(1) - 0.5)) * belt.cell;
                tree.away = away(tree.x, tree.y);
                if (tree.away < belt.from || tree.away >= belt.to || own(2) > belt.much * woods(tree.x, tree.y, tree.away)) continue;
                // The castle stands in the north of the forest, and one sees it over its wall.
                if (forest_ && tree.y < all.top + 84 && tree.x > all.left - 700 && tree.x < all.right + 700) continue;
                tree.look = std::min(belt.first + static_cast<int>(own(3) * (belt.last - belt.first + 1)), belt.last);
                tree.size = belt.least + (belt.most - belt.least) * own(4);
                tree.tone = std::clamp(0.5 + 0.7 * (waves(tree.x, tree.y, 300, 0) - 0.5) + 0.5 * (own(5) - 0.5), 0.0, 1.0);
                tree.own = own(6);
                // In the village some of them are in blossom, and some have the colour of autumn.
                const double kind = own(7);
                tree.kind = forest_ ? static_cast<int>(kind * 4) : kind < 0.52 ? 0 : kind < 0.90 ? 1 : tree.away > 900 ? 1 : kind < 0.96 ? 2 : 3;
                trees_.push_back(tree);
            }
        }
    };
    int count = 0;
    if (forest_) for (const Belt& belt : kForest) fill(belt, count++);
    else for (const Belt& belt : kLand) fill(belt, count++);
    std::stable_sort(trees_.begin(), trees_.end(), [](const Tree& a, const Tree& b) { return a.away > b.away; });
}

void Horizon::add_land(const RoomModels& rooms) {
    // Its lines go along the edges of all rooms. Between them and close by they lie near each other, and far away further and further apart.
    const auto lines = [&](double Room::*first, double Room::*last) {
        constexpr double kFine = 20, kNear = 220, kGrows = 1.17, kFar = 5600;
        std::vector<double> edges, all;
        for (const Room& room : rooms_) {
            edges.push_back(room.*first), edges.push_back(room.*last);
            if (forest_) edges.push_back(room.*first + kOver), edges.push_back(room.*last - kOver);
        }
        std::sort(edges.begin(), edges.end());
        for (size_t i = 0; i + 1 < edges.size(); i++) {
            const int cells = static_cast<int>(std::ceil((edges[i + 1] - edges[i]) / kFine));
            for (int j = 0; j < cells; j++) all.push_back(edges[i] + (edges[i + 1] - edges[i]) * j / cells);
        }
        all.push_back(edges.back());
        double step = kFine, way = 0;
        while (way < kFar) {
            way += step;
            if (way > kNear) step *= kGrows;
            all.push_back(edges.back() + way);
            all.push_back(edges.front() - way);
        }
        std::sort(all.begin(), all.end());
        return all;
    };
    const std::vector<double> columns = lines(&Room::left, &Room::right), rows = lines(&Room::top, &Room::bottom);
    struct Point {
        double z = 0, far = 0, wood = 0, open = 1, over = 0;
    };
    std::vector<Point> points(columns.size() * rows.size());
    const auto at = [&](size_t column, size_t row) -> Point& { return points[row * columns.size() + column]; };
    for (size_t row = 0; row < rows.size(); row++) {
        for (size_t column = 0; column < columns.size(); column++) {
            Point& point = at(column, row);
            point.far = away(columns[column], rows[row]);
            if (forest_ && point.far <= 0) point.over = inside(columns[column], rows[row]) / kOver;
            point.z = land_at(rooms, columns[column], rows[row], point.far);
            if (const double much = smooth(forest_ ? 200 : 700, forest_ ? 900 : 2000, point.far); much > 0) point.wood = woods(columns[column], rows[row], point.far) * much;
        }
    }
    // It is darker where trees stand.
    for (const Tree& tree : trees_) {
        const double reach = 34 * tree.size;
        if (tree.away > 700) continue;
        const auto from_x = std::lower_bound(columns.begin(), columns.end(), tree.x - reach) - columns.begin(), from_y = std::lower_bound(rows.begin(), rows.end(), tree.y - reach) - rows.begin();
        for (auto row = static_cast<size_t>(from_y); row < rows.size() && rows[row] < tree.y + reach; row++) {
            for (auto column = static_cast<size_t>(from_x); column < columns.size() && columns[column] < tree.x + reach; column++) {
                at(column, row).open *= 1 - 0.42 * smooth(1, 0.1, std::hypot(columns[column] - tree.x, rows[row] - tree.y) / reach);
            }
        }
    }
    const auto corner_at = [&](size_t column, size_t row) {
        const Point& here = at(column, row);
        const size_t west = column ? column - 1 : column, east = std::min(column + 1, columns.size() - 1), north = row ? row - 1 : row, south = std::min(row + 1, rows.size() - 1);
        const double falls_x = (at(west, row).z - at(east, row).z) / (columns[east] - columns[west]), falls_y = (at(column, north).z - at(column, south).z) / (rows[south] - rows[north]);
        const double length = std::sqrt(falls_x * falls_x + falls_y * falls_y + 1);
        const auto way = [](double value) { return (128 + 127 * value) / 255; };
        return Corner{number(columns[column]), number(rows[row]), number(here.z), packed(way(falls_x / length), way(falls_y / length), here.wood, std::max(here.open, 0.15)), number(here.over), number(smooth(520, 20, here.far))};
    };
    std::vector<Corner> each, corners;
    each.reserve(points.size());
    for (size_t row = 0; row < rows.size(); row++) {
        for (size_t column = 0; column < columns.size(); column++) each.push_back(corner_at(column, row));
    }
    corners.reserve(4 * each.size());
    const auto add = [&](size_t column, size_t row) { corners.push_back(each[row * columns.size() + column]); };
    const auto is_land = [&](size_t column, size_t row) {
        const double x = (columns[column] + columns[column + 1]) / 2, y = (rows[row] + rows[row + 1]) / 2;
        if (away(x, y) <= 0 && (!forest_ || inside(x, y) >= kOver)) return false;
        // Behind the castle's wall there is its court.
        return !forest_ || y >= rooms_.front().top || x <= rooms_.front().left - 600 || x >= rooms_.front().right + 600;
    };
    constexpr size_t kPlot = 16;  // lines of each plot both ways
    plots_.clear();
    for (size_t top = 0; top + 1 < rows.size(); top += kPlot) {
        for (size_t left = 0; left + 1 < columns.size(); left += kPlot) {
            const size_t right = std::min(left + kPlot, columns.size() - 1), bottom = std::min(top + kPlot, rows.size() - 1), before = corners.size();
            for (size_t row = top; row < bottom; row++) {
                for (size_t column = left; column < right; column++) {
                    if (!is_land(column, row)) continue;
                    add(column, row);
                    add(column + 1, row);
                    add(column + 1, row + 1);
                    add(column, row + 1);
                }
            }
            if (corners.size() == before) continue;
            Plot& plot = plots_.emplace_back(Plot{static_cast<uint32_t>(before / 4), static_cast<uint32_t>((corners.size() - before) / 4),
                                                  {number(columns[left]), number(rows[top]), number(columns[right]), number(rows[bottom])}, at(left, top).z, at(left, top).z});
            for (size_t row = top; row <= bottom; row++) {
                for (size_t column = left; column <= right; column++) plot.low = std::min(plot.low, at(column, row).z), plot.high = std::max(plot.high, at(column, row).z);
            }
        }
    }
    // Below every room of the village there is earth, up to its rim. An eye inside of a hill that opens for it (Scene::put_cut) looks down into that, and not through the hill into
    // the sky.
    const auto index_of = [](const std::vector<double>& of, double line) { return static_cast<size_t>(std::lower_bound(of.begin(), of.end(), line) - of.begin()); };
    for (const Room& room : rooms_) {
        if (forest_) break;
        constexpr double kUnder = static_cast<double>(kLowerFloor) - 12, kSunk = 5;  // Its sides end below the grass, or they were a dark line behind it.
        const size_t before = corners.size(), left = index_of(columns, room.left), right = index_of(columns, room.right), top = index_of(rows, room.top), bottom = index_of(rows, room.bottom);
        double high = kUnder;
        const auto put = [&](double x, double y, double z, double across, double down) {
            corners.push_back({number(x), number(y), number(z), packed((128 + 127 * across) / 255, (128 + 127 * down) / 255, 1, 0.15), kInEarth, 0});
            high = std::max(high, z);
        };
        const auto side = [&](size_t column, size_t row, size_t next_column, size_t next_row, double across, double down) {
            const double x = columns[column], y = rows[row], next_x = columns[next_column], next_y = rows[next_row];
            if (away((x + next_x) / 2 - across, (y + next_y) / 2 - down) <= 0) return;  // The next room begins there.
            put(x, y, at(column, row).z - kSunk, across, down);
            put(next_x, next_y, at(next_column, next_row).z - kSunk, across, down);
            put(next_x, next_y, kUnder, across, down);
            put(x, y, kUnder, across, down);
        };
        put(room.left, room.top, kUnder, 0, 0), put(room.right, room.top, kUnder, 0, 0), put(room.right, room.bottom, kUnder, 0, 0), put(room.left, room.bottom, kUnder, 0, 0);
        for (size_t column = left; column < right; column++) side(column, top, column + 1, top, 0, 1), side(column, bottom, column + 1, bottom, 0, -1);
        for (size_t row = top; row < bottom; row++) side(left, row, left, row + 1, 1, 0), side(right, row, right, row + 1, -1, 0);
        plots_.push_back({static_cast<uint32_t>(before / 4), static_cast<uint32_t>((corners.size() - before) / 4), {number(room.left), number(room.top), number(room.right), number(room.bottom)}, kUnder, high});
    }
    land_ = graphics_.add_mesh(corners.data(), corners.size() / 4);
}

void Horizon::add_trees(const RoomModels& rooms) {
    std::vector<Corner> corners;
    corners.reserve(trees_.size() * 8);
    const auto add = [&](const Tree& tree) {
        // They stand a little in the earth, but of those beside a room one sees where each root ends. Cut off by the ground they would all end on one line.
        const double sunk = 0.5 + 2.5 * smooth(160, 420, tree.away);
        const double size = tree.size / (kGroveLook[tree.look].far ? kSmaller : 1), z = land_at(rooms, tree.x, tree.y, tree.away) - sunk;
        const Filled& part = filled_[tree.look];
        for (const auto& [across, up] : {std::pair(0.5 - part.beside, part.high), {0.5 + part.beside, part.high}, {0.5 + part.beside, part.low}, {0.5 - part.beside, part.low}}) {
            corners.push_back({number(tree.x), number(tree.y), number(z), packed(across, up, tree.tone, size / kLargest), number(tree.look), number(tree.kind + 0.98 * tree.own)});
        }
    };
    std::for_each(trees_.begin(), trees_.end(), add);
    std::for_each(trees_.rbegin(), trees_.rend(), add);  // and once more, the nearest first
    trees_mesh_ = graphics_.add_mesh(corners.data(), 2 * trees_.size());
}

void Horizon::build(const RoomModels& rooms) {
    std::vector<Room> now;
    double sum = 0;
    int count = 0;
    rooms.each([&](const RoomModel& room) {
        if (!rooms.is_open_to_sky(room.place)) return;
        now.push_back({room.left, room.top, room.right, room.bottom});
        for (double x = room.left + 12; x < room.right; x += 24) {
            const double z = room.relief.height_at(x, room.top - kRimWide / 2, false);
            sum += z;
            count++;
        }
    });
    if (now == rooms_ && forest_ == is_forest(rooms) && land_) return;
    for (int* const mesh : {&land_, &trees_mesh_}) {
        if (*mesh) graphics_.remove_block(*mesh);
        *mesh = 0;
    }
    rooms_ = std::move(now);
    forest_ = is_forest(rooms);
    level_ = forest_ ? 0 : sum / std::max(count, 1);
    if (rooms_.empty()) return;
    grow();
    add_land(rooms);
    add_trees(rooms);
}

// --- Drawing it ------------------------------------------------------------------------------------------------------

void Horizon::draw(const Frame& frame, const RoomModels& rooms) {
    while (make_next(rooms)) {}
    build(rooms);
    const Look look = look_of(frame.lighting, rooms);
    const Matrix view = graphics_.matrix(Graphics::kView), projection = graphics_.matrix(Graphics::kProjection);
    const uint32_t depth = graphics_.depth();
    const auto look_at_land = [&] {
        graphics_.set_matrix(Graphics::kWorld, {});
        graphics_.set_matrix(Graphics::kView, frame.camera.ground());
        graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
        graphics_.set_filter(true);
    };
    const auto look_at_all = [&] {
        graphics_.set_matrix(Graphics::kView, view);
        graphics_.set_matrix(Graphics::kProjection, projection);
    };
    // A wood is many trees deep, and there are clouds behind all of them. So what hides something comes first, and only then the colours from the back to the
    // front.
    if (land_) {
        look_at_land();
        draw_land(frame, look);
        draw_trees(frame, look, kInsides);
        look_at_all();
    }
    graphics_.set_depth(Graphics::kTested);
    draw_sky(frame);
    if (forest_) castle_.draw_around({frame.camera, frame.lighting.night(), static_cast<double>(frame.time), 0, 0, 1, frame.lighting.fireworks(), frame.lighting.burning().steady()});
    if (land_) {
        look_at_land();
        draw_trees(frame, look, kWhole);
        if (is_full(shaders_.quality())) draw_trees(frame, look, kOutlines);
    }
    graphics_.set_depth(depth);
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.set_filter(false);
    look_at_all();
}

void Horizon::draw_sky(const Frame& frame) {
    // Give each picture one row of the banks and one small part of the sky before the sun goes down.
    if (!forest_) {
        clouds_.prepare(graphics_);
        stars_.prepare(graphics_);
    }
    const TiltedCamera& camera = frame.camera;
    const TiltedCamera::Places rays = camera.places(1, 1);
    const double ahead[3] = {rays.at[0][1] + 0.5 * (rays.at[0][2] + rays.at[0][3]), rays.at[1][1] + 0.5 * (rays.at[1][2] + rays.at[1][3]), rays.at[2][1] + 0.5 * (rays.at[2][2] + rays.at[2][3])};
    const double right[3] = {0.5 * rays.at[0][2], 0.5 * rays.at[1][2], 0.5 * rays.at[2][2]};
    const double up[3] = {-0.5 * rays.at[0][3], -0.5 * rays.at[1][3], -0.5 * rays.at[2][3]};
    const double high = std::sqrt(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
    const Matrix projection = graphics_.matrix(Graphics::kProjection);
    Afloat::put(graphics_, Heights::kSky);
    graphics_.set_blending(false);
    graphics_.set_filter(true);
    graphics_.set_shader(sky_shaders_[is_full(shaders_.quality())]);
    put(graphics_, "Ahead", {number(ahead[0]), number(ahead[1]), number(ahead[2])});
    put(graphics_, "Aside", {number(right[0]), number(right[1]), number(right[2])});
    put(graphics_, "Above", {number(up[0]), number(up[1]), number(up[2])});
    const Lighting& lighting = frame.lighting;
    const Hour& hour = lighting.is_last_evening() ? hour_at(20.25, 0, true) : lighting.hour();
    const SkyWeather sky = sky_weather(hour, lighting.season(), forest_, frame.time);
    put(graphics_, "Low", sky.low);
    put(graphics_, "High", sky.high);
    put(graphics_, "Bright", sky.white);
    put(graphics_, "Dark", sky.shade);
    put(graphics_, "SunAt", {sky.sun.x, sky.sun.y, sky.sun.up, sky.sun.strength});
    put(graphics_, "MoonAt", {sky.moon.x, sky.moon.y, sky.moon.up, sky.moon.strength});
    put(graphics_, "Hour", {sky.day, sky.twilight, sky.evening, sky.stars});
    put(graphics_, "Weather", {sky.cover, sky.rain, sky.clearing, sky.snow});
    put(graphics_, "Drift", {sky.near_turn, sky.far_turn, sky.wisps, sky.storm});
    put(graphics_, "Wind", {Wind::kAcross, Wind::kDown, sky.towers, sky.veil});
    put(graphics_, "BanksAt", {sky.heaps, sky.age, sky.anvil, sky.clouds * clouds_.strength()});
    put(graphics_, "Layers", {sky.flakes, sky.feathers, sky.mist});
    const double pixel = 2 * high / std::max(static_cast<double>(frame.density.down) * camera.height(), 1.0);
    stars_.put_in_sky(graphics_, SkyStars::motion(hour, frame.time), number(pixel), frame.time, shaders_.pattern(ShaderSet::kNoise));
    put(graphics_, "Firelight", lighting.fireworks().light());
    put_texture(graphics_, "Banks", clouds_.texture() ? clouds_.texture() : shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    const Night& night = frame.lighting.night();
    const double aside = 0.34 * static_cast<double>(night.aside()), far = std::sqrt(aside * aside + 1 + 0.03);
    put(graphics_, "Strike", {number(aside / far), number(-1 / far), number(0.17 / far), forest_ ? night.glow() : 0});
    put(graphics_, "Flash", forest_ ? night.flash() : 0);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    put_picture(graphics_, graphics_.plain().texture, {0, 0, number(camera.width()), number(camera.height())});
    graphics_.set_matrix(Graphics::kProjection, projection);
}

void Horizon::draw_land(const Frame& frame, const Look& look) {
    const Mood& mood = frame.lighting.mood();
    const TiltedCamera::Way eye = frame.camera.eye();
    graphics_.set_depth(Graphics::kTested | Graphics::kHiding);
    graphics_.set_blending(false);
    graphics_.set_shader(land_shader_);
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
    put(graphics_, "SunFrom", frame.lighting.sun().from);
    put(graphics_, "Around", mood.ambient * mood.exposure);
    put(graphics_, "Main", mood.key * mood.exposure);
    put(graphics_, "Grass", look.grass);
    put(graphics_, "Meadow", look.meadow);
    put(graphics_, "Wood", look.wood);
    put(graphics_, "Near", look.near);
    float lamps[4 * Lamps::kMost], colours[4 * Lamps::kMost];
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = frame.lighting.lamps().at(i);
        const float place[4] = {lamp.x, lamp.y, lamp.z, 1 / lamp.reach}, colour[4] = {lamp.colour.red, lamp.colour.green, lamp.colour.blue, lamp.sum() > 0 ? 1.0f : 0.0f};
        std::copy_n(place, 4, lamps + 4 * i);
        std::copy_n(colour, 4, colours + 4 * i);
    }
    put(graphics_, "LampAt", lamps);
    put(graphics_, "LampColour", colours);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    // Only what is in the picture. Plots that follow each other go together.
    const Matrix to = frame.camera.to_picture();
    uint32_t first = 0, count = 0;
    const auto draw = [&] {
        if (count > 0) graphics_.draw_mesh(land_, first, count, graphics_.plain().texture);
    };
    for (const Plot& plot : plots_) {
        if (!TiltedCamera::sees(to, plot.place, plot.low, plot.high)) continue;
        if (first + count != plot.first) draw(), first = plot.first, count = 0;
        count += plot.count;
    }
    draw();
}

// Their insides hide what is behind them. In front of that they have soft edges. The lens wants to know how far away those are too, as far as they are more of
// the tree than of what is behind it.
void Horizon::draw_trees(const Frame& frame, const Look& look, Trees which) {
    if (trees_.empty()) return;
    const Mood& mood = frame.lighting.mood();
    const TiltedCamera::Way eye = frame.camera.eye();
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(tree_shader_);
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
    put(graphics_, "SunFrom", frame.lighting.sun().from);
    put(graphics_, "Around", mood.ambient * mood.exposure);
    put(graphics_, "Main", mood.key * mood.exposure);
    put(graphics_, "Cell", {number(static_cast<double>(page_wide_ / kInRow) / page_wide_), number(static_cast<double>(page_high_ / kRows) / page_high_), number(kCellWide), number(kCellHigh)});
    put(graphics_, "Wind", {frame.time, look.wind});
    float leaves[16];
    for (int i = 0; i < 16; i++) leaves[i] = look.leaves[i / 4][i % 4];
    put(graphics_, "Leaves", leaves);
    put(graphics_, "Mixed", look.others);
    const bool is_seen = which == kWhole;
    const uint32_t count = static_cast<uint32_t>(trees_.size());
    graphics_.set_depth(is_seen ? Graphics::kTested : Graphics::kTested | Graphics::kHiding);
    graphics_.set_colour_writes(is_seen, is_seen, is_seen, is_seen);
    put(graphics_, "Least", is_seen ? 0.004f : which == kInsides ? 0.92f : 0.5f);
    graphics_.draw_mesh(trees_mesh_, is_seen ? 0 : count, count, page_);
    graphics_.set_colour_writes(true, true, true, true);
}

}  // namespace beyond
