#include "view/heights.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "view/burning.h"
#include "view/chance.h"
#include "view/endless_castle.h"
#include "view/heights_shaders.h"
#include "view/shader_tools.h"
#include "view/shaders.h"
#include "view/valley.h"

namespace beyond {

namespace {

namespace parts = far_parts;
using Castle = EndlessCastle;

constexpr double kAll = 1e6;
constexpr double kLeast = 0.004;  // of clouds. Less is not seen, but costs as much as all of them
constexpr double kOpens = Castle::kY + Castle::kFourth * Castle::kSize;  // the row of the room over which fireworks open

float number(double value) { return static_cast<float>(value); }

}  // namespace

// --- Making it -------------------------------------------------------------------------------------------------------

void Heights::open(Quality quality, double unit) {
    constexpr double kFine = 2.2;
    const bool is_fine = unit > kFine;
    if (is_fine != is_fine_) close();
    quality_ = quality;
    is_fine_ = is_fine;
}

void Heights::close() {
    for (const int texture : {page_, clouds_}) {
        if (texture) graphics_.remove_texture(texture);
    }
    if (mesh_) graphics_.remove_block(mesh_);
    page_ = clouds_ = mesh_ = stage_ = 0;
}

bool Heights::prepare() {
    if (page_ && graphics_.is_blank(page_)) close();  // lost with the context
    switch (stage_) {
        case 0: add_shaders(); break;
        case 1: make_page(); break;
        case 2: paint_clouds(); break;
        case 3: {
            FarBuilder builder;
            Castle::build(builder);
            const FarBuilder::Model model = builder.finish();
            pieces_ = model.pieces;
            mesh_ = graphics_.add_mesh(model.corners.data(), model.corners.size() / 4);
            break;
        }
        default: return false;
    }
    stage_++;
    return true;
}

std::vector<int> Heights::shaders(Quality quality) {
    add_shaders();
    const bool is_lit = quality != Quality::kSmallest;
    return {castle_, painter_, storm_[is_lit], bank_[is_lit]};
}

void Heights::add_shaders() {
    if (castle_ >= 0) return;
    // Graphics only keeps views of the texts.
    static const std::string kPlain = std::string(kPrecision) + kPlainVertex, kSmaller = std::string("#define SMALL\n") + kPrecision;
    static const std::string kVertex = std::string(kPrecision) + kHeightsVertex, kFragment = std::string(kPrecision) + kHeightsFragment;
    static const std::string kStorms[2] = {kSmaller + kStormFragment, std::string(kPrecision) + kStormFragment};
    static const std::string kBanks[2] = {kSmaller + kBankFragment, std::string(kPrecision) + kBankFragment};
    static const std::string kClouds = std::string(kPrecision) + kCloudsFragment;
    castle_ = graphics_.add_shader("far castle", kVertex.c_str(), kFragment.c_str());
    painter_ = graphics_.add_shader("picture of the clouds", kPlain.c_str(), kClouds.c_str());
    for (int i = 0; i < 2; i++) {
        storm_[i] = graphics_.add_shader(i ? "storm" : "storm, small", kPlain.c_str(), kStorms[i].c_str());
        bank_[i] = graphics_.add_shader(i ? "bank of clouds" : "bank of clouds, small", kPlain.c_str(), kBanks[i].c_str());
    }
}

// A copy of the picture on a canvas of its own. Smaller copies of that keep everything still that is far away.
void Heights::make_page() {
    const Drawing::Sprite* const sprite = drawing_.find_sprite(sprite_);
    if (!sprite || sprite->pictures.empty()) return;
    const Drawing::Picture& picture = Drawing::picture_of(*sprite, 0);
    const int fine = is_fine_ ? parts::kFine : 1, width = parts::kWidth * fine, height = parts::kHeight * fine;
    const Graphics::Settings before = graphics_.settings();
    page_ = graphics_.add_surface(width, height);
    graphics_.set_target(page_);
    graphics_.set_blending(false);
    graphics_.set_filter(true);
    graphics_.set_shader(-1);
    put_part(graphics_, picture.texture, {0, 0, number(width), number(height)}, {picture.u1, picture.v1, picture.u2, picture.v2});
    graphics_.reset_target();
    graphics_.set_settings(before);
    graphics_.add_smaller(page_);
}

void Heights::paint_clouds() {
    constexpr int kSize = 512;
    if (quality_ == Quality::kSmallest) return;
    const Graphics::Settings before = graphics_.settings();
    clouds_ = graphics_.add_surface(kSize, kSize);
    graphics_.set_target(clouds_);
    graphics_.set_blending(false);
    graphics_.set_shader(painter_);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    put_picture(graphics_, graphics_.plain().texture, {0, 0, kSize, kSize});
    graphics_.set_shader(-1);
    graphics_.reset_target();
    graphics_.set_settings(before);
    graphics_.add_smaller(clouds_);
}

// --- Drawing it ------------------------------------------------------------------------------------------------------

Colour Heights::air(const Night& night, const Fireworks& fireworks) {
    return Colour{0.140f, 0.203f, 0.298f} + Colour{0.20f, 0.23f, 0.27f} * night.flash() + Colour{0.03f, 0.04f, 0.05f} * night.glow() + fireworks.light() * Fireworks::kInAir;
}

void Heights::draw(const View& view) {
    if (view.land <= 0) return;
    flat_[0] = graphics_.matrix(Graphics::kView);
    flat_[1] = graphics_.matrix(Graphics::kProjection);
    air_ = air(view.night, view.fireworks);
    row_ = number(Valley::row_behind(view.camera));
    const bool is_lit = quality_ != Quality::kSmallest;
    draw_storm(view);

    // Clouds hang in the highest towers, and mist lies at the feet of all.
    struct Layer {
        double north, south;
        double foot;       // so high reaches the mist before it,
        double much;       // and so much there is of it
        double low, high;  // where the clouds are,
        double there;      // and how many
        float clear;       // how light its stones are
    };
    constexpr Layer kLayers[] = {
        {-kAll, Castle::kFifth, 800, 0.62, 640, 1500, 0.80, 0.9f},
        {Castle::kFifth, Castle::kFourth, 560, 0.58, 620, 1180, 0.50, 0.9f},
        {Castle::kFourth, Castle::kThird, 430, 0.50, 600, 980, 0.26, 1.0f},
        {Castle::kThird, Castle::kSecond, 330, 0.34, 0, 0, 0, 1.15f},
        {Castle::kSecond, 60, 120, 0.40, 0, 0, 0, 1.55f},
    };
    for (const Layer& layer : kLayers) {
        begin_castle(view, layer.clear);
        draw_castle(layer.north, layer.south);
        const double row = std::min(layer.south, 0.0);
        // In the smallest quality there is only the mist right behind the wall, before which that is a shape.
        if (is_lit || row >= 0) draw_bank(view, row, -120, layer.foot, layer.much, air_ * 1.10f, 0.75, 0.05);
        if (is_lit && layer.there > 0) draw_bank(view, row, layer.low, layer.high, layer.there + (0.9 - layer.there) * view.clouds, air_ * 1.05f, 0.5, 0.5);
        else if (is_lit && view.clouds > 0) draw_bank(view, row, 520, 860, 0.8 * view.clouds, air_ * 1.05f, 0.5, 0.5);
        // The nearer towers stand black before them.
        if (layer.south == Castle::kFourth) draw_fireworks(view);
    }
    // Of the mist between those, too, some shines.
    for (const Fireworks::Burst& burst : view.fireworks.bursts()) {
        if (is_lit) draw_glow(view, burst, 0.6);
    }
    draw_veil(view);
    graphics_.set_shader(-1);
}

void Heights::draw_around(const View& view) {
    flat_[0] = graphics_.matrix(Graphics::kView);
    flat_[1] = graphics_.matrix(Graphics::kProjection);
    air_ = air(view.night, view.fireworks);
    row_ = 0.2f;
    struct Layer {
        double north, south;
        float clear;
    };
    graphics_.set_blending(true);  // Some of the last towers get lost on their way up.
    constexpr Layer kLayers[] = {{-kAll, Castle::kFifth, 0.9f}, {Castle::kFifth, Castle::kFourth, 0.9f}, {Castle::kFourth, Castle::kThird, 1.0f}, {Castle::kThird, Castle::kSecond, 1.15f}, {Castle::kSecond, 60, 1.55f}};
    for (const Layer& layer : kLayers) {
        begin_castle(view, layer.clear);
        // Whatever is there already lies before it.
        Matrix projection = graphics_.matrix(Graphics::kProjection);
        for (int i = 0; i < 16; i += 4) projection.at[i + 2] = number(2 * TiltedCamera::depth_at(kSky) - 1) * projection.at[i + 3];
        graphics_.set_matrix(Graphics::kProjection, projection);
        draw_castle(layer.north, layer.south);
    }
    graphics_.set_shader(-1);
}

void Heights::draw_storm(const View& view) {
    const TiltedCamera& camera = view.camera;
    const float flash = view.night.flash(), glow = view.night.glow();
    const bool is_lit = quality_ != Quality::kSmallest;
    const auto own = [&](int which) { return chance(view.night.strokes(), which, 471); };
    const double pace = std::fmod(view.time, 100000);
    graphics_.set_blending(false);
    graphics_.set_filter(true);
    graphics_.set_shader(storm_[is_lit]);
    const float across = number(camera.width() / 2 / camera.focal()), down = number(camera.height() / 2 / camera.focal() / camera.upright());
    put(graphics_, "Ray", {across, down, number(camera.sine()), number(camera.cosine())});
    const Colour burst = view.fireworks.light() * (is_lit ? Fireworks::kInAir : 0.5f * Fireworks::kInAir);
    const Colour low = Colour{0.190f, 0.268f, 0.385f} + Colour{0.26f, 0.29f, 0.32f} * flash + burst, high = Colour{0.050f, 0.075f, 0.125f} + Colour{0.08f, 0.10f, 0.15f} * flash + burst * 0.5f;
    put(graphics_, "Low", {low.red, low.green, low.blue, -0.16f});
    put(graphics_, "High", {high.red, high.green, high.blue, 0.20f});
    const Colour cloud = Colour{0.082f, 0.118f, 0.182f} + Colour{0.16f, 0.20f, 0.27f} * flash + burst * 0.7f;
    put(graphics_, "Cloud", {cloud.red, cloud.green, cloud.blue, 0.85f});
    put(graphics_, "Strike", {0.34f * view.night.aside(), number(0.02 + 0.08 * own(2)), glow, 4.2f});
    const float brighter = shaders_.are_bright() ? 1 + 0.7f * glow : 1;  // where it is brighter than white with HDR
    put(graphics_, "Glow", Colour{0.42f, 0.52f, 0.68f} * brighter);
    put(graphics_, "Drift", {number(std::fmod(pace * 0.00011, 64)), number(std::fmod(pace * 0.00002, 64))});
    if (is_lit) put_texture(graphics_, "Clouds", clouds_, Graphics::kFiltered | Graphics::kRepeated);
    put(graphics_, "Mark", row_);
    put_sky(view, {0, 0, number(camera.width()), number(camera.height() * view.land)});
    graphics_.set_blending(true);
}

// The shader has the axis of the lens in the middle.
void Heights::put_sky(const View& view, const Rectangle& to) {
    const TiltedCamera& camera = view.camera;
    const TiltedCamera::Point lens = camera.lens();
    const auto across = [&](float x) { return number((static_cast<double>(x) - lens.x) / camera.width() + 0.5); };
    const auto down = [&](float y) { return number((static_cast<double>(y) - lens.y) / camera.height() + 0.5); };
    put_part(graphics_, graphics_.plain().texture, to, {across(to.left), down(to.top), across(to.right), down(to.bottom)});
}

void Heights::begin_castle(const View& view, float clear) {
    const float flash = view.night.flash(), size = number(Castle::kSize);
    graphics_.set_matrix(Graphics::kWorld, {{size, 0, 0, 0, 0, size, 0, 0, 0, 0, size, 0, number(Castle::kX), number(Castle::kY), number(Castle::kZ), 1}});
    graphics_.set_matrix(Graphics::kView, view.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, view.camera.projection());
    graphics_.set_filter(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(castle_);
    // So much of a layer is air: a third of the first, half of the second, nearly all of the last. Lightning stands behind all of them, so they are
    // shapes before the clouds that it lights.
    put(graphics_, "Air", {0.30f, 1.0f / 2300, 0.34f, 1.0f / 130});
    put(graphics_, "Moon", Colour{0.170f, 0.220f, 0.290f} * clear + Colour{0.15f, 0.18f, 0.23f} * flash);
    put(graphics_, "Around", Colour{0.074f, 0.107f, 0.158f} * clear + Colour{0.09f, 0.11f, 0.145f} * flash);
    put(graphics_, "Haze", air_);
    const TiltedCamera::Way eye = view.camera.eye();
    put(graphics_, "EyeAt", {number((eye.x - Castle::kX) / size), number((eye.y - Castle::kY) / size), number((eye.z - Castle::kZ) / size)});
    const float time = number(std::fmod(view.time, 100000));
    put(graphics_, "Moves", {time, shaders_.are_bright() ? 2.0f : 1.0f});  // small lights, half lost in the air
    float fires[16];
    for (int i = 0; i < 16; i++) fires[i] = view.steady ? 1 : Burning::course(Burning::kCandle, 8600 + 2 * i, time).light;
    put(graphics_, "Fires", fires);
    // Some of the last towers end above every wide picture, and a high one would show them as needles.
    constexpr float kLost = 1700, kGone = 2600;
    put(graphics_, "Ends", {kLost, view.aspect < 1.3 ? 1 / (kGone - kLost) : 0.0f});
    const auto reach = [&](size_t side) { return number(1 / std::max(view.name[side], 1e-6)); };
    put(graphics_, "Name", {number(view.name[0]), number(view.name[1]), reach(2), reach(3)});
}

void Heights::draw_castle(double north, double south) {
    const auto at = [&](double y) { return std::lower_bound(pieces_.begin(), pieces_.end(), y, [](const FarBuilder::Piece& piece, double row) { return piece.south < row; }); };
    const auto first = at(north), last = at(south);
    if (first != last) {
        const FarBuilder::Piece& end = *(last - 1);
        graphics_.set_alpha_mark(row_);
        graphics_.draw_mesh(mesh_, first->first, end.first + end.count - first->first, page_);
    }
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_matrix(Graphics::kView, flat_[0]);
    graphics_.set_matrix(Graphics::kProjection, flat_[1]);
}

void Heights::draw_bank(const View& view, double y, double low, double high, double much, const Colour& colour, double above, double below) {
    const TiltedCamera& camera = view.camera;
    const double row = Castle::kY + y * Castle::kSize, middle = camera.x + camera.width() / 2;
    // Whoever is close to it sees no edges any more.
    constexpr double kNearest = 110, kNear = 260, kMargin = 60, kDeepest = -2400;
    constexpr double kWallY = 584, kWallTop = 60;  // of the wall before the castle (kept_floor.h)
    const TiltedCamera::Way eye = camera.eye();
    much *= std::clamp((eye.y - row - kNearest) / kNear, 0.0, 1.0);
    if (much < kLeast) return;
    if (low < 0) {
        // The lower end of what lies on the ground is so deep that nobody sees it over the wall. The rest of it stays as it is.
        const double seen = eye.z + (kWallTop - eye.z) * (eye.y - row) / std::max(eye.y - kWallY, 1.0);
        const double deep = std::clamp((seen - Castle::kZ) / Castle::kSize - kMargin, kDeepest, low);
        above *= (high - low) / (high - deep);
        low = deep;
    }
    const TiltedCamera::Point top = camera.project(middle, row, Castle::kZ + high * Castle::kSize), bottom = camera.project(middle, row, Castle::kZ + low * Castle::kSize);
    if (bottom.y < 0 || top.y > camera.height()) return;
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(bank_[quality_ != Quality::kSmallest]);
    put(graphics_, "Shine", {colour.red, colour.green, colour.blue, number(much)});
    // Its rags have a size in the room, wider than high, and the wind drives them on.
    constexpr double kWide = 620, kFlat = 1.7;
    const double wide = kWide * top.size, from = (camera.x - Castle::kX) / kWide + (0.5 - camera.width() / 2 / wide) + camera.width() / 2 / kWide;
    const double time = std::fmod(view.time, 100000), row_of_its_own = std::fmod(std::fabs(y) * 0.0171, 8);
    put(graphics_, "Drift", {number(from + std::fmod(time * 0.00050 + y * 0.0137, 64)), number(row_of_its_own), number(camera.width() / wide),
                             number((bottom.y - top.y) / wide * kFlat)});
    put(graphics_, "Edges", {number(above), number(below)});
    put_texture(graphics_, "Clouds", clouds_, Graphics::kFiltered | Graphics::kRepeated);
    graphics_.set_alpha_mark(row_);
    put_picture(graphics_, graphics_.plain().texture, {0, number(top.y), number(camera.width()), number(bottom.y)});
}

// --- Fireworks -------------------------------------------------------------------------------------------------------

// To the left and right of the title's name, as the camera shows them when it rests (NovaTitle.gml). They stay there while it moves. On an upright
// screen the name stands high over the castle, with free sky between them.
Heights::Opened Heights::place_of(const View& view, const Fireworks::Burst& burst) {
    constexpr double kEyeX = 908, kEyeY = 2212, kAway = 792, kWide = 676, kHigh = 507, kRadius = 200;
    constexpr double kNameHigh = 0.66, kNameHigher = 0.72, kNameWide = 0.90;  // The name is so wide, in heights of the picture, or at most so much of its width
    const double high = kNameHigh + (kNameHigher - kNameHigh) * std::clamp((1 / view.aspect - 0.75) / 0.375, 0.0, 1.0);
    const double upright = std::clamp((1.1 - view.aspect) / 0.4, 0.0, 1.0), seen = std::max(kWide, kHigh * view.aspect) / 2 * (kEyeY - kOpens) / kAway;
    const double name = seen * std::min(high / view.aspect, kNameWide) * (1 - 0.8 * upright);
    const double least = name + 0.30 * kRadius, most = std::max(seen - 0.55 * kRadius, least), aside = std::fabs(burst.aside);
    Opened opened;
    opened.x = kEyeX + std::copysign(least + (most - least) * aside, burst.aside);
    opened.z = 150 + 180 * burst.high + 200 * upright;
    opened.radius = kRadius * burst.size;
    opened.at = view.camera.project(opened.x, kOpens, opened.z);
    return opened;
}

void Heights::draw_fireworks(const View& view) {
    const std::vector<Fireworks::Burst>& bursts = view.fireworks.bursts();
    if (bursts.empty()) return;
    const bool is_lit = quality_ != Quality::kSmallest;
    if (is_lit) {
        for (const Fireworks::Burst& burst : bursts) draw_glow(view, burst, 2.2);
    }
    const Area port = graphics_.port();
    sparks_.begin();
    for (const Fireworks::Burst& burst : bursts) {
        const Opened opened = place_of(view, burst);
        FireworksDrawing::View shown;
        shown.x = number(opened.at.x);
        shown.y = number(opened.at.y);
        shown.radius = number(opened.radius * opened.at.size);
        shown.pixel = number(view.camera.width() / std::max(port.width, 1));
        shown.halo = is_lit ? 0.12f : 0.42f;
        shown.is_plain = !is_lit;
        sparks_.draw(burst, shown);
    }
    sparks_.end();
}

// The clouds and the mist around it, as they shine around lightning
void Heights::draw_glow(const View& view, const Fireworks::Burst& burst, double strength) {
    constexpr double kFalls = 1.2, kFar = 4.6 / kFalls;  // in radii of the burst: so far it is drawn, and so fast it gets darker
    const double much = strength * Fireworks::glow(burst);
    if (much < kLeast) return;
    const Opened opened = place_of(view, burst);
    const TiltedCamera::Way eye = view.camera.eye();
    const double away = std::max(eye.y - kOpens, 1.0), radius = opened.radius / away;
    const float wide = number(view.camera.width()), high = number(view.camera.height()), half = number(kFar * opened.radius * opened.at.size);
    const Rectangle to{std::max(number(opened.at.x) - half, 0.0f), std::max(number(opened.at.y) - half, 0.0f), std::min(number(opened.at.x) + half, wide),
                       std::min(number(opened.at.y) + half, high * number(view.land))};
    if (to.right <= to.left || to.bottom <= to.top) return;
    graphics_.set_shader(storm_[quality_ != Quality::kSmallest]);
    graphics_.set_blend_factors(2, 2, 1, 2);
    put(graphics_, "Low", {0, 0, 0, -0.16f});
    put(graphics_, "High", {0, 0, 0, 0.20f});
    put(graphics_, "Cloud", {0, 0, 0, 0});
    put(graphics_, "Strike", {number((opened.x - eye.x) / away), number((opened.z - eye.z) / away), number(much), number(kFalls / radius)});
    put(graphics_, "Glow", burst.colour() * 0.5f);
    put_sky(view, to);
    graphics_.set_shader(-1);
}

// In the clouds
void Heights::draw_veil(const View& view) {
    if (view.veil < kLeast) return;
    const TiltedCamera& camera = view.camera;
    const float wide = number(camera.width()), high = number(camera.height());
    const bool is_lit = quality_ != Quality::kSmallest;
    graphics_.set_shader(bank_[is_lit]);
    if (is_lit) put_texture(graphics_, "Clouds", clouds_, Graphics::kFiltered | Graphics::kRepeated);
    graphics_.set_alpha_mark(row_);
    const double time = std::fmod(view.time, 100000), z = camera.eye().z;
    put(graphics_, "Edges", {0.12f, 0.12f});
    for (const double near : {1.0, 0.45}) {
        const double large = 1500 * near;
        put(graphics_, "Shine", {air_.red * 1.1f, air_.green * 1.1f, air_.blue * 1.1f, number(view.veil)});
        put(graphics_, "Drift", {number(time * 0.0012 / near), number(std::fmod(64 - z / large * 1.6 + near * 3.7, 64)), number(wide / large), number(2.6 * high / large)});
        // It begins far above and ends far below the picture, where it is thin.
        put_picture(graphics_, graphics_.plain().texture, {0, -high * 0.4f, wide, high * 1.4f});
    }
}

}  // namespace beyond
