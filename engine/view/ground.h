// What one walks on, on one floor of a room: which pixels of the flat picture are ground, of what kind (ground_styles.h), and the stones that
// lie there. ground_reader.h finds it in the tiles, ground_painter.h makes a surface of it, and ground_form.h its broad heights.
//
// Plain data, so all of that can be tested by itself.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "view/ground_styles.h"

namespace beyond {

// What has happened to a floor at a place, as whoever builds that floor says it (Hall::traces): the reason. ground_age.h and ground_litter.h lay what comes of it.
struct GroundTrace {
    enum Kind : uint8_t { kWet, kSoot, kSand, kDust, kLeaves, kRubble };
    Kind kind = kDust;
    float x = 0, y = 0;                  // its middle, in pixels of the room,
    float radius = 0;                    // about so far it goes,
    float much = 1;                      // and so thick it is there, from 0 to 1
    bool lower = false;                  // on the lower floor of a room that has two
};
struct LeafFall;

struct GroundPlan {
    // A stone as the game draws it: the middle of its pixels and their outline, in pixels of the room.
    struct Stone {
        static constexpr int kMost = 12;
        float x = 0, y = 0;
        uint32_t colour = 0;             // the mean one, red in the lowest byte
        uint8_t ground = GroundStyle::kNothing;
        bool covered = false;            // a path lies over it. Nobody sees it, but its neighbours end where it begins
        float buried = 0;            // how far it has sunk into the earth at the end of a street, from 0 to 1
        int corners = 0;
        float corner_x[kMost] = {}, corner_y[kMost] = {};
    };

    int columns = 0, rows = 0;           // tiles
    int number = 0;                      // tells rooms apart
    // Outdoors one pavement goes on from room to room, and a stone at the border lies in two of them. So what is rolled for a stone, and what changes softly,
    // goes by its place on the whole floor there: where this room begins on it, in pixels, and one number for all of them. Indoors `whole` is `number`.
    int left = 0, top = 0, whole = 0;
    bool goes_on = false;                // and one sees it go on in the next room. Then no spot ends at the edge of this one, and ripples go on as well
    bool is_outdoors = false;
    bool lower = false;
    float keeps = 0;                     // how deep feet sink into the softest of it (GroundStyle::keeps)
    GroundStyle::Carries carries;        // what the smoothest of it shows of what is above it
    // Where rain comes in through a window: the middle of the film below it, in pixels of the room, and how far that goes to each side
    struct Drip {
        float x = 0, y = 0, wide = 0, tall = 0;
    };
    std::vector<Drip> drips;
    std::vector<GroundTrace> traces;     // what else has happened there
#if defined(__3DS__)
    // Stores the drawn floor pixels in 64 KiB chunks (multiple of kTile = 8 so every 8-pixel tile
    // row stays contiguous) to avoid 1 MiB contiguous allocations on New 3DS.
    struct DrawnChunks {
        static constexpr size_t kChunk = 16384;  // 64 KiB
        std::vector<std::unique_ptr<uint32_t[]>> chunks;
        size_t total = 0;

