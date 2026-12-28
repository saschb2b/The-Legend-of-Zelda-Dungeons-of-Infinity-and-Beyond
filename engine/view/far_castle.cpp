#include "view/far_castle.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/cover.h"
#include "view/look.h"
#include "view/night.h"
#include "view/rings.h"
#include "view/stage.h"

namespace beyond {

namespace {

// A piece of wall or roof: from left to right at its lower and at its upper edge, and how high these are over the foot.
struct Block {
    float left, right, low;
    float top_left, top_right, high;
};
constexpr Block wall(float middle, float half, float low, float high) { return {middle - half, middle + half, low, middle - half, middle + half, high}; }
constexpr Block roof(float middle, float half, float low, float high) { return {middle - half, middle + half, low, middle - 0.3f, middle + 0.3f, high}; }

// Towers with pointed roofs around a keep, on which the highest one stands. It is steep, so that a puddle has room for it.
constexpr Block kBlocks[] = {
    wall(0, 47, 0, 23),
    wall(-26, 6, 0, 45), wall(-26, 8, 43, 48), roof(-26, 7, 48, 72),
    wall(27, 6, 0, 41), wall(27, 8, 39, 44), roof(27, 7, 44, 67),
    wall(-43, 4.5f, 0, 32), roof(-43, 6.5f, 32, 51),
    wall(43, 4.5f, 0, 29), roof(43, 6.5f, 29, 48),
    wall(-64, 5, 0, 25), roof(-64, 7, 25, 43),
    wall(62, 5, 0, 27), roof(62, 7, 27, 45),
    wall(1, 14, 0, 58), wall(1, 16, 55, 60),
    wall(-11, 3.2f, 58, 71), roof(-11, 4.6f, 71, 85),
    wall(14, 3.2f, 58, 68), roof(14, 4.6f, 68, 81),
    wall(3, 6, 58, 88), wall(3, 8.5f, 85, 91), roof(3, 7, 91, 121),
};
constexpr float kWindows[][2] = {{-27, 36}, {26, 31}, {-24.5f, 25}, {-6, 46}, {9, 37}, {8.5f, 50}, {44, 23}, {-43, 26}};
constexpr float kHighest[2] = {3, 78};  // the window of the one who rules there

constexpr Colour kFar{0.03f, 0.045f, 0.08f}, kWarm{1.0f, 0.70f, 0.30f}, kViolet{0.80f, 0.36f, 1.0f};

uint32_t packed(const Colour& colour, float alpha) {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | part(alpha) << 24;
}

// Collects quads of one colour each, or one above and one below.
class Pen {
public:
    Pen(Graphics& graphics, float middle, float foot, float size) : graphics_(graphics), plain_(graphics.plain()), middle_(middle), foot_(foot), size_(size) {}
    // Its edges to both sides are soft: slanted ones would have steps on the small canvas of a mirror.
    void draw(const Block& block, uint32_t colour) const {
        const float soft = 0.7f / size_;
        const float low[4] = {block.left - soft, block.left, block.right, block.right + soft};
        const float high[4] = {block.top_left - soft, block.top_left, block.top_right, block.top_right + soft};
        const uint32_t colours[4] = {0, colour, colour, 0};
        for (int i = 0; i < 3; i++) {
            Vertex* const corner = graphics_.quads(1, plain_.texture);
            corner[0] = at(low[i], block.low, colours[i]);
            corner[1] = at(low[i + 1], block.low, colours[i + 1]);
            corner[2] = at(high[i + 1], block.high, colours[i + 1]);
            corner[3] = at(high[i], block.high, colours[i]);
        }
    }
    void draw(float left, float top, float right, float bottom, uint32_t above, uint32_t below) const {
        Vertex* const corner = graphics_.quads(1, plain_.texture);
        corner[0] = {left, top, above, plain_.u, plain_.v};
        corner[1] = {right, top, above, plain_.u, plain_.v};
        corner[2] = {right, bottom, below, plain_.u, plain_.v};
        corner[3] = {left, bottom, below, plain_.u, plain_.v};
    }

