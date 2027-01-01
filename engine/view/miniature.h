// Fixed-camera HD-2D on the New 3DS. All coordinates here are pixels of the game's 256 by 224 camera.
// No script sees the projection, including the ones that make the map and the status display.
#pragma once

#include <array>
#include <cstdint>

namespace beyond {

struct MiniatureLight {
    static constexpr int kWidth = 256, kHeight = 224, kStep = 4;
    static constexpr int kAcross = kWidth / kStep, kDown = kHeight / kStep;
    static constexpr float kPitch = 7.0f / 8;
    static constexpr int kInset = 14, kLower = 5, kWall = 9;
    static constexpr float down(float y, float height = 0) { return kInset + y * kPitch - height; }

    // One point for every four pixels. The two pictures of the room and everything between them keep their native size.
    uint32_t light[kDown][kAcross]{};
    void begin(int floor, bool night, bool dark, int lift);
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
class Things;

class Miniature {
public:
    Miniature(World& world, Graphics& graphics, Picture& picture, const RoomModels& rooms, Things& things);
    ~Miniature();
    Picture::Other part();

private:
    bool begin();
    bool take(Layer& layer, const Element& element);
    void tiles(Layer& layer, TileMapThing& tiles, int map);
    void lights(int room);
    void lamp(const Value* at, const Value* colour, int first, bool carried);
    void finish();
    void spot(float x, float y, float width, float height, uint32_t ink);
    void release();

    World& world_;
    Graphics& graphics_;
    Picture& picture_;
    const RoomModels& rooms_;
    Things& things_;
    MiniatureLight light_;
    const TileMapThing* maps_[RoomTiles::kMaps]{};
    // The three broadest static maps. No other layer ties up a full surface.
    struct Cached {
        int surface = 0, texture = 0, id = 0, frame = -1;
        float x = 0, y = 0;
        uint32_t version = 0;
        bool moving = false;
    };
    Cached floors_[3];
    int floor_ = -1;
    int blocks_[RoomTiles::kMaps + 1]{};
    std::vector<Vertex> corners_;
    static constexpr int kRows = 16;
    static_assert(MiniatureLight::kHeight % kRows == 0);
    uint32_t strip_[kRows][MiniatureLight::kWidth]{};
    int strip_page_ = 0, spot_ = 0;
    float left_ = 0, top_ = 0;
    bool finished_ = false, inside_ = false, dark_ = false;
    struct Glow { float x, y, radius; uint32_t ink; };
    std::array<Glow, 16> glows_{};
    size_t count_ = 0;
};

}  // namespace beyond
#endif
