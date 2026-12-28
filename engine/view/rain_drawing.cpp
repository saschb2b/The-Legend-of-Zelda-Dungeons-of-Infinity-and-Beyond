#include "view/rain_drawing.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr Colour kWater{0.62f, 0.62f, 0.62f}, kMud{0.52f, 0.40f, 0.28f};  // what they make of the light
constexpr Colour kSkyInWater{0.10f, 0.15f, 0.18f};
constexpr float kShown = 0.8f;                    // so much of the brightness is on the canvas
constexpr float kSharp = 1.25f;                   // what is nearer to the eye than this many times the floor gets blurred
constexpr float kAside = 12;

Colour times(const Colour& a, const Colour& b) { return {a.red * b.red, a.green * b.green, a.blue * b.blue}; }
}  // namespace

void RainDrawing::draw(const Frame& frame, const Rain& rain) {
    if (rain.empty()) return;
    frame_ = &frame;
    plain_ = graphics_.plain();
    wide_ = static_cast<float>(frame.camera.width());
    high_ = static_cast<float>(frame.camera.height());
    const double middle_x = frame.camera.x + frame.camera.width() / 2, middle_y = (frame.camera.north() + frame.camera.south()) / 2;
    sky_ = frame.lighting.away_from_lamps(middle_x, middle_y);
    open_ = frame.lighting.flash() ? 0.4f : 1;
    finest_ = 1 / std::max(frame.density.down, 1.0f);
    early_ = rain.early();
    find_calm(rain);
    usual_ = frame.camera.is_around() ? static_cast<float>(frame.camera.focal() / frame.camera.away()) : 1;
    afloat_.clear();
    const Area port = graphics_.port();
    graphics_.set_view(0, 0, wide_, high_, port);
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kRain]);
    for (const Rain::Trace& trace : rain.traces()) add_trace(trace);
    for (const Rain::Bead& bead : rain.beads()) {
        if (bead.age > 0) add_bead(rain.before(bead));
    }
    for (const Rain::Drop& drop : rain.drops()) add_drop(drop);
    afloat_.draw(graphics_, plain_.texture);
    graphics_.set_shader(-1);
    frame_ = nullptr;
}

void RainDrawing::draw_mist(const Frame& frame, const Rectangle& room, const Begin& begin) {
    if (!shaders_.has(ShaderSet::kMist) || room.right <= room.left || room.bottom <= room.top) return;
    constexpr float kHigh = 5;
    constexpr int kCells = 12;
    const Look look(graphics_, shaders_, frame);
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kMist]);
    look.put_lamps();
    look.put_room(frame.lighting.room_at((room.left + room.right) / 2, (room.top + room.bottom) / 2), 1);
    look.put_wind();
    put(graphics_, "Height", kHigh);
    put(graphics_, "From", {static_cast<float>(begin.row), static_cast<float>(begin.column), static_cast<float>(begin.side)});
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    put_picture(graphics_, graphics_.plain().texture, room, kCells);
    graphics_.set_shader(-1);
}

bool RainDrawing::is_seen(const TiltedCamera::Point& at) const {
    return at.x > -kAside && at.y > -kAside && at.x < wide_ + kAside && at.y < high_ + kAside;
}

// For an eye among the drops, which also remembers how far away that one is.
bool RainDrawing::is_too_near(double x, double y, double z) {
    if (!frame_->camera.is_around()) return false;
    far_ = frame_->camera.far_of(x, y, z);
    return far_ < Afloat::kNearest;
}

// Whoever stands in the rain has to be seen at once, so it is not as bright in front of them.
void RainDrawing::find_calm(const Rain& rain) {
    calm_.clear();
    for (const Rain::Body& body : rain.bodies()) {
        const TiltedCamera::Point foot = frame_->camera.project(body.x, body.y, body.z);
        if (!is_seen(foot)) continue;
        const float x = static_cast<float>(foot.x), y = static_cast<float>(foot.y), size = static_cast<float>(foot.size);
        calm_.push_back({x - body.half * size, y - body.tall * size, x + body.half * size, y});
    }
}

float RainDrawing::calmed(float x, float y, float least) const {
    constexpr float kAround = 5;
    float much = 1;
    for (const Rectangle& box : calm_) {
        const float away = std::max({box.left - x, x - box.right, box.top - y, y - box.bottom, 0.0f});
        much = std::min(much, least + (1 - least) * away / kAround);
    }
    return much;
}

