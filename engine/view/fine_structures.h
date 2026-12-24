// What a drawing in pixels is too coarse to show: how a stone was cut, the fibres of wood, the dents of a hammer, the wheel that a pot was
// turned on.
//
// A structure is a square of a few tiles that goes on past its edges. It says for every texel how much higher and how much lighter the surface is
// there, and the painter lays that over what the drawing tells it (skin_painter.h).
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace beyond {

class FineStructures {
public:
    enum Kind : uint8_t {
        kUneven,       // hardly anything
        kHewn,         // stone, cut by hand
        kBroken,       // rock
        kSpread,       // plaster
        kVeined,       // polished stone
        kCrackled,     // glaze
        kTurned,       // clay
        kHammered,     // metal
        kStained,      // tiles on a roof
        kFibres,       // wood whose fibres run across,
        kStaves,       // and up and down
        kWoven,        // cloth
        kKinds,
    };
    struct Texel {
        float high = 0, tone = 1;
    };
    // Of so many texels a side. `margin` more lie around it, so that a cell at its edge has them, too. With a list there are only those kinds.
    FineStructures(int side, int margin, std::initializer_list<Kind> only = {});
    // The one in this column and row of the square. The next one in the row follows it, that below is `stride` further on.
    const Texel* at(Kind kind, int column, int row) const {
        return &texels_[kind][static_cast<size_t>((column + margin_) * stride() + row + margin_)];
    }
    int stride() const { return side_ + 2 * margin_; }
    static Kind of(uint8_t hand);  // skin_hands.h

private:
    template <typename Make>
    void fill(Kind kind, Make&& make);

    const int side_, margin_;
    const std::vector<Kind> only_;
    std::vector<Texel> texels_[kKinds];
};

}  // namespace beyond
