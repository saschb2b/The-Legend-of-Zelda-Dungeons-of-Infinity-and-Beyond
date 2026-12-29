#include "view/particle_drawing.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/figure_light.h"
#include "view/afloat.h"
#include "view/gleam.h"
#include "view/in_depth.h"
#include "view/room_slide.h"
#include "view/shader_tools.h"
#include "view/stage.h"
#include "view/water.h"

namespace beyond {

namespace {

constexpr float kAside = 40;      // so far beside the picture nothing is drawn any more
constexpr double kTogether = 6;   // rows. What is no further apart is drawn at once
constexpr float kShapes = 16;     // that the shader can tell apart,
constexpr int kStreak = 13;       // and one of them
constexpr float kBright = 0.8f;   // what the scene keeps of a colour, see shown() in shaders.h

// Light goes through smoke, so it takes less of its colour.
Colour calmed(const Colour& light) {
    const float grey = std::min(light.red * 0.30f + light.green * 0.59f + light.blue * 0.11f, 1.15f);
    return light * 0.35f + Colour{grey, grey, grey} * 0.65f;
}

// From 0 to 1, what the shader has to know about it besides its size: how far it has turned, burnt away or grown, whether it glows, or how old it is.
float state_of(const Particle& particle) {
    const float turns = particle.turn / 6.2832f;
    switch (particle.shape) {
        case Particle::kStone: return turns - std::floor(turns);
        case Particle::kBlaze:
        case Particle::kIce: return std::clamp(particle.torn, 0.0f, 1.0f);
        case Particle::kGrain: return particle.light == Particle::kBurns ? 1.0f : 0.0f;
        case Particle::kFire: {
            if (particle.torn < 0) return std::min(-particle.torn, 1.0f);
            const float before = std::max(particle.torn - 1, 0.0f), all = particle.torn > 0 ? std::min(particle.torn, 1.0f) : 1;
            return std::clamp(before + (all - before) * particle.part(), 0.0f, 1.0f);
        }
        case Particle::kStar:
        case Particle::kOrb:
        case Particle::kBurst: return std::clamp(particle.torn, 0.0f, 1.0f);
        case Particle::kGlint: return particle.torn > 0 ? std::min(particle.torn, 1.0f) : Gleam::rays(particle.part());
        case Particle::kHoop: return particle.torn < 0 ? 0.0f : std::clamp(particle.torn + (1 - particle.torn) * particle.part(), 0.0f, 1.0f);
        default: return std::clamp(particle.part(), 0.0f, 1.0f);
    }
}

}  // namespace

uint32_t ParticleDrawing::packed(const Colour& colour, float alpha) {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | part(alpha) << 24;
}

// In the light of the room, as the canvas wants it, and so much of it.
uint32_t ParticleDrawing::colour_of(const Particle& particle, float part) const {
    Colour colour = particle.tint();
    float strength = particle.strength * part;
    if (particle.light == Particle::kLit) {
        constexpr float kShade = 0.25f;
        Colour light = light_on(frame_->lighting, frame_->camera, particle.x, particle.y, particle.z, kShade).on_all_sides();
        if (particle.shape == Particle::kPuff) light = calmed(light);
        if (particle.shape == Particle::kOrb) light = {std::min(light.red, 1.0f), std::min(light.green, 1.0f), std::min(light.blue, 1.0f)};  // or its rim would be white, too
        light = light * frame_->lighting.shown_at(particle.x, particle.y);
        colour = {colour.red * light.red, colour.green * light.green, colour.blue * light.blue};
    } else if (particle.dims) {
        strength *= frame_->lighting.shown_at(particle.x, particle.y);
    }
    return packed(colour * kBright, particle.there() * strength * frame_->lighting.there_at(particle.x, particle.y));
}

void ParticleDrawing::begin(const Frame& frame, const std::vector<Particle>& particles, const std::vector<Particle>& shown,
                            const std::vector<Piece>& pieces, const Water* water, const RoomSlide* slide, bool arriving) {
    frame_ = &frame;
    const Graphics::Plain plain = graphics_.plain();
    plain_ = plain.texture;
    u_ = plain.u;
    v_ = plain.v;
    quads_.clear();
    floor_.clear();
    find_players();
    const auto here = [&](const auto& at) { return !slide || slide->enters(at.x, at.y) == arriving; };
    for (const Particle& particle : particles) {
        if (particle.age > 0 && here(particle) && !(water && water->carries(particle))) add(particle);
    }
    for (const Particle& particle : shown) if (here(particle)) add(particle);
    for (const Particle& particle : frame.stage.sparks) if (here(particle)) add(particle);
    for (const Piece& piece : pieces) if (here(piece.points[0])) add_piece(piece);
    order_.resize(quads_.size());
    for (size_t i = 0; i < order_.size(); i++) order_[i] = static_cast<int>(i);
    std::stable_sort(order_.begin(), order_.end(), [&](int a, int b) {
        const Quad &one = quads_[static_cast<size_t>(a)], &other = quads_[static_cast<size_t>(b)];
        return one.part != other.part ? one.part < other.part : one.row < other.row;
    });
    frame_ = nullptr;
    at_ = end_ = 0;
}

void ParticleDrawing::find_players() {
    constexpr double kMiddle = 9;  // so high over his feet that is
    constexpr float kHalf = 11;
    players_.clear();
    for (const Stand& stand : frame_->stands) {
        if (!stand.type->hero || find_hero(frame_->stands, stand.hero) != &stand) continue;
        const TiltedCamera::Point at = frame_->camera.project(stand.middle, stand.spot.y, stand.spot.z + kMiddle);
        players_.push_back({static_cast<float>(at.x), static_cast<float>(at.y), kHalf * static_cast<float>(at.size), stand.spot.y, frame_->camera.far_of(stand.middle, stand.spot.y, stand.spot.z + kMiddle)});
    }
}

// Smoke and dust hang in the air for longer than the game's own drawings of them. Before the player they are thin, or he would be lost there.
float ParticleDrawing::lets_him_be_seen(const Particle& particle, float x, float y, float half) const {
    constexpr float kLeft = 0.3f;
    if (particle.shape != Particle::kPuff || particle.light != Particle::kLit) return 1;
    float least = 1;
    for (const Player& player : players_) {
        if (frame_->camera.is_around() ? static_cast<double>(far_) >= player.far : particle.y + particle.depth.row <= player.row) continue;
        const float far = std::hypot(x - player.x, y - player.y) / (half + player.half);
        least = std::min(least, kLeft + (1 - kLeft) * softly(std::clamp((far - 0.45f) / 0.65f, 0.0f, 1.0f)));
    }
    return least;
}

// What one is, for the shader (particle_shaders.h).
void ParticleDrawing::add_soft(const Particle& particle, float x, float y, float size, uint32_t colour) {
    constexpr int kNone = -1;  // signs have a shader of their own
    constexpr int kCode[Particle::kShapes] = {11, 10, 8, 0, 1, 2, 9, 15, 3, 4, kStreak, 6, kNone, kNone, kNone, kNone, kNone, kNone, 5, 3, 12};
    constexpr int kMote = 14;
    const bool on_floor = particle.shape >= Particle::kRing;
    const int code = particle.shape == Particle::kGrain && particle.light == Particle::kShines ? kMote : kCode[particle.shape];
    const float eighths = std::round(std::clamp(particle.size, 0.125f, 120.0f) * 8), state = std::round(state_of(particle) * 255);
    const float u = 2 * (static_cast<float>(code) + kShapes * state), v = 2 * (static_cast<float>(particle.seed % 64) + 64 * eighths);
    const Vertex corners[4] = {{x - size, y - size, colour, u, v}, {x + size, y - size, colour, u + 1, v},
                               {x + size, y + size, colour, u + 1, v + 1}, {x - size, y + size, colour, u, v + 1}};
    if (on_floor) {
        FloorQuad& quad = floor_.emplace_back();
        quad.part = part_of(particle.depth.level, particle.depth.tall);
        quad.z = particle.z;
        std::copy(corners, corners + 4, quad.corners);
        return;
    }
    std::copy(corners, corners + 4, add_quad(particle, particle.shape <= Particle::kStone ? kHard : kSoft).corners);
    if (quads_.back().kind == kSoft) lay_down(particle);
}

// All of it is as far away as its middle, so that the floor before it hides its lower end from an eye that looks along that. What is large or low down, like
// the light of a bomb, would be cut off there in a straight line. In the game's view it lies over the floor, and that part of it does so here, too.
void ParticleDrawing::lay_down(const Particle& particle) {
    constexpr float kLeast = 1;    // pixels of the picture
    constexpr float kInFloor = 16;  // So far down the middle of one may be. What is deeper is in a pit, and has another floor.
    const TiltedCamera& camera = frame_->camera;
    if (!camera.is_around()) return;
    const TiltedCamera::Point middle = camera.project(particle.x, particle.y, particle.z);
    const float floor = particle.depth.low ? kLowerFloor : 0;
    const float high = particle.z - floor < -kInFloor ? 0 : particle.z - floor;
    Quad lower = quads_.back();
    const float top = lower.corners[0].y, bottom = lower.corners[2].y;
    const float foot = std::max(static_cast<float>(middle.y + static_cast<double>(high) * middle.size / std::max(camera.sine(), 0.1)), top);
    if (foot > bottom - kLeast || camera.eye().z < floor + 1) return;
    const float v = lower.corners[0].v + (foot - top) / (bottom - top);
    for (int i = 0; i < 2; i++) {
        Vertex &above = lower.corners[i], &below = quads_.back().corners[3 - i];
        above.y = below.y = foot;
        above.v = below.v = v;
    }
    lower.lies = true;
    lower.floor = floor;
    quads_.push_back(lower);
}

// The same for a sign (sign_shaders.h).
void ParticleDrawing::add_sign(const Particle& particle, float x, float y, float near, uint32_t colour) {
    constexpr float kAir = 2;  // around it, in pixels
    const float turns = particle.turn / 6.2832f, eighths = std::round(std::clamp(particle.size, 0.125f, 120.0f) * 8), size = (eighths / 8 + kAir) * near;
    float turned = std::floor((turns - std::floor(turns)) * 64);
    if (particle.shape == Particle::kHoop) turned = static_cast<float>(particle.seed % 64);
    if (particle.shape == Particle::kOrb) turned = particle.light == Particle::kLit ? 1 : 0;  // whether it is water
    const float u = 2 * (static_cast<float>(particle.shape - Particle::kStar) + kShapes * std::round(state_of(particle) * 255)), v = 2 * (turned + 64 * eighths);
    const Vertex corners[4] = {{x - size, y - size, colour, u, v}, {x + size, y - size, colour, u + 1, v},
                               {x + size, y + size, colour, u + 1, v + 1}, {x - size, y + size, colour, u, v + 1}};
    std::copy(corners, corners + 4, add_quad(particle, kSign).corners);
    lay_down(particle);
}

ParticleDrawing::Quad& ParticleDrawing::add_quad(const Particle& particle, Kind kind) {
    Quad& quad = quads_.emplace_back();
    const bool is_around = frame_->camera.is_around();
    quad.part = is_around ? 0 : part_of(particle.depth.level, particle.depth.tall);
    quad.row = is_around ? -far_ : particle.y + particle.depth.row;
    quad.kind = kind;
    quad.far = far_;
    return quad;
}

// Its shadow, which is wider and fainter the higher it flies.
void ParticleDrawing::add_shade(const Particle& particle) {
    constexpr float kShade = 7, kSlant = 0.22f, kFar = 34;
    const float high = particle.z - particle.under;
    if (high < -1 || high > kFar) return;
    const float size = particle.size * 1.05f + 0.3f + high * 0.03f, x = particle.x + high * kSlant, y = particle.y + particle.size * 0.35f;
    const float near = 1 - high / kFar;
    const uint32_t colour = packed({}, particle.there() * particle.shades * near * near);
    const float wet = particle.shape == Particle::kPool ? static_cast<float>(particle.seed) : 0;
    const float u = 2 * kShade, v = 2 * (64 * std::round(size * 8) + wet);
    FloorQuad& quad = floor_.emplace_back();
    quad.part = part_of(particle.depth.on_floor(), particle.depth.tall);
    quad.z = particle.under + 0.3f;
    const float wide = size + 1;
    const Vertex corners[4] = {{x - wide, y - wide, colour, u, v}, {x + wide, y - wide, colour, u + 1, v}, {x + wide, y + wide, colour, u + 1, v + 1}, {x - wide, y + wide, colour, u, v + 1}};
    std::copy(corners, corners + 4, quad.corners);
}

// What turns with its tip, and over its length. Then the other side of it is seen: a leaf is pale there, and a shard dark. A leaf that
// passes close to the eye is not sharp.
void ParticleDrawing::add_turning(const Particle& particle, float x, float y, float near, uint32_t colour) {
    constexpr float kSharp = 1.12f, kBlurs = 1.1f, kNarrowest = 0.3f, kLying = 0.92f, kHalf = 128;
    const bool is_leaf = particle.shape == Particle::kLeaf;
    const float turned = particle.over();
    const float over = particle.rests ? std::copysign(kLying, turned) : turned;
    const float half = particle.size * near, size = half + near, narrow = std::max(std::fabs(over), kNarrowest);
    const bool is_around = frame_->camera.is_around();
    // An eye behind the player looks along the floor, and has a lens for what is not sharp.
    const float flat = is_around && particle.rests ? std::max(1.3f * static_cast<float>(frame_->camera.cosine()), 0.25f) : 1;
    const float cosine = std::cos(particle.turn) * size, sine = std::sin(particle.turn) * size, turns = particle.turn / 6.2832f;
    const float blur = is_around ? 0 : std::round(std::clamp((near - kSharp) * kBlurs, 0.0f, 1.0f) * (kHalf - 1));
    const float state = (is_leaf ? blur : std::floor((turns - std::floor(turns)) * kHalf)) + (over < 0 ? kHalf : 0);
    const float eighths = std::round(std::clamp(particle.size, 0.125f, 120.0f) * 8);
    const float u = 2 * ((is_leaf ? 6.0f : 10.0f) + kShapes * state), v = 2 * (static_cast<float>(particle.seed % 64) + 64 * eighths);
    Quad& quad = add_quad(particle, is_leaf ? kSoft : kHard);
    constexpr float kAround[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (int i = 0; i < 4; i++) {
        const float across = kAround[i][0], down = kAround[i][1] * narrow;
        // Added up like this for the game's own view, whose pictures stay the same to the last bit.
        const float row = is_around ? y + (across * sine + down * cosine) * flat : y + across * sine + down * cosine;
        quad.corners[i] = {x + across * cosine - down * sine, row, colour,
                           u + (kAround[i][0] + 1) / 2, v + (kAround[i][1] + 1) / 2};
    }
    if (!is_around) return;
    // It is upright for that eye, and would be half in the floor on which it lies.
    float lowest = 0;
    for (const Vertex& corner : quad.corners) lowest = std::max(lowest, corner.y - y);
    const float lifted = std::max(lowest - std::max(particle.z - particle.under, 0.0f) * near, 0.0f);
    for (Vertex& corner : quad.corners) corner.y -= lifted;
}

// Its tail is where it was some steps ago, and there it ends in nothing. One that hardly moves is round.
void ParticleDrawing::add_streak(const Particle& particle, float x, float y, float half, uint32_t colour) {
    constexpr float kSteps = 2.4f, kSoftEdge = 0.6f, kCovers = 255;
    const TiltedCamera::Point from = frame_->camera.project(particle.x - particle.across * kSteps, particle.y - particle.down * kSteps, particle.z - particle.up * kSteps);
    const float wide = half + kSoftEdge, behind_x = x - static_cast<float>(from.x), behind_y = y - static_cast<float>(from.y), length = std::hypot(behind_x, behind_y);
    const float across = length > 0.01f ? behind_x / length : 1, down = length > 0.01f ? behind_y / length : 0;
    const float tail = std::max(length, wide), far = std::min((tail + wide) / wide, 15.0f);
    const float u = 2 * (kStreak + (particle.light == Particle::kShines ? 0 : kShapes * kCovers)), v = 2 * (std::round(far * 4) + 64 * 8);
    const auto corner = [&](float along, float side, float right, float below) {
        return Vertex{x + across * along - down * side, y + down * along + across * side, colour, u + right, v + below};
    };
    Quad& quad = add_quad(particle, kHard);
    quad.corners[0] = corner(-tail, -wide, 0, 0);
    quad.corners[1] = corner(wide, -wide, 1, 0);
    quad.corners[2] = corner(wide, wide, 1, 1);
    quad.corners[3] = corner(-tail, wide, 0, 1);
}

void ParticleDrawing::add(const Particle& particle) {
    const TiltedCamera& camera = frame_->camera;
    const TiltedCamera::Point at = camera.project(particle.x, particle.y, particle.z);
    const float x = static_cast<float>(at.x), y = static_cast<float>(at.y), near = static_cast<float>(at.size), half = particle.size * near;
    const float aside = kAside + half;
    // A light in the air is not cut in two by a side that it touches: all of it is before that.
    const float before = particle.light == Particle::kShines ? std::min(particle.size, 3.0f) : 0;
    far_ = camera.is_around() ? static_cast<float>(camera.far_of(particle.x, particle.y, particle.z)) - before : 0;
    if (camera.is_around() && static_cast<double>(far_) < Afloat::kNearest) return;
    if (x < -aside || y < -aside || x > static_cast<float>(camera.width()) + aside || y > static_cast<float>(camera.height()) + aside) return;
    const uint32_t colour = colour_of(particle, lets_him_be_seen(particle, x, y, half) * (camera.is_around() ? Afloat::there(static_cast<double>(far_)) : 1));
    if (colour >> 24 == 0) return;
    if (particle.shades > 0) add_shade(particle);
    if (particle.shape >= Particle::kRing) {
        add_soft(particle, particle.x, particle.y, particle.size + 1, colour);
        return;
    }
    if (particle.shape >= Particle::kStar) return add_sign(particle, x, y, near, colour);
    if (particle.shape == Particle::kLeaf || particle.shape == Particle::kShard) return add_turning(particle, x, y, near, colour);
    if (particle.shape == Particle::kStreak) return add_streak(particle, x, y, half, colour);
    add_soft(particle, x, y, half + near, colour);
}

void ParticleDrawing::add_piece(const Piece& piece) {
    Quad quad;
    quad.part = part_of(piece.depth.level, piece.depth.tall);
    quad.row = piece.points[0].y + piece.depth.row;
    if (frame_->camera.is_around()) {
        double near = 1e9, sum = 0;
        for (const Piece::Point& point : piece.points) {
            const double far = frame_->camera.far_of(point.x, point.y, point.z);
            near = std::min(near, far);
            sum += far / 4;
        }
        if (near < Afloat::kNearest) return;
        quad.part = 0;
        quad.far = static_cast<float>(sum);
        quad.row = -quad.far;
    }
    if (piece.runs) quad.kind = kRunning;
    for (int i = 0; i < 4; i++) {
        const Piece::Point& point = piece.points[i];
        const TiltedCamera::Point at = frame_->camera.project(point.x, point.y, point.z);
        const uint32_t colour = piece.runs ? packed(point.colour * kBright, point.strength) : packed(point.colour * (kBright * point.strength), piece.covers * point.strength);
        quad.corners[i] = {static_cast<float>(at.x), static_cast<float>(at.y), colour, piece.runs ? point.u : u_, piece.runs ? point.v : v_};
    }
    const Vertex (&at)[4] = quad.corners;
    if (piece.is_side && (at[2].x - at[0].x) * (at[3].y - at[1].y) <= (at[3].x - at[1].x) * (at[2].y - at[0].y)) return;
    quads_.push_back(quad);
}

// --- Drawing ---------------------------------------------------------------------------------------------------------

void ParticleDrawing::use_shader(const Frame& frame, Kind kind) {
    constexpr double kAnew = 64;  // beats, after which every thread begins anew (thread_shaders.h)
    graphics_.set_shader(shaders_[kind == kSign ? ShaderSet::kSign : kind == kRunning ? ShaderSet::kThread : ShaderSet::kParticle]);
    put(graphics_, "Time", frame.time);
    if (kind == kRunning) put(graphics_, "Beat", {static_cast<float>(std::fmod(frame.time * kSandBeats, kAnew)), static_cast<float>(std::fmod(frame.time * kDustBeats, kAnew))});
    put(graphics_, "Fine", 1 / std::max(frame.density.down, 1.0f));
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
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
            use_shader(frame, kSoft);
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
    // As near as the nearest of them. Further away the floor would hide more of one than what is laid down on that (lay_down).
    if (frame.camera.is_around()) Afloat::put(graphics_, static_cast<double>(quads_[static_cast<size_t>(order_[last - 1])].far));
    graphics_.set_blend_factors(2, 6, 1, 2);
    // Smoke and light first, sparks and splinters before them, and the signs of what happens there before all.
    for (const Kind kind : {kSoft, kHard, kRunning, kPlain, kSign}) {
        bool begun = false;
        for (size_t i = at_; i < last; i++) {
            const Quad& quad = quads_[static_cast<size_t>(order_[i])];
            if (quad.kind != kind || quad.lies || (kind == kPlain && frame.kinds)) continue;
            if (!begun && kind != kPlain) use_shader(frame, kind);
            begun = true;
            std::copy(quad.corners, quad.corners + 4, graphics_.quads(1, plain_));
        }
        if (begun && kind != kPlain) graphics_.set_shader(-1);
        if (frame.camera.is_around()) draw_lying(frame, kind, last);
    }
    at_ = last;
}

void ParticleDrawing::draw_lying(const Frame& frame, Kind kind, size_t last) {
    const Matrix before = graphics_.matrix(Graphics::kProjection);
    const InDepth lies(graphics_, kLyingOn);
    bool begun = false;
    float floor = 0;
    for (size_t i = at_; i < last; i++) {
        const Quad& quad = quads_[static_cast<size_t>(order_[i])];
        if (quad.kind != kind || !quad.lies) continue;
        if (!begun) use_shader(frame, kind);
        if (!begun || quad.floor != floor) Afloat::put_on_floor(graphics_, frame.camera, static_cast<double>(quad.floor));
        begun = true;
        floor = quad.floor;
        std::copy(quad.corners, quad.corners + 4, graphics_.quads(1, plain_));
    }
    if (!begun) return;
    graphics_.set_shader(-1);
    graphics_.set_matrix(Graphics::kProjection, before);
}

}  // namespace beyond