// Rain is only seen by the light that it catches. Some drops do that better than others.
Colour RainDrawing::light_at(float x, float y, float z, float spark) const {
    Colour light = sky_;
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = frame_->lighting.lamps().at(i);
        if (lamp.sum() <= 0) continue;
        const float part = lamp.arrive(x, y, z).part;
        if (part > 0) light = light + lamp.colour * (part * (0.7f + spark));
    }
    return light;
}

uint32_t RainDrawing::packed(const Colour& colour, float strength) const {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return part(colour.red * kShown) | part(colour.green * kShown) << 8 | part(colour.blue * kShown) << 16 | part(strength) << 24;
}

void RainDrawing::add(Kind kind, const Point (&corners)[4], uint32_t colour, float age, int seed) {
    const float u = 2 * (static_cast<float>(kind) + 8 * std::round(std::clamp(age, 0.0f, 1.0f) * 255)), v = 2 * static_cast<float>(seed);
    Vertex* const to = frame_->camera.is_around() ? afloat_.add(far_) : graphics_.quads(1, plain_.texture);
    to[0] = {corners[0].x, corners[0].y, colour, u, v};
    to[1] = {corners[1].x, corners[1].y, colour, u + 1, v};
    to[2] = {corners[2].x, corners[2].y, colour, u + 1, v + 1};
    to[3] = {corners[3].x, corners[3].y, colour, u, v + 1};
}

// `wide` is how wide it looks. What would be thinner than a pixel of the canvas gets as wide as that and fainter.
void RainDrawing::add_line(Kind kind, Point from, Point to, float wide, const Colour& colour, float strength) {
    if (wide < finest_) {
        strength *= wide / finest_;
        wide = finest_;
    }
    float across = to.x - from.x, down = to.y - from.y;
    const float length = std::hypot(across, down);
    if (length > 0.001f) across /= length, down /= length;
    else across = 0, down = 1;
    const float end = kind == kDot ? wide : wide * 0.5f, side_x = -down * wide, side_y = across * wide;
    from = {from.x - across * end, from.y - down * end};
    to = {to.x + across * end, to.y + down * end};
    add(kind, {{from.x - side_x, from.y - side_y}, {from.x + side_x, from.y + side_y}, {to.x + side_x, to.y + side_y}, {to.x - side_x, to.y - side_y}},
        packed(colour, strength), 0, 0);
}

void RainDrawing::add_drop(const Rain::Drop& drop) {
    const float left = drop.left + early_, age = drop.age - early_;
    if (age < 0) return;  // it was not there yet
    const float head = std::max(left, 0.0f), tail = std::max(left + Rain::kOpen * open_, 0.0f);
    const auto place = [&](float time) {
        return frame_->camera.project(drop.place.x - drop.across * time, drop.place.y - drop.down * time, drop.place.z + drop.fall * time);
    };
    const TiltedCamera::Point low = place(head), high = place(tail);
    if (!is_seen(low) && !is_seen(high)) return;
    const float size = static_cast<float>(low.size) / usual_, near = std::max(size - kSharp, 0.0f);
    const float x = drop.place.x - drop.across * head, y = drop.place.y - drop.down * head, z = drop.place.z + drop.fall * head;
    if (is_too_near(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z))) return;
    const float glint = drop.spark > 0.7f ? 1.6f * std::max(std::sin(age * 1.1f + drop.spark * 40), 0.0f) : 0;
    constexpr float kBody = 0.35f, kInFront = 0.45f;  // so far behind its head a stroke is brightest, and so much of it is left in front of somebody
    const float calm = calmed(static_cast<float>(low.x + (high.x - low.x) * kBody), static_cast<float>(low.y + (high.y - low.y) * kBody), kInFront);
    const float strength = drop.strength * std::min(age * 0.25f, 1.0f) * calm / (1 + 3.5f * near);
    add_line(kStroke, {static_cast<float>(high.x), static_cast<float>(high.y)}, {static_cast<float>(low.x), static_cast<float>(low.y)},
             drop.wide * size + near * 1.3f, times(light_at(x, y, z, drop.spark + glint), kWater), strength / std::sqrt(open_));
}

