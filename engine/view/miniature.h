// Fixed-camera HD-2D on the New 3DS. All coordinates here are pixels of the game's 256 by 224 camera.
// No script sees the projection, including the ones that make the map and the status display.
#pragma once

#include <array>
#include <cstdint>

namespace beyond {

class TiltedCamera;

struct MiniatureLight {
    static constexpr int kWidth = 256, kHeight = 224, kStep = 4;
    static constexpr int kAcross = kWidth / kStep, kDown = kHeight / kStep;
    static constexpr int kPad = 64, kPadCols = kPad / kStep;
    static constexpr int kTotalWidth = kWidth + 2 * kPad, kTotalAcross = kTotalWidth / kStep;
    // The projected width of a level floor changes linearly from one screen row to the next.
    float scale = 1, step = 0;
    float width_at(float y) const { return scale + step * y; }
    void aim(const TiltedCamera& camera);
    void project(int row, uint32_t* pixels);
    void project(int row, const uint32_t* source, int margin, uint32_t* output) const;
    uint32_t line[kWidth]{};

    // One point for every four pixels, plus side wings covering [-kPad, 0) and [kWidth, kWidth + kPad)
    // so both the unclipped tilted projection and the wide-screen margins share one continuous light field.
    uint32_t light[kDown][kAcross]{};
    uint32_t wings[2][kDown][kPadCols]{};
    uint32_t base_[kDown][kAcross]{};
    uint32_t base_wings_[2][kDown][kPadCols]{};
    int base_red_ = -1, base_green_ = -1, base_blue_ = -1;
    uint32_t cell(int row, int column) const;
    uint32_t& cell_mut(int row, int column);
    uint32_t sample(float x, float y) const;
    void begin(int floor, bool night, bool dark, int lift, float flash = 0, bool snows = false, bool house = false);
    void lamp(int x, int y, int radius, int red, int green, int blue);
    void shade(int x, int y, int width, int height, int amount);
    void edges();
    void illuminate(int row, uint32_t* pixels) const;
    void illuminate(int row, uint32_t* pixels, int margin) const;
};

}  // namespace beyond

#if defined(__3DS__)
#include <memory>
#include <vector>

#include "draw/matrix.h"
#include "view/level.h"
#include "view/room_cells.h"
#include "world/picture.h"

namespace beyond {

class RoomModels;
struct RoomModel;
class Things;
struct Placing;
class Lighting;

// A small rectangle of the room texture. Only its changed rows are sent to the chip when a passage changes.
struct PassagePicture {
    enum State { kWall, kOpen, kDim, kShut, kLocked, kStates };
    int id = -1;  // the castle breach has no ordinary door
    Area area;
    std::array<std::vector<uint32_t>, kStates> pixels;
    State shown = kWall;
};

class Miniature {
public:
    Miniature(World& world, Graphics& graphics, Picture& picture, RoomModels& rooms, Things& things, TiltedCamera& camera, Lighting& lighting);
    ~Miniature();
    bool begin();
    bool take(Layer& layer, const Element& element);
    void finish();
    bool crossing() const { return crossing_; }
    bool around(const Placing& place, const Rectangle& window);

private:
    struct Page {
        int index = -1, texture = 0, serial = -1;
        float left = 0, top = 0;
        int width = 0, rows = 0;
        bool dark = false, rain = false;
        std::vector<PassagePicture> passages;
        float strip_y[129]{};
        int strips = 0;
        float strip_top = 0, strip_scale = 0, strip_step = 0;
    };
    struct Preparation;
    void discard(Page& page);
    void clear_land();
    bool enter();
    void look_ahead();
    void pan(const Level::Room& place, float gone);
    int reveal() const;
    bool advance();
    void update(Page& page, const RoomModel& model);
    void background();
    void bands(Page& page);
    bool sides(const Page& page, const Placing& place, const Rectangle& window);
    bool in_view(double x, double y) const;
    void lights(int room);
    void lamp(const Value* at, const Value* colour, int first, bool carried);
    float down(float y, float height = 0) const;
    void land_point(double wx, double wy, double wz, float& pre_x, float& screen_y) const;
    float standing(float x, float y, bool low) const;
    void daylight();
    void sun(int row, uint32_t* pixels) const;
    void shine(int row, uint32_t* pixels) const;
    uint32_t haze(int row) const;
    void windows(int row, uint32_t* pixels, bool overlay) const;
    void curtain(Layer& layer, const Element& element);
    void spot(float x, float y, float width, float height, uint32_t ink);
    void draw_flame(float sx, float sy, float tall, int frame_idx, float scale_x, float scale_y, uint32_t tint);
    void release(bool flush = true);

    World& world_;
    Graphics& graphics_;
    Picture& picture_;
    RoomModels& rooms_;
    Things& things_;
    TiltedCamera& eye_;
    Lighting& lighting_;
    int64_t last_ = 0;
    const RoomModel* room_ = nullptr;
    MiniatureLight light_;
    const TileMapThing* maps_[RoomTiles::kMaps]{};
    int floor_ = -1, serial_ = -1;
    Page here_, beside_;
    std::unique_ptr<Preparation> preparation_;
    const RoomModel* arriving_ = nullptr;
    Matrix before_pan_;
    float seam_ = 0, lead_ = 0;
    int64_t ready_ = -1;
#if defined(__arm__)
    int64_t retry_after_ = 0;
    int deferred_room_ = -1;
#endif
    bool crossing_ = false, moved_ = false;
    int across_ = 0, along_ = 0;
    bool drawn_ = false;
    int fade_ = 0;
    static constexpr int kRows = 16;
    static_assert(MiniatureLight::kHeight % kRows == 0);
    uint32_t strip_[kRows][MiniatureLight::kTotalWidth]{};
    uint32_t out_strip_[kRows][MiniatureLight::kWidth]{};
    int strip_page_ = 0, spot_ = 0, flame_page_ = 0, margin_ = 0, wall_light_obj_ = -2;
    float left_ = 0, top_ = 0;
    bool finished_ = false, inside_ = false, dark_ = false, rain_ = false;
    struct Glow { float x, y, radius; uint32_t ink; };
    std::array<Glow, 16> glows_{};
    size_t count_ = 0;
    struct FlameSpot { float pre_x, y, tall; int seed; };
    std::array<FlameSpot, 24> flames_{};
    size_t flame_count_ = 0;
    struct Beam {
        int x, top, sill, wide;
        int near_x, near_y, far_x, far_y;
        uint8_t red, green, blue, style;
    };
    std::array<Beam, 12> beams_{};
    size_t openings_ = 0;
};

}  // namespace beyond
#endif
