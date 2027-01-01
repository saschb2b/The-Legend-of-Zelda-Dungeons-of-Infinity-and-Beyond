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
    // The projected width of a level floor changes linearly from one screen row to the next.
    float scale = 1, step = 0;
    float width_at(float y) const { return scale + step * y; }
    void aim(const TiltedCamera& camera);
    void project(int row, uint32_t* pixels);
    uint32_t line[kWidth]{};

    // One point for every four pixels. The two pictures of the room and everything between them keep their native size.
    uint32_t light[kDown][kAcross]{};
    void begin(int floor, bool night, bool dark, int lift, float flash = 0);
    void lamp(int x, int y, int radius, int red, int green, int blue);
    void shade(int x, int y, int width, int height, int amount);
    void edges();
    void illuminate(int row, uint32_t* pixels) const;
};

}  // namespace beyond

#if defined(__3DS__)
#include "view/room_cells.h"
#include "world/picture.h"

namespace beyond {

class RoomModels;
struct RoomModel;
class Things;
class Lighting;

class Miniature {
public:
    Miniature(World& world, Graphics& graphics, Picture& picture, RoomModels& rooms, Things& things, TiltedCamera& camera, Lighting& lighting);
    ~Miniature();
    Picture::Other part();

private:
    bool begin();
    bool take(Layer& layer, const Element& element);
    void tiles(Layer& layer, TileMapThing& tiles, int map);
    void lights(int room);
    void lamp(const Value* at, const Value* colour, int first, bool carried);
    float down(float y, float height = 0) const;
    float standing(float x, float y, bool low) const;
    void finish();
    void daylight();
    bool season(int map);
    void sun(int row, uint32_t* pixels) const;
    void shine(int row, uint32_t* pixels) const;
    void curtain(Layer& layer, const Element& element);
    void spot(float x, float y, float width, float height, uint32_t ink);
    void release();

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
    // The three broadest static maps. No other layer ties up a full surface.
    static constexpr int kCell = 6, kSlots = MiniatureLight::kHeight / kCell;
    struct Row {
        uint64_t live = 0;
        int number = -1;
        bool opaque = false;
    };
    struct Cached {
        int surface = 0, texture = 0, id = 0, frame = -1;
        float x = 0, y = 0;
        uint32_t version = 0;
        bool moving = false, solid = false;
        float first = 0, last = 0;
        Row rows[kSlots]{};
    };
    Cached floors_[3];
    bool scroll(TileMapThing& tiles, int map, Cached& cache, float x, float y, int first, int last, int start, int end);
    bool wet(int slot, int y, bool crown);
    void copy_rows(int map, const Cached& cache, int start, int end);
    int floor_ = -1, serial_ = -1;
    int blocks_[RoomTiles::kMaps + 1]{};
    std::vector<Vertex> corners_;
    static constexpr int kRows = 16;
    static_assert(MiniatureLight::kHeight % kRows == 0);
    uint32_t strip_[kRows][MiniatureLight::kWidth]{};
    int strip_page_ = 0, spot_ = 0;
    float left_ = 0, top_ = 0;
    bool finished_ = false, inside_ = false, dark_ = false, rain_ = false;
    struct Glow { float x, y, radius; uint32_t ink; };
    std::array<Glow, 16> glows_{};
    size_t count_ = 0;
    struct Beam {
        int x, top, sill, wide;
        int near_x, near_y, far_x, far_y;
        bool glass;
    };
    std::array<Beam, 12> beams_{};
    size_t openings_ = 0;
};

}  // namespace beyond
#endif