void RainDrawing::add_bead(const Rain::Bead& bead) {
    const TiltedCamera::Point now = frame_->camera.project(bead.x, bead.y, bead.z);
    const TiltedCamera::Point before = frame_->camera.project(bead.x - bead.across, bead.y - bead.down, bead.z - bead.up);
    if (!is_seen(now) || is_too_near(bead.x, bead.y, bead.z)) return;
    const float gone = std::clamp((static_cast<float>(bead.age) - early_) / static_cast<float>(bead.life), 0.0f, 1.0f);
    // What drips from a tree far behind him is smaller for an eye there, and what falls right before that is a blur, as with rain.
    const float size = bead.on != Cover::kNothing && frame_->camera.is_around() ? static_cast<float>(now.size) / usual_ : 1, near = std::max(size - kSharp, 0.0f);
    add_line(kDot, {static_cast<float>(before.x), static_cast<float>(before.y)}, {static_cast<float>(now.x), static_cast<float>(now.y)}, bead.wide * size + near * 1.3f,
             times(light_at(bead.x, bead.y, bead.z, 0.5f), (bead.muddy ? kMud : kWater) * 1.25f) + kSkyInWater * bead.sky, bead.strength * (1 - gone * gone) / (1 + 3.5f * near));
}

// It starts and stops on its way, as water does on rough stone.
void RainDrawing::add_run(const Rain::Trace& trace) {
    constexpr float kWide = 0.34f, kUpright = 1.65f;
    const float time = static_cast<float>(trace.age) - early_, low = trace.z - time * Rain::kRuns - 1.98f * std::sin(time * 0.31f);
    const TiltedCamera::Point head = frame_->camera.project(trace.x, trace.y, low), tail = frame_->camera.project(trace.x, trace.y, low + trace.size * kUpright);
    if (!is_seen(head) || is_too_near(trace.x, trace.y, low)) return;
    const float gone = time / static_cast<float>(trace.life), strength = trace.strength * std::min(time * 0.2f, 1.0f) * (1 - gone * gone);
    add_line(kDot, {static_cast<float>(tail.x), static_cast<float>(tail.y)}, {static_cast<float>(head.x), static_cast<float>(head.y)}, kWide,
             times(light_at(trace.x, trace.y, low, 0.5f), kWater * 1.2f), strength);
}

void RainDrawing::add_trace(const Rain::Trace& trace) {
    if (static_cast<float>(trace.age) < early_) return;
    if (trace.kind == Rain::Trace::kRun) return add_run(trace);
    const TiltedCamera::Point at = frame_->camera.project(trace.x, trace.y, trace.z);
    const float x = static_cast<float>(at.x), y = static_cast<float>(at.y), half = trace.size * static_cast<float>(at.size);
    if (!is_seen(at) || is_too_near(trace.x, trace.y, trace.z)) return;
    const float age = (static_cast<float>(trace.age) - early_) / static_cast<float>(trace.life);
    const Colour tone = trace.muddy ? kMud * 0.5f + kWater * 0.6f : kWater;
    Colour colour = times(light_at(trace.x, trace.y, trace.z + 1, 0.5f), tone * 1.3f);
    const int seed = static_cast<int>(trace.x * 7 + trace.y * 13) & 31;
    // How high its picture reaches over the place and below it
    float wide = half, over = half, below = half;
    Kind kind = kDot;
    // Rain is drawn over everything, but what is on the ground lies behind whoever stands there.
    float strength = trace.kind == Rain::Trace::kSpray ? trace.strength : trace.strength * calmed(x, y, 0);
    if (trace.kind == Rain::Trace::kColumn) {
        kind = kColumn;
        wide = half * 0.26f;
        below = 0;
    } else if (trace.kind == Rain::Trace::kRing || trace.kind == Rain::Trace::kWave) {
        kind = trace.kind == Rain::Trace::kRing ? kRing : kWave;
        // What a wave shows of the sky is brighter than all else here.
        if (kind == kWave) colour = colour * 1.3f + kSkyInWater;
        over = below = half * static_cast<float>(frame_->camera.cosine());
    } else {
        wide = half * (0.7f + 0.6f * age);
        over = below = wide * (trace.kind == Rain::Trace::kTick ? 0.6f : 0.9f);
        strength *= 1 - age;
    }
    add(kind, {{x - wide, y - over}, {x + wide, y - over}, {x + wide, y + below}, {x - wide, y + below}}, packed(colour, strength), age, seed);
}

}  // namespace beyond
