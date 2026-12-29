// Draws a game of pool (pool_game.h): the cloth of its table with all that lies flat on it, the holes, the balls, and the cues of all who play. The rails and the legs of the table are a body
// like others (arcade_pub.h), so the cloth comes right before that, and the rest right after it. What somebody has in his hand comes after him.
//
// A ball is a square towards the eye, whose pixels find out what they show of it (pool_shaders.h). So nothing of it has corners, and it costs less than its shadow on the floor would.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/pool_game.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class PoolDrawing {
public:
    PoolDrawing(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}
    ~PoolDrawing();
    PoolDrawing(const PoolDrawing&) = delete;
    PoolDrawing& operator=(const PoolDrawing&) = delete;

    static constexpr double kLamp = 22;  // So high over the cloth hangs its lamp.
    static constexpr Colour kLight{1.10f, 0.94f, 0.68f};

    void begin(const Frame& frame);      // before a picture
    enum Side : uint8_t { kBefore, kAfter };
    bool has(const Stand& stand, Side side) const;
    // What belongs right before or after this thing. `mark`: Standing::mark_of
    void draw_at(const Frame& frame, const Stand& stand, Side side, float mark);

private:
    struct Rack {
        Vector middle;
        double wide = 0, there = 0;  // from its middle to its sides
        double turn = 0;             // 0: one of its corners is to the south
    };
    struct Part {
        int thing;               // the game's number
        Side side;
        bool is_round;
        uint32_t first, count;
    };
    void end_part(int thing, Side side, bool is_round);
    void lay(int what, const Vector& middle, double half_x, double half_y, const Colour& colour, float there, float own = 0);
    void lay_rack(int what, const Vector& middle, const Rack& rack, const Colour& colour);
    void lay_along(int what, const Vector& from, const Vector& to, double half_from, double half_to, const Colour& colour, float there, float own_from, float own_to);
    void lay_cloth(const PoolGame& pool);
    void lay_wood(const PoolGame& pool);
    void lay_tally(const PoolGame& pool);
    void add_balls(const PoolGame& pool);
    void add_ball(const PoolGame::Ball& ball, const Vector& at);
    void add_stick(int what, const Vector& from, const Vector& to, double half_from, double half_to, float own_from, float own_to, float there);
    void add_cue(int looks, const PoolGame::Line& line, double first, double last, float there = 1);
    void add_star(const Vector& at, double size, double much);
    static Rack rack_of(const PoolGame& pool);
    void use(const Frame& frame, bool is_round);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    std::vector<Corner> corners_;
    std::vector<Part> parts_;
    int mesh_ = 0;
    PoolGame::Line last_cue_;    // where the one of whoever has played last was
    int last_looks_ = 2;
    float seen_ = 0.1f;          // as wide as a pixel of the scene is on the cloth
};

}  // namespace beyond
