// Draws particles (particles.h) and what else flies through the air of a room, between the things that stand there, many with one call.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/particles.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class Water;
struct RoomSlide;

class ParticleDrawing {
public:
    ParticleDrawing(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    // A piece of something longer, like the trail of a sword: its corners in the room, each with its colour and how bright it is.
    struct Piece {
        struct Point {
            float x = 0, y = 0, z = 0;
            Colour colour;
            float strength = 1;
            float u = 0, v = 0;  // for the shader of what runs
        };
        Point points[4];
        Particle::Depth depth;
        float covers = 0;  // how much of what is behind it is not seen. 0 is light alone
        bool runs = false;  // sand or dust in a thread (threads.h), which has a shader of its own
        bool is_side = false;  // of a body that is closed: one only sees it from outside
    };
    static constexpr double kSandBeats = 2, kDustBeats = 0.75;  // of such a thread in a step

    // Before a picture: finds out where everything is in it, and in which light. `shown` are particles, too, but only of this picture.
    void begin(const Frame& frame, const std::vector<Particle>& particles, const std::vector<Particle>& shown, const std::vector<Piece>& pieces, const Water* water = nullptr,
               const RoomSlide* slide = nullptr, bool arriving = false);

    // On the floor of a level, under all that stands there.
    void draw_floor(const Frame& frame, int level, RoomModels::Which which);
    // Then those in the air of the same level, a part at a time: `next` is the row of the next one, or infinity.
    void start(int level, RoomModels::Which which);
    double next() const;
    void draw(const Frame& frame, double until);

private:
    enum Kind : uint8_t { kSoft, kHard, kRunning, kPlain, kSign };  // plain ones are drawn without a shader, and threads and signs with their own
    struct Quad {
        int part = 0;      // of the picture, see part_of
        float row = 0;
        Kind kind = kPlain;
        float far = 0;     // from an eye that goes around the player, for which `row` is the way back from there
        bool lies = false; // the part of one that the floor would hide from that eye
        float floor = 0;   // and how high that is
        Vertex corners[4];
    };
    struct FloorQuad {
        int part = 0;
        float z = 0;
        Vertex corners[4];
    };
    static int part_of(int level, bool tall) { return level * 2 + (tall && level <= kLevelAboveLower ? 1 : 0); }
    static int first_part(int level, RoomModels::Which which) { return level * 2 + (which == RoomModels::kTall ? 1 : 0); }
    static int last_part(int level, RoomModels::Which which) { return level * 2 + (which == RoomModels::kPlain ? 0 : 1); }

    void add(const Particle& particle);
    void add_piece(const Piece& piece);
    void add_soft(const Particle& particle, float x, float y, float size, uint32_t colour);
    void add_sign(const Particle& particle, float x, float y, float near, uint32_t colour);
    void add_turning(const Particle& particle, float x, float y, float near, uint32_t colour);
    void add_streak(const Particle& particle, float x, float y, float half, uint32_t colour);
    void add_shade(const Particle& particle);
    Quad& add_quad(const Particle& particle, Kind kind);
    void lay_down(const Particle& particle);
    uint32_t colour_of(const Particle& particle, float part) const;
    void find_players();
    float lets_him_be_seen(const Particle& particle, float x, float y, float half) const;
    static uint32_t packed(const Colour& colour, float alpha);
    void use_shader(const Frame& frame, Kind kind);
    void draw_lying(const Frame& frame, Kind kind, size_t last);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const Frame* frame_ = nullptr;   // while begin() runs
    struct Player {
        float x = 0, y = 0, half = 0;  // in the picture
        double row = 0, far = 0;
    };
    std::vector<Player> players_;    // those who are there
    float far_ = 0;                  // of the one that is added now
    int plain_ = 0;                  // the texture with a white pixel, and where that is
    float u_ = 0, v_ = 0;
    std::vector<Quad> quads_;
    std::vector<int> order_;         // of these
    std::vector<FloorQuad> floor_;
    size_t at_ = 0, end_ = 0;        // the present part in order_
};

}  // namespace beyond