    // Whether a picture of this width shows anything between the two
    bool reaches(float left, float right, float width) const { return middle_ + right * size_ > -1 && middle_ + left * size_ < width + 1; }

    // All across the picture, between two heights
    void draw_across(float width, float low, float high, uint32_t below, uint32_t above) const {
        draw(0, foot_ + low * size_, width, foot_ + high * size_, below, above);
    }

private:
    // Upside down: what is high lies further down in the picture.
    Vertex at(float x, float up, uint32_t colour) const { return {middle_ + x * size_, foot_ + up * size_, colour, plain_.u, plain_.v}; }

    Graphics& graphics_;
    const Graphics::Plain plain_;
    const float middle_, foot_, size_;
};

// From the clouds down to the horizon behind the castle, on one `side` of it, with a branch or two. Every one is another. It is `bright` from
// 0 to 1.
void draw_bolt(const Pen& pen, int number, float side, float bright) {
    uint32_t state = static_cast<uint32_t>(number) * 2654435761u + 12345u;
    const auto chance = [&] {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    constexpr int kSteps = 13;
    constexpr float kHigh = 190;
    const uint32_t white = packed(Colour{1, 1, 1} * bright, bright);
    const auto draw = [&](float x, float high, float lean, int steps, float wide) {
        for (int i = 0; i < steps; i++) {
            const float to_x = x + lean + (chance() - 0.5f) * 15, to_high = high - kHigh / kSteps, thin = wide * (1 - 0.6f * static_cast<float>(i) / static_cast<float>(steps));
            pen.draw({to_x - thin, to_x + thin, to_high, x - thin, x + thin, high}, white);
            x = to_x;
            high = to_high;
        }
    };
    const float from = side * (26 + 18 * chance());
    draw(from, kHigh, side * 0.6f, kSteps, 1.7f);
    draw(from - side * 4, kHigh * 0.72f, side * 4.5f, 5, 0.9f);
    draw(from + side * 3, kHigh * 0.50f, side * -5.0f, 4, 0.8f);
}

// The edge of the forest stands before it, crown beside crown, and mist hides their feet.
void draw_forest(const Pen& pen, float width, float size, uint32_t black) {
    constexpr float kApart = 8, kDeep = 13;
    const int most = static_cast<int>(std::ceil(width / (size * kApart)));
    for (int i = -most; i <= most; i++) {
        const auto chance = [&](float turn) { return std::fabs(std::fmod(std::sin(static_cast<float>(i) * turn) * 437.0f, 1.0f)); };
        const float x = (static_cast<float>(i) + 0.6f * chance(12.9f)) * kApart, wide = 5 + 2.5f * chance(7.3f), high = 9 + 10 * chance(3.7f);
        if (!pen.reaches(x - wide, x + wide, width)) continue;
        pen.draw({x - wide, x + wide, 0, x - wide * 0.72f, x + wide * 0.72f, high * 0.68f}, black);
        pen.draw({x - wide * 0.72f, x + wide * 0.72f, high * 0.68f, x - wide * 0.22f, x + wide * 0.22f, high}, black);
    }
    pen.draw_across(width, -kDeep, 0, 0, black);
}

// What has to be seen of it, so that one knows it: across from the middle, how high it is, and how much it counts. Some of these are the
// sky beside it, because black is only seen before something bright.
constexpr float kFeatures[][3] = {
    {3, 108, 2}, {3, 92, 2}, {3, 74, 2}, {-10, 104, 1}, {16, 104, 1}, {-8, 50, 1.5f}, {10, 50, 1.5f}, {1, 34, 1},
    {-26, 62, 1.5f}, {-26, 50, 1.5f}, {-26, 34, 1}, {27, 58, 1.5f}, {27, 46, 1.5f}, {27, 30, 1}, {-20, 78, 1}, {22, 76, 1}, {-43, 38, 1}, {43, 36, 1},
};

}  // namespace

FarCastle::Place FarCastle::find_place(const Pools& pools, float size) {
    // The eye is in the middle of the picture, in front of the player.
    constexpr float kFirst = 36, kLast = 132, kStep = 4, kRow = 100, kMean = 55, kOff = 0.0012f, kBand = 60, kOnWater = 0.45f, kWorth[] = {0, 0.4f, 1};
    Place best{pools.width() / 2, kRow - kMean * size, 1};
    float most = -1;
    for (float foot = kFirst; foot <= kLast; foot += kStep) {
        for (float middle = pools.width() * 0.16f; middle <= pools.width() * 0.84f; middle += kStep) {
            float seen = 0, all = 0;
            for (const auto& [x, up, counts] : kFeatures) {
                all += counts;
                seen += counts * kWorth[pools.at(middle + x * size, foot + up * size)];
            }
            // The edge of the forest at its foot is one dark band. On open water that would be all one sees.
            float band = 0;
            for (float x = -kBand; x <= kBand; x += kBand / 4) band += pools.at(middle + x * size, foot) == Pools::kAlways ? 1.0f / 9 : 0;
            const float good = seen / all - kOnWater * band - kOff * (std::fabs(middle - pools.width() / 2) + std::fabs(foot + kMean * size - kRow));
            if (good <= most) continue;
            most = good;
            best = {middle, foot, 1};
        }
    }
    // Lightning goes down where more of the sky is seen.
    int more = 0;
    for (float up = 4; up < 100; up += Pools::kCell) {
        for (const float aside : {22.0f, 28.0f, 34.0f}) more += pools.at(best.middle + aside, best.foot + up) - pools.at(best.middle - aside, best.foot + up);
    }
    best.side = more < 0 ? -1.0f : 1.0f;
    return best;
}

// What is high lies further down. Where the keep stands before it one would only see half of it.
FarCastle::Opened FarCastle::find_sky(const Pools& pools, const Place& castle, float size, float radius, float aside, const std::vector<Opened>& others) {
    constexpr float kStep = 8, kLow = 34, kHigh = 150, kKeep = 20, kTop = 100, kTurn = 6.2831853f, kOff = 0.0010f, kWorth[] = {0, 0.2f, 1};
    constexpr int kAround = 8;
    std::array<Opened, 2 * kAround> around;
    for (size_t i = 0; i < around.size(); i++) {
        const float turn = kTurn * static_cast<float>(i / 2) / kAround, far = radius * (i % 2 ? 0.9f : 0.45f);
        around[i] = {-1, far * std::cos(turn), far * std::sin(turn), 0};
    }
    Opened best{-1, castle.middle, castle.foot + kTop * size, radius};
    float most = -1;
    for (float y = castle.foot + kLow * size; y <= castle.foot + kHigh * size; y += kStep) {
        for (float x = pools.width() * 0.12f; x <= pools.width() * 0.88f; x += kStep) {
            float seen = kWorth[pools.at(x, y)];
            for (const Opened& beside : around) seen += kWorth[pools.at(x + beside.x, y + beside.y)];
            float good = seen / (1 + 2 * kAround) - kOff * std::fabs(x - pools.width() / 2);
            if ((x < castle.middle) == (aside < 0)) good += 0.08f;
            if (std::fabs(x - castle.middle) < kKeep * size && y < castle.foot + kTop * size) good -= 0.25f;
            for (const Opened& other : others) good -= 0.5f * std::max(1 - std::hypot(x - other.x, y - other.y) / (radius + other.radius), 0.0f);
            if (good <= most) continue;
            most = good;
            best.x = x;
            best.y = y;
        }
    }
    return best;
}

// In the game's own part of the picture, and not where it shows the player, or the crown of a tree that stands behind it.
Pools FarCastle::find_pools(const Frame& frame, const Pixels& noise) const {
    constexpr double kStep = 5, kBeside = 24, kTallest = 48, kHero = 24, kHalfHero = 8;
    const TiltedCamera& camera = frame.camera;
    const TiltedCamera::Sides& more = camera.sides();
    Pools pools(static_cast<float>(camera.own_width()), static_cast<float>(camera.own_height()));
    Rings puddles;
    puddles.read(&noise);
    const auto set = [&](double x, double y, Pools::Shows shows) {
        const TiltedCamera::Point at = camera.project(x, y, 0);
        pools.set(static_cast<float>(at.x - more.left), static_cast<float>(at.y - more.top), shows);
    };
    // Whoever looks along the ground sees many of its rows in one of the picture.
    const auto next = [&](double y) {
        const double high = camera.is_low() ? std::clamp(camera.project(camera.x, y + kStep, 0).y - camera.project(camera.x, y, 0).y, 0.5, kStep) : kStep;
        return y + kStep * kStep / high;
    };
    const auto each = [&](double from, auto&& visit) {
        for (double y = from; y < camera.south(); y = next(y)) {
            for (double x = camera.x + more.left - kBeside; x < camera.x + camera.width() - more.right + kBeside; x += kStep) visit(x, y, cover_at(rooms_, x, y, camera.eye()));
        }
    };
    each(camera.north(), [&](double x, double y, const Cover& cover) {
        if (cover.on == Cover::kEarth) set(x, y, puddles.is_puddle(static_cast<float>(x), static_cast<float>(y)) ? Pools::kAlways : Pools::kInLightning);
    });
    each(camera.north() - kTallest, [&](double x, double y, const Cover& cover) {
        if (cover.on == Cover::kLeaves) set(x, 2 * cover.y - y, Pools::kNothing);
    });
    for (const Heroes::Place& hero : frame.heroes) {
        for (double down = 0; down < kHero; down += kStep) {
            for (const double aside : {-kHalfHero, 0.0, kHalfHero}) set(hero.x + aside, hero.y + down, Pools::kNothing);
        }
    }
    return pools;
}

void FarCastle::place_fireworks(const Frame& frame, const Pixels& noise) {
    constexpr float kRadius = 34, kLargest = 1.05f;
    const std::vector<Fireworks::Burst>& bursts = frame.lighting.fireworks().bursts();
    const auto is_gone = [&](const Opened& one) { return std::none_of(bursts.begin(), bursts.end(), [&](const Fireworks::Burst& burst) { return burst.number == one.number; }); };
    opened_.erase(std::remove_if(opened_.begin(), opened_.end(), is_gone), opened_.end());
    if (opened_.size() == bursts.size()) return;
    const Pools pools = find_pools(frame, noise);
    for (const Fireworks::Burst& burst : bursts) {
        if (std::any_of(opened_.begin(), opened_.end(), [&](const Opened& one) { return one.number == burst.number; })) continue;
        Opened opened = find_sky(pools, place_, frame.stage.castle, kRadius * std::min(burst.size, kLargest), burst.aside, opened_);
        opened.number = burst.number;
        opened_.push_back(opened);
    }
}

void FarCastle::draw_fireworks(const Frame& frame) {
    const float beside_lightning = 1 - frame.lighting.night().flash(), wide = static_cast<float>(frame.camera.width());
    sparks_.begin(true);
    for (const Fireworks::Burst& burst : frame.lighting.fireworks().bursts()) {
        const auto opened = std::find_if(opened_.begin(), opened_.end(), [&](const Opened& one) { return one.number == burst.number; });
        if (opened == opened_.end()) continue;
        FireworksDrawing::View shown;
        shown.x = static_cast<float>(frame.camera.sides().left) + opened->x;
        shown.y = static_cast<float>(frame.camera.sides().top) + opened->y;
        shown.radius = opened->radius;
        shown.up = 1;
        shown.pixel = wide / static_cast<float>(std::max(graphics_.port().width, 1));
        shown.bright = beside_lightning;
        shown.halo = 0.6f * beside_lightning;
        shown.bold = 1.5f;
        shown.is_plain = true;
        sparks_.draw(burst, shown);
    }
    sparks_.end();
    graphics_.set_blend_factors(2, 6, 2, 6);
}

void FarCastle::draw(const Frame& frame, const Pixels& noise) {
    const float size = frame.stage.castle;
    if (size <= 0) {
        place_ = {};
        is_lit_ = false;
        opened_.clear();
        return;
    }
    // The clouds behind it keep the light of a stroke for a while. What flickers in them before that only hints at something.
    const Night& night = frame.lighting.night();
    const bool was_seen = night.strokes() > 0;
    const float bright = std::max(night.flash(), was_seen ? 0.9f * std::sqrt(night.glow()) : 0.7f * night.glow());
    // Fireworks show it as well, black before their light.
    const Colour burst = frame.lighting.fireworks().light();
    const float there = mix(was_seen ? 0.65f : 0, 1, std::min(1.5f * std::max({bright, burst.red, burst.green, burst.blue}), 1.0f));
    // It gets another place when nobody sees that: in the moment of a stroke, and before the first one whenever it is dark.
    constexpr float kDark = 0.05f;
    const bool is_lit = was_seen ? night.strikes() : bright > kDark, is_new = (is_lit && !is_lit_) || place_.foot <= 0;
    is_lit_ = is_lit;
    if (is_new) place_ = find_place(find_pools(frame, noise), size);
    place_fireworks(frame, noise);
    if (there <= 0 && opened_.empty()) return;

    const float width = static_cast<float>(frame.camera.width()), height = static_cast<float>(frame.camera.height());
    const float middle = static_cast<float>(frame.camera.sides().left) + place_.middle, foot = static_cast<float>(frame.camera.sides().top) + place_.foot;
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 2, 6);  // the colours have their alpha in them already
    const Pen pen(graphics_, middle, foot, size);
    if (bright > 0) {
        // The clouds are brightest where the castle stands before them.
        const auto sky = [&](float part) { return packed(Colour{0.62f, 0.74f, 0.92f} * (bright * part), bright * part); };
        const float low = foot + 60 * size;
        pen.draw(0, 0, width, foot, sky(0.5f), sky(1));
        pen.draw(0, foot, width, low, sky(1), sky(1));
        pen.draw(0, low, width, height, sky(1), sky(0.45f));
    }
    // The bolt is gone long before its light is. It is near, compared with the castle.
    constexpr float kGone = 0.24f, kNear = 0.8f;
    if (night.flash() > kGone) draw_bolt(Pen(graphics_, middle, foot, std::max(size, kNear)), night.strokes(), place_.side, part_of(night.flash(), kGone, 0.9f));
    if (!opened_.empty()) draw_fireworks(frame);
    // It stands far away in the rain, so it is a soft shade in the light of the sky. Black and with a firm edge one would take it for something that lies in
    // the puddle. Some thin layers side by side have no edge.
    constexpr int kLayers = 6;
    constexpr float kAside = 2.2f, kSeen = 0.55f, kAround = 6.2831853f;
    const float thin = there * (1 - std::pow(1 - kSeen, 1.0f / kLayers));
    const uint32_t shade = packed(kFar * thin, thin);
    for (int i = 0; i < kLayers; i++) {
        const float turn = kAround * static_cast<float>(i) / kLayers;
        const Pen layer(graphics_, middle + kAside * std::cos(turn), foot + kAside * std::sin(turn), size);
        for (const Block& block : kBlocks) layer.draw(block, shade);
        const auto light = [&](const float (&window)[2], const Colour& colour, float large) {
            layer.draw(wall(window[0], 0.7f * large, window[1], window[1] + 2.2f * large), packed(colour * thin, thin));
        };
        for (const auto& window : kWindows) light(window, kWarm, 1.9f);
        light(kHighest, kViolet, 2.3f);
        draw_forest(layer, width, size, shade);
    }
    graphics_.set_blend_mode(0);
}

}  // namespace beyond
