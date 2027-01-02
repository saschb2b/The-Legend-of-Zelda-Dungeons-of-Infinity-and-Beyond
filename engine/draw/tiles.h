// The tile maps of layers.
//
// A tile is one number, as scripts have it: its place in the tile set, 0 for none, and three bits that turn it.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

constexpr uint32_t kTileNumber = 0x7ffff, kTileMirrored = 1u << 28, kTileFlipped = 1u << 29, kTileTurned = 1u << 30;

// The pictures of all tiles. Drawing::find_tile_set gives them.
struct TileSet {
    int texture = 0;
    float tile_width = 0, tile_height = 0;     // in pixels
    float width = 0, height = 0;               // of a tile in the texture, which is 1 wide and 1 high
    float left = 0, top = 0;                   // of the first tile there
    float right_by = 0, down_by = 0;           // from tile to tile
    int columns = 1;
    int frames = 1;
    int64_t frame_length = 1;                  // microseconds
    const std::vector<uint32_t>* order = nullptr;  // at tile * frames + frame: which picture that is
    std::vector<bool> moving;                  // whether a tile has different pictures

    int frame_at(int64_t time) const {
        if (frames <= 1) return 0;
        const int64_t length = frame_length > 0 ? frame_length : 1;
        int64_t step = time / length;
        if (time < 0 && time % length != 0) step--;
        const int frame = static_cast<int>(step % frames);
        return frame < 0 ? frame + frames : frame;
    }
    // The texture's place for each corner of a tile, from the top left around it like Graphics::quads wants them. False for no tile.
    bool find(uint32_t tile, int frame, float u[4], float v[4]) const;
};

// Shows other tiles than those of a map: what `choose` answers for each, 0 for none. `version` has another value whenever the
// answers would be others.
struct TileChoice {
    const void* self = nullptr;
    uint32_t (*choose)(const void* self, int column, int row, uint32_t tile) = nullptr;
    uint32_t version = 0;
    bool operator==(const TileChoice& other) const { return self == other.self && choose == other.choose && version == other.version; }
};

class TileMap {
public:
    // `tiles` row by row, or nothing for an empty map. The Graphics and the set must outlive the map. Nothing touches OpenGL
    // before the first draw().
    TileMap(Graphics& graphics, const TileSet& set, int columns, int rows, std::vector<uint32_t> tiles = {});
    ~TileMap();
    TileMap(const TileMap&) = delete;
    TileMap& operator=(const TileMap&) = delete;

    const TileSet& set() const { return set_; }
    int columns() const { return columns_; }
    int rows() const { return rows_; }
    int get(int column, int row) const;  // -1 outside of the map
    void put(int column, int row, uint32_t tile);
    void fill(uint32_t tile);
    const std::vector<uint32_t>& tiles() const { return tiles_; }  // row by row
    uint32_t changes() const { return changes_; }                  // goes up with every tile that changes

    // Draws what the present view shows of it, with its upper left corner at x, y. `time` in microseconds moves the animated tiles.
    void draw(float x, float y, int64_t time, const TileChoice& choice = {});
#if defined(__3DS__)
    // Drops cached flat-mode tile vertex blocks when returning to the 3DS HD-2D room view.
    void clear_blocks();
#endif

private:
    // Tiles around a view whose vertices the graphics processor keeps. As long as the view stays inside, nothing has to be sent.
    struct Window {
        int block = 0;
        int left = 0, top = 0, right = 0, bottom = 0;  // columns and rows, right and bottom lie just past it
        float x = 0, y = 0;
        TileChoice choice;
        int frame = 0;
        bool moving = false;     // holds animated tiles
        bool outdated = true;
        uint32_t used = 0;       // goes up from drawing to drawing
    };
    void build(Window& window);

    Graphics& graphics_;
    const TileSet& set_;
    int columns_, rows_;
    std::vector<uint32_t> tiles_;
    std::vector<Window> windows_ = std::vector<Window>(6);  // for several views, and for some that make another choice. There are more if all are in use
    uint32_t draws_ = 0;
    uint32_t changes_ = 0;
    std::vector<Vertex> vertices_;
};

}  // namespace beyond
