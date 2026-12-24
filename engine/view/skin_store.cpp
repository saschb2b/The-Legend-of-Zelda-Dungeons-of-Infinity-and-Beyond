#include "view/skin_store.h"

#include <algorithm>
#include <iterator>
#include <utility>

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

std::vector<int> SkinStore::keep(const std::vector<bool>& cells) {
    constexpr int kGone = 0;  // the squares, which are always there
    std::vector<int> numbers(cells_.size(), kGone), drawings(painted_.size(), kGone);
    size_t count = 1;
    int kinds = 1;
    for (size_t i = 1; i < cells_.size(); i++) {
        if (!cells[i]) continue;
        numbers[i] = static_cast<int>(count);
        if (count != i) cells_[count] = std::move(cells_[i]);
        int& drawing = drawings[static_cast<size_t>(cells_[count++].drawing)];
        if (drawing == kGone) drawing = kinds++;
    }
    cells_.erase(cells_.begin() + static_cast<ptrdiff_t>(count), cells_.end());
    painted_.assign(static_cast<size_t>(kinds), kSquares);
    for (size_t i = 1; i < cells_.size(); i++) {
        Cell& cell = cells_[i];
        cell.drawing = drawings[static_cast<size_t>(cell.drawing)];
        int& first = painted_[static_cast<size_t>(cell.drawing)];
        if (first == kSquares && cell.texels) first = static_cast<int>(i);
    }
    const auto renumber = [](std::unordered_map<uint64_t, int>& map, const std::vector<int>& to) {
        for (auto at = map.begin(); at != map.end();) {
            at->second = to[static_cast<size_t>(at->second)];
            at = at->second == kGone ? map.erase(at) : std::next(at);
        }
    };
    renumber(known_, numbers);
    renumber(drawings_, drawings);
    return numbers;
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
