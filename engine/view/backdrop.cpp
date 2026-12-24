#include "view/backdrop.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "view/chance.h"
#include "view/place_parts.h"
#include "view/shader_tools.h"
#include "view/shaders.h"
#include "view/sky_shaders.h"
#include "view/stage.h"

namespace beyond {

namespace {

namespace parts = place_parts;

constexpr double kMoonFar = 5200, kMoonAcross = -157, kMoonDown = -121;  // from the middle of the picture, seen from the camera's home
constexpr double kWoodsFar = 1500, kMountainsFar = 2600;
constexpr double kFine = parts::kSkyFine;  // pixels of the pictures for one of the game

}  // namespace

void Backdrop::open(Quality quality, int sprite, double unit) {
    close();
    is_lit_ = quality != Quality::kSmallest;
    sprite_ = sprite;
    unit_ = unit;
    const Drawing::Sprite* const pictures = drawing_.find_sprite(sprite);
    if (unit < kFine * 0.75 && pictures && !pictures->pictures.empty()) {
        const Drawing::Picture& picture = Drawing::picture_of(*pictures, 0);
        const int width = graphics_.width(picture.texture) / 2, height = graphics_.height(picture.texture) / 2;
        const Graphics::Settings before = graphics_.settings();
        coarse_ = graphics_.add_surface(width, height);
        graphics_.set_target(coarse_);
        graphics_.set_blending(false);
        graphics_.set_filter(true);
        graphics_.set_shader(-1);
        put_picture(graphics_, picture.texture, {0, 0, static_cast<float>(width), static_cast<float>(height)});
        graphics_.reset_target();
        graphics_.set_settings(before);
    }
}

void Backdrop::close() {
    if (coarse_) graphics_.remove_texture(coarse_);
    coarse_ = 0;
}

std::vector<int> Backdrop::shaders(Quality quality) {
    if (distant_ < 0) add_shaders();
    const bool is_lit = quality != Quality::kSmallest;
    return {night_[is_lit], mist_[is_lit], distant_, breaking_};
}

void Backdrop::add_shaders() {
    // Graphics only keeps views of the texts.
    static const std::string kVertex = std::string(kPrecision) + kPlainVertex, kSmaller = std::string("#define SMALL\n") + kPrecision;
    static const std::string kNights[2] = {kSmaller + kNightFragment, std::string(kPrecision) + kNightFragment};
    static const std::string kMists[2] = {kSmaller + kMistFragment, std::string(kPrecision) + kMistFragment};
    static const std::string kDistant = std::string(kPrecision) + kDistantFragment, kBreaking = "#define BREAK\n" + kDistant;
    for (int i = 0; i < 2; i++) {
        night_[i] = graphics_.add_shader(i ? "night" : "night, small", kVertex.c_str(), kNights[i].c_str());
        mist_[i] = graphics_.add_shader(i ? "far mist" : "far mist, small", kVertex.c_str(), kMists[i].c_str());
    }
    distant_ = graphics_.add_shader("distant", kVertex.c_str(), kDistant.c_str());
    breaking_ = graphics_.add_shader("breaking clouds", kVertex.c_str(), kBreaking.c_str());
}

TiltedCamera::Point Backdrop::find(const TiltedCamera& camera, const TiltedCamera& home, double distance, double across, double down) {
    // The ray through that point of the picture, from the eye on
    const TiltedCamera::Way eye = home.eye();
    const double sine = home.sine(), cosine = home.cosine(), right = across / home.focal(), below = down / home.focal();
    // Forward is to the north and down, and what is below the middle of the picture lies further south and down.
    const double x = eye.x + distance * right, y = eye.y + distance * (-sine + below * cosine), z = eye.z + distance * (-cosine - below * sine);
    return camera.project(x, y, z);
}

void Backdrop::draw(const TiltedCamera& camera, const TiltedCamera& home, const Weather& weather) {
    camera_ = &camera;
    home_ = &home;
    time_ = weather.time;
    moon_ = kMoonAcross + weather.moon;
    const float flash = static_cast<float>(weather.flash), open = static_cast<float>(weather.open);
    haze_ = mix(mix(Colour{0.055f, 0.085f, 0.140f}, Colour{0.105f, 0.165f, 0.285f}, open), Colour{0.42f, 0.52f, 0.68f}, flash * 0.6f);
    draw_night(weather);

    // The light of the moon on everything there, and that of lightning
    const Colour light = Colour{0.41f, 0.53f, 0.72f} * (0.16f + 0.84f * open) + Colour{0.9f, 1.0f, 1.2f} * (flash * 0.6f);
    const Colour cloud = Colour{0.076f, 0.120f, 0.215f} * (0.72f + 0.28f * open) + Colour{0.20f, 0.25f, 0.34f} * flash;
    const double half = parts::kMoon.width / 2.0;
    draw_layer({parts::kMoon, kMoonFar, kMoonDown + half, moon_ - half, 0.32f, {1.34f, 1.29f, 1.13f}, {}, 0.45 * (1 - weather.open), std::min(weather.open * 3, 1.0), true});
    draw_layer({parts::kCloudsFar, 3400, -72, 20 - time_ * 0.012, 0.22f, cloud * 1.05f, light * 0.75f, 0.10, 0.90});
    draw_layer({parts::kCloudsNear, 3000, -22, 60 - time_ * 0.030, 0.23f, cloud, light, 0, 1});
    // A storm hangs over everything, until it breaks up and the wind drives it away.
    if (weather.open < 1) {
        const double gone = weather.open * weather.open;
        draw_layer({parts::kCover, 2800, -78 - 14 * gone, 130 - time_ * 0.055 - 46 * gone, 0.22f, cloud * 0.92f, light, 0, 1, false, weather.open});
        draw_layer({parts::kCover, 2700, -40 - 20 * gone, -90 - time_ * 0.085 - 90 * gone, 0.22f, cloud * 0.78f, light * 0.8f, 0, 1, false, weather.open});
    }
    const Colour rock = Colour{0.085f, 0.135f, 0.240f} * (0.72f + 0.28f * open) + Colour{0.10f, 0.13f, 0.18f} * flash;
    draw_layer({parts::kMountains, kMountainsFar, 4, 30, 0.25f, rock, light * 0.62f, 0.22});
    draw_mist(1900, -58, 14, 0.62f, haze_ * 1.25f);
    draw_bolt(weather);
    draw_layer({parts::kWoods, kWoodsFar, 4, 0, 0.28f, rock * 0.80f, light * 0.42f, 0.06});
    draw_mist(1300, -40, 24, 0.70f, haze_ * 1.35f);
    graphics_.set_shader(-1);
}

// Brighter towards the horizon and around the moon.
void Backdrop::draw_night(const Weather& weather) {
    const float flash = static_cast<float>(weather.flash), open = static_cast<float>(weather.open);
    const double wide = camera_->width(), high = camera_->height();
    const TiltedCamera::Point moon = find(*camera_, *home_, kMoonFar, moon_, kMoonDown), horizon = find(*camera_, *home_, 1e5, 0, -20), middle = find(*camera_, *home_, 1e5, 0, 0);
    graphics_.set_blending(false);
    graphics_.set_filter(true);
    graphics_.set_shader(night_[is_lit_]);
    put(graphics_, "Moon", {static_cast<float>(moon.x / wide), static_cast<float>(moon.y / high), 3.2f, 0.05f + 0.60f * open});
    const Colour above = mix(Colour{0.012f, 0.022f, 0.050f}, Colour{0.022f, 0.046f, 0.125f}, open) + Colour{0.20f, 0.28f, 0.42f} * flash;
    const Colour below = mix(Colour{0.055f, 0.090f, 0.150f}, Colour{0.105f, 0.190f, 0.350f}, open) + Colour{0.42f, 0.55f, 0.75f} * flash;
    put(graphics_, "High", {above.red, above.green, above.blue, static_cast<float>(std::clamp(horizon.y / high, 0.05, 4.0))});
    put(graphics_, "Low", {below.red, below.green, below.blue, static_cast<float>(wide / high)});
    put(graphics_, "Glow", Colour{0.42f, 0.58f, 0.80f});
    put(graphics_, "Stars", {static_cast<float>(wide), static_cast<float>(high), static_cast<float>(std::fmod(time_, 100000)), open});
    put(graphics_, "Shift", {static_cast<float>(middle.x - wide / 2), static_cast<float>(middle.y - high / 2), static_cast<float>(std::max(0.42, 1.0 / unit_))});
    if (is_lit_) put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    graphics_.set_alpha_mark(0);
    put_picture(graphics_, graphics_.plain().texture, {0, 0, static_cast<float>(wide), static_cast<float>(high)});
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
}

// Thick below, with holes that move on. The rows are those seen from the camera's home.
void Backdrop::draw_mist(double distance, double top, double bottom, float much, const Colour& colour) {
    const TiltedCamera::Point from = find(*camera_, *home_, distance, 0, top), to = find(*camera_, *home_, distance, 0, bottom);
    graphics_.set_shader(mist_[is_lit_]);
    put(graphics_, "Shine", {colour.red, colour.green, colour.blue, much});
    put(graphics_, "Drift", {static_cast<float>(-from.x / 260 + std::fmod(time_ * 0.0009, 64)), static_cast<float>(distance * 0.01), static_cast<float>(camera_->width() / 260), static_cast<float>(time_ * 0.0004)});
    if (is_lit_) put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    graphics_.set_alpha_mark(0.22f);
    put_picture(graphics_, graphics_.plain().texture, {0, static_cast<float>(from.y), static_cast<float>(camera_->width()), static_cast<float>(to.y)});
}

// Lightning: a jagged way down out of the clouds, with branches that end in the air, and the air glows around it.
void Backdrop::draw_bolt(const Weather& weather) {
    if (weather.bolt <= 0) return;
    constexpr double kFar = 2000, kTop = -146, kBottom = -20;
    constexpr int kBends = 32;
    const auto own = [&](int i, int which) { return chance(weather.strike, i, which); };
    const float bright = static_cast<float>(std::min(weather.bolt, 1.0));
    graphics_.set_shader(-1);
    graphics_.set_blend_factors(2, 4, 1, 2);
    const Graphics::Plain plain = graphics_.plain();
    struct Lit { double x, row; float much; };
    const auto add = [&](const Lit (&corners)[4]) {
        Vertex* const vertices = graphics_.quads(1, plain.texture);
        for (int i = 0; i < 4; i++) {
            const TiltedCamera::Point at = find(*camera_, *home_, kFar, corners[i].x, corners[i].row);
            const auto byte = [&](float part) { return static_cast<uint32_t>(std::lround(std::clamp(part * corners[i].much * bright, 0.0f, 1.0f) * 255)); };
            vertices[i] = {static_cast<float>(at.x), static_cast<float>(at.y), byte(0.66f) | byte(0.80f) << 8 | byte(1.0f) << 16 | 0xff000000u, plain.u, plain.v};
        }
    };
    // From one place to the next, with half its width and how bright it is at both. Its sides are soft.
    struct Bend { double x, row, half; float much; };
    const auto line = [&](const Bend& from, const Bend& to) {
        const double soft = std::max(0.5, 0.8 / unit_);
        add({{from.x - from.half, from.row, from.much}, {from.x + from.half, from.row, from.much}, {to.x + to.half, to.row, to.much}, {to.x - to.half, to.row, to.much}});
        for (const double side : {-1.0, 1.0}) {
            add({{from.x + side * from.half, from.row, from.much}, {from.x + side * (from.half + soft), from.row, 0}, {to.x + side * (to.half + soft), to.row, 0}, {to.x + side * to.half, to.row, to.much}});
        }
    };

    // Between both of its ends every bend moves aside, less and less as they get closer to each other.
    double bends[kBends + 1];
    bends[0] = weather.bolt_at + 18 * (own(0, 301) - 0.2);
    bends[kBends] = weather.bolt_at + 22 * (own(1, 301) - 0.8);
    for (int step = kBends; step > 1; step /= 2) {
        for (int i = step / 2; i < kBends; i += step) bends[i] = (bends[i - step / 2] + bends[i + step / 2]) / 2 + (own(i, 302) - 0.5) * 2.1 * std::pow(step / 2.0, 0.92);
    }
    const auto row_of = [&](int bend) { return kTop + (kBottom - kTop) * bend / kBends; };

    // The cloud it comes out of, and the air beside it
    const double x = bends[0];
    constexpr int kSides = 24;
    for (int i = 0; i < kSides; i++) {
        const auto rim = [&](int side) {
            const double turn = side * 6.283185307 / kSides;
            return Lit{x + 74 * std::cos(turn), kTop + 6 + 38 * std::sin(turn), 0};
        };
        const Lit middle{x, kTop + 6, 0.50f};
        add({middle, rim(i), rim(i + 1), middle});
    }
    for (int i = 0; i < kBends; i++) {
        const double top = row_of(i), bottom = row_of(i + 1);
        const auto glow = [&](double wide, float much) {
            const float first = i ? much : 0, second = i + 1 < kBends ? much : 0;
            for (const double aside : {-wide, wide}) add({{bends[i], top, first}, {bends[i] + aside, top, 0}, {bends[i + 1] + aside, bottom, 0}, {bends[i + 1], bottom, second}});
        };
        glow(26, 0.26f);
        glow(5, 0.55f);
    }
    const auto half_of = [&](int bend) { return 1.15 - 0.75 * bend / kBends; };
    for (int i = 0; i < kBends; i++) line({bends[i], row_of(i), half_of(i), 1.6f}, {bends[i + 1], row_of(i + 1), half_of(i + 1), 1.6f});
    for (int i = 2; i < kBends - 5; i++) {
        if (own(i, 303) > 0.24) continue;
        // On along the way it had, and further aside
        const double aside = own(i, 304) < 0.5 ? -1 : 1;
        const int bits = 4 + static_cast<int>(7 * own(i, 305));
        const auto left = [&](int bit) { return 1 - static_cast<double>(bit) / bits; };
        Bend at{bends[i], row_of(i), 0.45, 1.0f};
        for (int k = 1; k <= bits; k++) {
            const Bend next{at.x + aside * (0.4 + 5.0 * own(i * 16 + k, 306)), at.row + 1.6 + 2.2 * own(i * 16 + k, 307), 0.12 + 0.33 * left(k), static_cast<float>(left(k))};
            line(at, next);
            at = next;
        }
    }
    graphics_.set_blend_factors(2, 6, 1, 2);
}

// Everything here is measured in pixels of the game. The pictures have that size, seen from the camera's home.
void Backdrop::draw_layer(const Layer& layer) {
    const Drawing::Sprite* const sprite = drawing_.find_sprite(sprite_);
    if (!sprite || sprite->pictures.empty()) return;
    const Drawing::Picture& picture = Drawing::picture_of(*sprite, 0);
    const TiltedCamera::Point at = find(*camera_, *home_, layer.distance, 0, layer.row), rest = find(*home_, *home_, layer.distance, 0, layer.row);
    const double size = at.size / rest.size, wide = layer.part.width * size, high = layer.part.height * size;
    const double width = graphics_.width(picture.texture) / kFine, height = graphics_.height(picture.texture) / kFine;
    // Where the whole picture begins in the texture. Its empty edges are cut off there.
    const double left = picture.u1 * width - picture.left / kFine, top = picture.v1 * height - picture.top / kFine;
    const bool breaks = layer.broken > 0;  // before that it is whole, and costs less
    graphics_.set_shader(breaks ? breaking_ : distant_);
    if (breaks) {
        put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
        put(graphics_, "Size", {static_cast<float>(width), static_cast<float>(height)});
    }
    put(graphics_, "Own", layer.own);
    put(graphics_, "Lit", layer.lit);
    put(graphics_, "Haze", {haze_.red, haze_.green, haze_.blue, static_cast<float>(layer.hazy)});
    put(graphics_, "There", static_cast<float>(layer.there));
    graphics_.set_alpha_mark(layer.sharp);
    double x = at.x + (layer.once ? layer.shift : std::fmod(layer.shift, layer.part.width) - layer.part.width) * size;
    if (!layer.once) {
        while (x > 0) x -= wide;
        while (x + wide < 0) x += wide;
    }
    const double inset = 0.5 / kFine * (coarse_ ? 2 : 1);  // keeps the pixels beside the part out of it
    const Rectangle from{static_cast<float>((left + layer.part.x + inset) / width), static_cast<float>((top + layer.part.y + inset) / height),
                         static_cast<float>((left + layer.part.x + layer.part.width - inset) / width),
                         static_cast<float>((top + layer.part.y + layer.part.height - inset) / height)};
    const TiltedCamera::Point moon = find(*camera_, *home_, kMoonFar, moon_, kMoonDown);
    do {
        if (breaks) {
            put(graphics_, "Gap", {static_cast<float>(left + layer.part.x + (moon.x - x) / size), static_cast<float>(top + layer.part.y + (moon.y - at.y + high) / size),
                                   static_cast<float>(layer.broken * 2.3 - 0.25), static_cast<float>((moon.x - at.x) / size - layer.shift + layer.distance)});
        }
        put_part(graphics_, coarse_ ? coarse_ : picture.texture, {static_cast<float>(x), static_cast<float>(at.y - high), static_cast<float>(x + wide), static_cast<float>(at.y)}, from);
        x += wide;
    } while (!layer.once && x < camera_->width());
}

}  // namespace beyond
