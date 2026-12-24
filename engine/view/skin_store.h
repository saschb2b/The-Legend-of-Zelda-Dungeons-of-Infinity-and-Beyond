// All cells of skins, each of them once: those that are painted (skin_painter.h), and those that still wait for it.
//
// The painter makes the same drawing a little different in every place of its pattern. As long as one of these is missing, another one that is
// there stands in for it. So a room has a skin soon, and all the little differences somewhat later.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "view/skin_painter.h"

namespace beyond {

class SkinStore {
public:
    static constexpr int kSquares = 0;  // the cell in which every pixel stays the square that it is

    void open(int fine, bool is_small);
    void close();
    const SkinPainter* painter() const { return painter_.get(); }  // nullptr while it is closed
    bool is_small() const { return is_small_; }                   // whether they become small texels (skin_texture.h)
    int count() const { return static_cast<int>(cells_.size()); }
    void forget();  // all but the squares
    // All but these, which must be as many as there are cells. Gives the number that each of them has from now on, 0 for one that is gone.
    std::vector<int> keep(const std::vector<bool>& cells);
    // Takes over what another one of the same kind has, as long as this one has nothing.
    void learn(const SkinStore& other);

    // The number of the one with this drawing in a column and row of the pattern. If nobody has asked for it before, `patch` is to be filled in.
    int find(uint64_t drawing, int column, int row, SkinPainter::Patch*& patch);
    // The same for one that somebody else has painted. `texels` are to be filled in then.
    int find_painted(uint64_t drawing, uint32_t*& texels);
    // These lie over it as soon as it is painted, where they are not 0.
    void lay_over(int cell, const std::vector<uint32_t>& texels) { cells_[static_cast<size_t>(cell)].over = texels; }

    void paint(int cell);
    bool is_painted(int cell) const { return cells_[static_cast<size_t>(cell)].texels != nullptr; }
    // Whether one with its drawing is.
    bool has_drawing(int cell) const { return cell == kSquares || painted_[static_cast<size_t>(cells_[static_cast<size_t>(cell)].drawing)] != kSquares; }
    // The one that is there for it: itself, one that stands in for it, or the squares.
    int shown(int cell) const { return is_painted(cell) ? cell : painted_[static_cast<size_t>(cells_[static_cast<size_t>(cell)].drawing)]; }
    const uint32_t* texels(int cell) const { return cells_[static_cast<size_t>(cell)].texels.get(); }

private:
    struct Cell {
        std::unique_ptr<uint32_t[]> texels;         // none before it is painted,
        std::unique_ptr<SkinPainter::Patch> patch;  // and no patch after that
        std::vector<uint32_t> over;                 // what lies over it
        int column = 0, row = 0;                    // in the pattern
        int drawing = 0;                            // the number of that
    };
    int add(uint64_t drawing);
    size_t area() const { return static_cast<size_t>(painter_->side() * painter_->side()); }

    std::unique_ptr<SkinPainter> painter_;
    bool is_small_ = false;
    std::vector<Cell> cells_;
    std::unordered_map<uint64_t, int> known_;       // by their drawing and their place
    std::unordered_map<uint64_t, int> drawings_;    // the numbers of these,
    std::vector<int> painted_;                      // and for each of them the first cell that is painted
};

}  // namespace beyond
