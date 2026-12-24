#include "view/particle_drawing.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/figure_light.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kAside = 40;      // so far beside the picture nothing is drawn any more
constexpr double kTogether = 6;   // rows. What is no further apart is drawn at once
constexpr float kShapes = 16;     // that the shader can tell apart
constexpr float kBright = 0.8f;   // what the scene keeps of a colour, see shown() in shaders.h

// Light goes through smoke, so it takes less of its colour.
Colour calmed(const Colour& light) {
    const float grey = std::min(light.red * 0.30f + light.green * 0.59f + light.blue * 0.11f, 1.15f);
    return light * 0.35f + Colour{grey, grey, grey} * 0.65f;
}

}  // namespace

uint32_t ParticleDrawing::packed(const Colour& colour, float alpha) {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | part(alpha) << 24;
}

// In the light of the room, as the canvas wants it. How much of it is there comes later.
uint32_t ParticleDrawing::colour_of(const Particle& particle) const {
    Colour colour = particle.tint();
    if (particle.light == Particle::kLit) {
        constexpr float kShade = 0.25f;
        Colour light = light_on(frame_->lighting, frame_->camera, particle.x, particle.y, particle.z, kShade).on_all_sides();
        if (particle.shape == Particle::kPuff) light = calmed(light);
        colour = {colour.red * light.red, colour.green * light.green, colour.blue * light.blue};
    }
    return packed(colour * kBright, particle.there() * particle.strength);
}

void ParticleDrawing::begin(const Frame& frame, const std::vector<Particle>& particles, const std::vector<Particle>& shown,
                            const std::vector<Piece>& pieces) {
    frame_ = &frame;
    const Graphics::Plain plain = graphics_.plain();
    plain_ = plain.texture;
    u_ = plain.u;
    v_ = plain.v;
    quads_.clear();
    floor_.clear();
    for (const Particle& particle : particles) {
        if (particle.age > 0) add(particle);
    }
    for (const Particle& particle : shown) add(particle);
    for (const Piece& piece : pieces) add_piece(piece);
    order_.resize(quads_.size());
    for (size_t i = 0; i < order_.size(); i++) order_[i] = static_cast<int>(i);
    std::stable_sort(order_.begin(), order_.end(), [&](int a, int b) {
        const Quad &one = quads_[static_cast<size_t>(a)], &other = quads_[static_cast<size_t>(b)];
        return one.part != other.part ? one.part < other.part : one.row < other.row;
    });
    frame_ = nullptr;
    at_ = end_ = 0;
}

// What one is, for the shader (particle_shaders.h).
void ParticleDrawing::add_soft(const Particle& particle, float x, float y, float size, uint32_t colour) {
    constexpr int kCode[Particle::kShapes] = {0, 0, 8, 0, 1, 2, 9, 3, 4, 0, 6, 5, 3};
    const bool on_floor = particle.shape >= Particle::kRing;
    const float turns = particle.turn / 6.2832f;
    const float part = particle.shape == Particle::kStone ? turns - std::floor(turns) : std::clamp(particle.shape == Particle::kBlaze ? particle.torn : particle.part(), 0.0f, 1.0f);
    const float eighths = std::round(std::clamp(particle.size, 0.5f, 120.0f) * 8), age = std::round(part * 255);
    const float u = 2 * (static_cast<float>(kCode[particle.shape]) + kShapes * age), v = 2 * (static_cast<float>(particle.seed % 64) + 64 * eighths);
    const Vertex corners[4] = {{x - size, y - size, colour, u, v}, {x + size, y - size, colour, u + 1, v},
                               {x + size, y + size, colour, u + 1, v + 1}, {x - size, y + size, colour, u, v + 1}};
    if (on_floor) {
        FloorQuad& quad = floor_.emplace_back();
        quad.part = part_of(particle.depth.level, particle.depth.tall);
        quad.z = particle.z;
        std::copy(corners, corners + 4, quad.corners);
        return;
    }
    Quad& quad = quads_.emplace_back();
    quad.part = part_of(particle.depth.level, particle.depth.tall);
    quad.row = particle.y + particle.depth.row;
    quad.kind = kSoft;
    quad.texture = plain_;
    std::copy(corners, corners + 4, quad.corners);
}

// Its shadow, which is wider and fainter the higher it flies.
void ParticleDrawing::add_shade(const Particle& particle) {
    constexpr float kShade = 7, kSlant = 0.22f, kFar = 50;
    const float high = particle.z - particle.under;
    if (high < -1 || high > kFar) return;
    const float size = particle.size * 1.15f + 0.4f + high * 0.035f, x = particle.x + high * kSlant, y = particle.y + particle.size * 0.35f;
    const uint32_t colour = packed({}, particle.there() * particle.shades * (1 - high / kFar));
    const float u = 2 * kShade, v = 2 * 64 * std::round(size * 8);
    FloorQuad& quad = floor_.emplace_back();
    quad.part = part_of(particle.depth.level, particle.depth.tall);
    quad.z = particle.under + 0.3f;
    const float wide = size + 1;
    const Vertex corners[4] = {{x - wide, y - wide, colour, u, v}, {x + wide, y - wide, colour, u + 1, v}, {x + wide, y + wide, colour, u + 1, v + 1}, {x - wide, y + wide, colour, u, v + 1}};
    std::copy(corners, corners + 4, quad.corners);
}