        DrawnChunks() = default;
        DrawnChunks(DrawnChunks&&) noexcept = default;
        DrawnChunks& operator=(DrawnChunks&&) noexcept = default;
        DrawnChunks(const DrawnChunks& other) : total(other.total) {
            chunks.reserve(other.chunks.size());
            for (size_t i = 0; i < other.chunks.size(); ++i) {
                const size_t n = std::min(kChunk, total - i * kChunk);
                auto block = std::make_unique<uint32_t[]>(n);
                std::copy_n(other.chunks[i].get(), n, block.get());
                chunks.push_back(std::move(block));
            }
        }
        DrawnChunks& operator=(const DrawnChunks& other) {
            if (this != &other) *this = DrawnChunks(other);
            return *this;
        }
        bool empty() const { return total == 0; }
        size_t size() const { return total; }
        void clear() {
            std::vector<std::unique_ptr<uint32_t[]>>().swap(chunks);
            total = 0;
        }
        void assign(size_t count, uint32_t value) {
            clear();
            total = count;
            chunks.reserve((count + kChunk - 1) / kChunk);
            for (size_t pos = 0; pos < count; pos += kChunk) {
                const size_t n = std::min(kChunk, count - pos);
                auto block = std::make_unique<uint32_t[]>(n);
                std::fill_n(block.get(), n, value);
                chunks.push_back(std::move(block));
            }
        }
        void resize(size_t count) { assign(count, 0); }
        uint32_t& operator[](size_t index) { return chunks[index / kChunk][index % kChunk]; }
        const uint32_t& operator[](size_t index) const { return chunks[index / kChunk][index % kChunk]; }
        bool operator==(const DrawnChunks& other) const {
            if (total != other.total) return false;
            for (size_t i = 0; i < chunks.size(); ++i) {
                const size_t n = std::min(kChunk, total - i * kChunk);
                if (!std::equal(chunks[i].get(), chunks[i].get() + n, other.chunks[i].get())) return false;
            }
            return true;
        }
    };
    DrawnChunks drawn;                   // what the game draws, of every pixel, red in the lowest byte
#else
    std::vector<uint32_t> drawn;         // what the game draws, of every pixel, red in the lowest byte
#endif
    std::vector<uint8_t> grounds;        // and what that is: GroundStyle::Kind
    std::vector<uint32_t> upon;          // The blood and the bones that lie on it, as they are drawn, and thin paint. Empty: there is nothing
    std::vector<float> snow;             // and how high snow lies (ground_snow.h). Empty: there is none
    std::shared_ptr<const LeafFall> fall;  // and what has fallen from trees (leaf_fall.h). None: nothing has
    std::vector<Stone> stones;
    // The middle of the last row of a street, how it runs out into the open and half its width, in pixels (street_end.cpp).
    struct End {
        float x, y, right, down, half;
        float along(float at_x, float at_y) const { return (at_x - x) * right + (at_y - y) * down; }
        float across(float at_x, float at_y) const { return (at_y - y) * right - (at_x - x) * down; }
    };
    std::vector<End> ends;
    bool is_swept = false;              // Whoever sells or keeps something there has cleaned it: nothing small lies about, and no dust.
    std::vector<float> trodden;          // How far inside of a way that people have trodden every fourth pixel lies, one more in each row and one more row
                                         // (woodland.h). Empty: there is none that does not end where its tiles do
    // Of every kind of ground:
    struct Kind {
        bool is_there = false;           // whether there is any,
        uint8_t phase = 0;               // whether its pattern of two times two tiles begins in an odd column (1) and in an odd row (2),
        int darkest = 1 << 20, brightest = 0;  // and between which two numbers of bright_of() it is drawn
    };
    std::array<Kind, GroundStyle::kKinds> kinds{};
    // Of every tile:
    std::vector<uint8_t> bare;           // whether one sees nothing there but ground,
    std::vector<uint8_t> most;           // or at least more of it than of anything else,
    std::vector<uint8_t> fire;           // whether it is lava,
    std::vector<uint8_t> puddles;        // where water can soak into a rug. Empty if there is no such rug
    std::vector<uint8_t> rails;          // whether carts roll there,
    std::vector<uint8_t> drops;          // whether the last scales of a roof hang over nothing there,
    std::vector<uint8_t> hidden;         // and whether nobody sees it, below walls or another floor: nothing of it is read. Empty: there is none of it
    // Of every tile and of those around the room, `columns` + 2 in a row:
    std::vector<uint8_t> walls;          // whether a wall stands there. Doors are none
    std::vector<uint8_t> ways;           // whether one comes in there
    // Tiles to which one goes from there, as before a chest, and how much feet have worn the floor on the way: 1 is as much as from door to door
    struct Goal {
        int tile = 0;
        float treads = 1;
    };
    std::vector<Goal> goals;

    int width() const { return columns * 8; }
    int height() const { return rows * 8; }
    bool empty() const { return grounds.empty(); }
    uint8_t ground(int x, int y) const {
        return x < 0 || y < 0 || x >= width() || y >= height() ? uint8_t{GroundStyle::kNothing} : grounds[static_cast<size_t>(y * width() + x)];
    }
    // How black what lies there is below a torch
    float sooty() const {
        float much = 0;
        for (size_t kind = 0; kind < kinds.size(); kind++) much = kinds[kind].is_there ? std::max(much, style_of(static_cast<int>(kind)).sooty) : much;
        return much;
    }
    bool is_hidden(int column, int row) const { return !hidden.empty() && hidden[static_cast<size_t>(row * columns + column)]; }
    bool drops_at(int column, int row) const {
        return !drops.empty() && column >= 0 && row >= 0 && column < columns && row < rows && drops[static_cast<size_t>(row * columns + column)];
    }
    // Whether nobody sees any of these tiles
    bool hides(const std::vector<uint8_t>& tiles) const {
        for (size_t at = 0; at < tiles.size(); at++) {
            if (tiles[at] && (hidden.empty() || !hidden[at])) return false;
        }
        return true;
    }
    static int bright_of(uint32_t drawn) { return static_cast<int>((drawn & 255) * 3 + (drawn >> 8 & 255) * 6 + (drawn >> 16 & 255)); }
    GroundStyle::Sort sort(int x, int y) const { return style_of(ground(x, y)).sort; }
    uint32_t lies_at(int x, int y) const { return upon.empty() || x < 0 || y < 0 || x >= width() || y >= height() ? 0 : upon[static_cast<size_t>(y * width() + x)]; }
    size_t around(int column, int row) const { return static_cast<size_t>((row + 1) * (columns + 2) + column + 1); }
};

}  // namespace beyond
