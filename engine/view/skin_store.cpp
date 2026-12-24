#include "view/skin_store.h"

#include <algorithm>

namespace beyond {

void SkinStore::open(int fine, bool is_small) {
    is_small_ = is_small;
    painter_ = std::make_unique<SkinPainter>(fine, is_small);
    forget();
}

void SkinStore::close() {
    painter_.reset();
    cells_.clear();
    known_.clear();
    drawings_.clear();
    painted_.clear();
}

void SkinStore::forget() {
    cells_.clear();
    known_.clear();
    drawings_.clear();
    painted_.assign(1, kSquares);
    Cell& squares = cells_.emplace_back();
    squares.texels = std::make_unique<uint32_t[]>(area());
    painter_->paint_squares(squares.texels.get(), painter_->side());
}

void SkinStore::learn(const SkinStore& other) {
    if (count() != 1 || !painter_ || !other.painter_ || is_small_ != other.is_small_ || painter_->fine() != other.painter_->fine()) return;
    known_ = other.known_;
    drawings_ = other.drawings_;
    painted_ = other.painted_;
    for (size_t i = 1; i < other.cells_.size(); i++) {
        const Cell& from = other.cells_[i];
        Cell& cell = cells_.emplace_back();
        if (from.texels) {
            cell.texels = std::make_unique<uint32_t[]>(area());
            std::copy_n(from.texels.get(), area(), cell.texels.get());
        }
        if (from.patch) cell.patch = std::make_unique<SkinPainter::Patch>(*from.patch);
        cell.column = from.column;
        cell.row = from.row;
        cell.drawing = from.drawing;
    }
}

// Another cell with this drawing
int SkinStore::add(uint64_t drawing) {
    const auto [found, is_new] = drawings_.emplace(drawing, static_cast<int>(painted_.size()));
    if (is_new) painted_.push_back(kSquares);
    cells_.emplace_back().drawing = found->second;
    return count() - 1;
}

int SkinStore::find(uint64_t drawing, int column, int row, SkinPainter::Patch*& patch) {
    constexpr int kPattern = SkinPainter::kPeriod;
    patch = nullptr;
    column = (column % kPattern + kPattern) % kPattern;
    row = (row % kPattern + kPattern) % kPattern;
    const auto [found, is_new] = known_.emplace(drawing + static_cast<uint64_t>(row * kPattern + column), count());
    if (!is_new) return found->second;
    Cell& cell = cells_[static_cast<size_t>(add(drawing))];
    cell.column = column;
    cell.row = row;
    cell.patch = std::make_unique<SkinPainter::Patch>();
    patch = cell.patch.get();
    return found->second;
}

int SkinStore::find_painted(uint64_t drawing, uint32_t*& texels) {
    texels = nullptr;
    const auto [found, is_new] = known_.emplace(drawing, count());
    if (!is_new) return found->second;
    Cell& cell = cells_[static_cast<size_t>(add(drawing))];
    cell.texels = std::make_unique<uint32_t[]>(area());
    texels = cell.texels.get();
    painted_[static_cast<size_t>(cell.drawing)] = found->second;
    return found->second;
}

void SkinStore::paint(int number) {
    Cell& cell = cells_[static_cast<size_t>(number)];
    if (cell.texels) return;
    cell.texels = std::make_unique<uint32_t[]>(area());
    painter_->paint(*cell.patch, cell.column, cell.row, cell.texels.get(), painter_->side());
    cell.patch.reset();
    for (size_t i = 0; i < cell.over.size(); i++) cell.texels[i] = cell.over[i] ? cell.over[i] : cell.texels[i];
    cell.over = {};
    int& first = painted_[static_cast<size_t>(cell.drawing)];
    if (first == kSquares) first = number;
}

}  // namespace beyond
