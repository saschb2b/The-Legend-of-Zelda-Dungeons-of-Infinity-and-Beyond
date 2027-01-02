// The black lines that the drawings of the game have around everything and between its parts.
//
// They stand for shade, which this view has of its own, and nothing in a world with light has a black line around it. So every pixel of one gets
// the colour of what it belongs to, and the skin (skin_painter.h) has a thin groove there in a darker tone of that. What is dark by itself, like a
// hole, keeps its colour, and so does what must be read (skin_hands.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#if defined(__3DS__)
#include <algorithm>
#include <memory>
#endif
#include <cstddef>
#include <cstdint>
#include <vector>

namespace beyond {

#if defined(__3DS__)
// Stores RoomPicture pixels in 32-row bands (multiple of kTile = 8, <= 66 KiB at stride=528)
// so New 3DS avoids >1 MiB contiguous buffers while keeping every 8x8 tile contiguous inside one band.
struct ColourBands {
    static constexpr size_t kBand = 32;
    std::vector<std::unique_ptr<uint32_t[]>> bands;
    size_t stride = 0, rows = 0, total = 0;

    size_t size() const { return total; }
    bool empty() const { return total == 0; }
    void clear() {
        std::vector<std::unique_ptr<uint32_t[]>>().swap(bands);
        stride = rows = total = 0;
    }
    void assign_rows(size_t w, size_t h, uint32_t value) {
        clear();
        stride = w;
        rows = h;
        total = w * h;
        bands.reserve((h + kBand - 1) / kBand);
        for (size_t y = 0; y < h; y += kBand) {
            const size_t n = std::min<size_t>(kBand, h - y) * w;
            auto block = std::make_unique<uint32_t[]>(n);
            std::fill_n(block.get(), n, value);
            bands.push_back(std::move(block));
        }
    }
    uint32_t* row(size_t y) { return bands[y / kBand].get() + (y % kBand) * stride; }
    const uint32_t* row(size_t y) const { return bands[y / kBand].get() + (y % kBand) * stride; }
    uint32_t& operator[](size_t index) { return row(index / stride)[index % stride]; }
    const uint32_t& operator[](size_t index) const { return row(index / stride)[index % stride]; }
};

// Stores RoomPicture/Outlines byte planes in 64-row bands (8 * kTile, <= 33 KiB at stride=528)
// so New 3DS avoids >256 KiB contiguous allocations while keeping every 8x8 tile contiguous inside one band.
struct ByteBands {
    static constexpr size_t kBand = 64;
    std::vector<std::unique_ptr<uint8_t[]>> bands;
    size_t stride = 0, rows = 0, total = 0;

    size_t size() const { return total; }
    bool empty() const { return total == 0; }
    void clear() {
        std::vector<std::unique_ptr<uint8_t[]>>().swap(bands);
        stride = rows = total = 0;
    }
    void assign_rows(size_t w, size_t h, uint8_t value) {
        clear();
        stride = w;
        rows = h;
        total = w * h;
        if (!total) return;
        bands.reserve((h + kBand - 1) / kBand);
        for (size_t y = 0; y < h; y += kBand) {
            const size_t n = std::min<size_t>(kBand, h - y) * w;
            auto block = std::make_unique<uint8_t[]>(n);
            std::fill_n(block.get(), n, value);
            bands.push_back(std::move(block));
        }
    }
    void resize_rows(size_t w, size_t h) {
        if (stride == w && rows == h) return;
        assign_rows(w, h, 0);
    }
    uint8_t* row(size_t y) { return bands[y / kBand].get() + (y % kBand) * stride; }
    const uint8_t* row(size_t y) const { return bands[y / kBand].get() + (y % kBand) * stride; }
    uint8_t& operator[](size_t index) { return row(index / stride)[index % stride]; }
    const uint8_t& operator[](size_t index) const { return row(index / stride)[index % stride]; }
};
#endif

class Outlines {
public:
    // Takes them out of a picture, whose pixels have red in the lowest byte. `hands` says how each of them is treated. `lines` gets how much darker
    // it is in the middle of a line there, 0 for none and 255 for black.
    void take(std::vector<uint32_t>& picture, const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines) {
        look_at(picture, width);
        find(hands, width);
        take_found(picture, hands, width, lines);
    }
    // The same in three steps
    void look_at(const std::vector<uint32_t>& picture, int width);
    void find(const std::vector<uint8_t>& hands, int width);
    void take_found(std::vector<uint32_t>& picture, const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines);
#if defined(__3DS__)
    void look_at(const ColourBands& picture, int width);
    void find(const ByteBands& hands, int width);
    void take_found(ColourBands& picture, const ByteBands& hands, int width, ByteBands& lines);
    void find_seams(int width, ByteBands& seams);
#endif
    // What was thin in the last one, even if it is only a little darker or lighter than what is beside it. The parts of a thing meet there.
    enum Seam : uint8_t { kNoSeam, kDarkSeam, kLightSeam };
    void find_seams(int width, std::vector<uint8_t>& seams);
    void clear();
    // Every pixel of a line in the last one, with the place of the pixel whose colour it got.
    template <typename Visit>
    void each(Visit&& visit) const {
        for (size_t i = 0; i < found_.size(); i++) {
            if (owners_[i] != found_[i]) visit(static_cast<size_t>(found_[i]), static_cast<size_t>(owners_[i]));
        }
    }

private:
    void find_knots(const std::vector<uint8_t>& hands, int width, std::vector<uint8_t>& lines);
#if defined(__3DS__)
    void find_knots(const ByteBands& hands, int width, ByteBands& lines);

    ByteBands bright_, closed_, wide_;             // of every pixel, and what that would be without anything dark and thin, or small
#else
    std::vector<uint8_t> bright_, closed_, wide_;  // of every pixel, and what that would be without anything dark and thin, or small
    std::vector<uint8_t> rows_;
#endif
    std::vector<uint32_t> found_, owners_;         // the places of all their pixels, and of those that they belong to
    std::vector<uint32_t> knot_;                   // those of a dark spot
};

}  // namespace beyond