// It turns with its tip, and over its length. Then its pale lower side is seen. What passes close to the eye is not sharp.
void ParticleDrawing::add_leaf(const Particle& particle, float x, float y, float near, uint32_t colour) {
    constexpr float kSharp = 1.12f, kBlurs = 1.1f, kNarrowest = 0.3f, kLying = 0.92f;
    const float turned = std::cos(particle.flips * static_cast<float>(particle.age) + static_cast<float>(particle.seed));
    const float over = particle.rests ? std::copysign(kLying, turned) : turned;
    const float half = particle.size * near, size = half + near, narrow = std::max(std::fabs(over), kNarrowest);
    const float cosine = std::cos(particle.turn) * size, sine = std::sin(particle.turn) * size;
    const float blur = std::round(std::clamp((near - kSharp) * kBlurs, 0.0f, 1.0f) * 127) + (over < 0 ? 128 : 0);
    const float eighths = std::round(std::clamp(particle.size, 0.5f, 120.0f) * 8);
    const float u = 2 * (6 + kShapes * blur), v = 2 * (static_cast<float>(particle.seed % 64) + 64 * eighths);
    Quad& quad = quads_.emplace_back();
    quad.part = part_of(particle.depth.level, particle.depth.tall);
    quad.row = particle.y + particle.depth.row;
    quad.kind = kSoft;
    quad.texture = plain_;
    constexpr float kAround[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (int i = 0; i < 4; i++) {
        const float across = kAround[i][0], down = kAround[i][1] * narrow;
        quad.corners[i] = {x + across * cosine - down * sine, y + across * sine + down * cosine, colour,
                           u + (kAround[i][0] + 1) / 2, v + (kAround[i][1] + 1) / 2};
    }
}

void ParticleDrawing::add(const Particle& particle) {
    const TiltedCamera& camera = frame_->camera;
    const TiltedCamera::Point at = camera.project(particle.x, particle.y, particle.z);
    const float x = static_cast<float>(at.x), y = static_cast<float>(at.y), near = static_cast<float>(at.size), half = particle.size * near;
    const float aside = kAside + half;
    if (x < -aside || y < -aside || x > static_cast<float>(camera.width()) + aside || y > static_cast<float>(camera.height()) + aside) return;
    const uint32_t colour = colour_of(particle);
    if (colour >> 24 == 0) return;
    if (particle.shades > 0) add_shade(particle);
    if (particle.shape >= Particle::kRing) {
        add_soft(particle, particle.x, particle.y, particle.size + 1, colour);
        return;
    }
    if (particle.shape == Particle::kLeaf) return add_leaf(particle, x, y, near, colour);
    if (particle.shape != Particle::kSquare && particle.shape != Particle::kPiece && particle.shape != Particle::kStreak) {
        add_soft(particle, x, y, half + near, colour);
        return;
    }

    Quad quad;
    quad.part = part_of(particle.depth.level, particle.depth.tall);
    quad.row = particle.y + particle.depth.row;
    quad.texture = plain_;
    // Without a shader every colour is multiplied with its alpha here. What shines has none then.
    const float much = static_cast<float>(colour >> 24) / 255;
    const auto times = [&](float by, float alpha) {
        const auto part = [&](int shift) { return static_cast<uint32_t>(std::lround(static_cast<float>(colour >> shift & 255) * much * by)) << shift; };
        return part(0) | part(8) | part(16) | (particle.light == Particle::kShines ? 0 : static_cast<uint32_t>(std::lround(much * alpha * 255)) << 24);
    };
    if (particle.shape == Particle::kStreak) {
        // Its tail is where it was some steps ago, and there it ends in nothing.
        constexpr float kSteps = 2.4f;
        const TiltedCamera::Point tail = camera.project(particle.x - particle.across * kSteps, particle.y - particle.down * kSteps, particle.z - particle.up * kSteps);
        float across = x - static_cast<float>(tail.x), down = y - static_cast<float>(tail.y);
        const float length = std::max(std::hypot(across, down), 0.01f);
        across *= half / length;
        down *= half / length;
        const float from_x = static_cast<float>(tail.x), from_y = static_cast<float>(tail.y);
        quad.corners[0] = {from_x + down, from_y - across, times(0, 0), u_, v_};
        quad.corners[1] = {x + down, y - across, times(1, 1), u_, v_};
        quad.corners[2] = {x - down, y + across, times(1, 1), u_, v_};
        quad.corners[3] = {from_x - down, from_y + across, times(0, 0), u_, v_};
        quads_.push_back(quad);
        return;
    }
    const bool cut = particle.shape == Particle::kPiece;
    const float cosine = std::cos(particle.turn) * half, sine = std::sin(particle.turn) * half, tall = cut ? particle.cut.tall : 1;
    // It shows its edge now and then, but never becomes a line.
    const float side = std::cos(particle.flips * static_cast<float>(particle.age)), over = std::copysign(0.35f + 0.65f * std::fabs(side), side);
    const float u = cut ? particle.cut.u : u_, v = cut ? particle.cut.v : v_;
    const float wide = cut ? particle.cut.wide : 0, high = cut ? particle.cut.high : 0;
    if (cut) quad.texture = particle.cut.texture;
    const auto put = [&](float below, uint32_t tone) {
        constexpr float kAround[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (int i = 0; i < 4; i++) {
            const float across = kAround[i][0] * over, down = kAround[i][1] * tall;
            quad.corners[i] = {x + across * cosine - down * sine, y + across * sine + down * cosine + below, tone,
                               u + wide * (kAround[i][0] + 1) / 2, v + high * (kAround[i][1] + 1) / 2};
        }
        quads_.push_back(quad);
    };
    if (cut ? particle.cut.thick : particle.light == Particle::kLit && particle.size > 0.9f) put(near * (cut ? 0.9f : 0.6f), times(0.5f, 1));
    put(0, times(1, 1));
}

void ParticleDrawing::add_piece(const Piece& piece) {
    Quad quad;
    quad.part = part_of(piece.depth.level, piece.depth.tall);
    quad.row = piece.points[0].y + piece.depth.row;
    quad.texture = plain_;
    for (int i = 0; i < 4; i++) {
        const Piece::Point& point = piece.points[i];
        const TiltedCamera::Point at = frame_->camera.project(point.x, point.y, point.z);
        quad.corners[i] = {static_cast<float>(at.x), static_cast<float>(at.y),
                           packed(point.colour * (kBright * point.strength), piece.covers * point.strength), u_, v_};
    }
    quads_.push_back(quad);
}

// --- Drawing ---------------------------------------------------------------------------------------------------------

void ParticleDrawing::use_shader(const Frame& frame) {
    graphics_.set_shader(shaders_[ShaderSet::kParticle]);
    put(graphics_, "Time", frame.time);
    put(graphics_, "Fine", 1 / std::max(frame.density.down, 1.0f));
}

void ParticleDrawing::draw_floor(const Frame& frame, int level, RoomModels::Which which) {
    const int first = first_part(level, which), last = last_part(level, which);
    bool begun = false;
    float z = 0;
    for (const FloorQuad& quad : floor_) {
        if (quad.part < first || quad.part > last) continue;
        if (!begun) {
            graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
            graphics_.set_matrix(Graphics::kWorld, {});
            graphics_.set_blend_factors(2, 6, 1, 2);
            use_shader(frame);
        }
        if (!begun || quad.z != z) graphics_.set_matrix(Graphics::kView, frame.camera.ground(quad.z));
        begun = true;
        z = quad.z;
        std::copy(quad.corners, quad.corners + 4, graphics_.quads(1, plain_));
    }
    if (begun) graphics_.set_shader(-1);
}

void ParticleDrawing::start(int level, RoomModels::Which which) {
    const int first = first_part(level, which), last = last_part(level, which);
    const auto part = [&](int number) { return quads_[static_cast<size_t>(number)].part; };
    at_ = static_cast<size_t>(std::find_if(order_.begin(), order_.end(), [&](int number) { return part(number) >= first; }) - order_.begin());
    end_ = static_cast<size_t>(std::find_if(order_.begin(), order_.end(), [&](int number) { return part(number) > last; }) - order_.begin());
}

double ParticleDrawing::next() const {
    return at_ < end_ ? static_cast<double>(quads_[static_cast<size_t>(order_[at_])].row) : std::numeric_limits<double>::infinity();
}

// All up to a row, but at least the next ones that stand close together.
void ParticleDrawing::draw(const Frame& frame, double until) {
    if (at_ >= end_) return;
    until = std::min(until, next() + kTogether);
    size_t last = at_;
    while (last < end_ && static_cast<double>(quads_[static_cast<size_t>(order_[last])].row) <= until) last++;
    const Area port = graphics_.port();
    graphics_.set_view(0, 0, static_cast<float>(frame.camera.width()), static_cast<float>(frame.camera.height()), port);
    graphics_.set_blend_factors(2, 6, 1, 2);
    // Smoke and light first, and sparks and splinters before them.
    for (const Kind kind : {kSoft, kPlain}) {
        bool begun = false;
        for (size_t i = at_; i < last; i++) {
            const Quad& quad = quads_[static_cast<size_t>(order_[i])];
            if (quad.kind != kind) continue;
            if (!begun && kind == kSoft) use_shader(frame);
            begun = true;
            std::copy(quad.corners, quad.corners + 4, graphics_.quads(1, quad.texture));
        }
        if (begun && kind == kSoft) graphics_.set_shader(-1);
    }
    at_ = last;
}

}  // namespace beyond
