#include "view/rails.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/along.h"
#include "view/carvings.h"
#include "view/chance.h"
#include "view/paint_box.h"
#include "view/posts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

enum class Sort : uint8_t { kVases, kStubs, kPipe, kLog, kLoaves, kBeads, kTimber, kStuds };
struct Kind {
    Sort sort;
    Matter::Kind matter;
    bool in_blocks;  // its drawing has two stones in each tile, and not one round bar
};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Kind kRailKinds[kFloorKinds] = {
    {Sort::kVases, Matter::kStone, false}, {Sort::kStubs, Matter::kStone, false}, {Sort::kStubs, Matter::kStone, false}, {Sort::kStuds, Matter::kRough, true},
    {Sort::kPipe, Matter::kIron, false}, {Sort::kLog, Matter::kWood, true}, {Sort::kLoaves, Matter::kStone, false}, {Sort::kBeads, Matter::kStone, true},
    {Sort::kStuds, Matter::kGlaze, true}, {Sort::kTimber, Matter::kWood, false}, {Sort::kStuds, Matter::kRough, true}, {Sort::kStuds, Matter::kMarble, true},
};

struct Tones {
    Paint dark, shade, mid, light;
};
// Nothing keeps the light from a rail, so it gets less of it than what stands at a wall.
Tones tones_of(RailTile::Form form, const Kind& kind, double quiet) {
    const auto paint = [&](int column, int row) { return Paint{static_cast<double>(column), static_cast<double>(row), kind.matter, 0.9 * quiet}; };
    const bool blocks = kind.in_blocks;
    // The palest colour of these drawings is only that of their edges.
    if (form == RailTile::kPost) return {paint(3, 6), paint(3, 3), paint(2, 3), paint(3, 4)};
    if (form == RailTile::kAcross) return {paint(3, 6), blocks ? paint(0, 1) : paint(3, 3), paint(1, 1), blocks ? paint(1, 2) : paint(4, 1)};
    return {blocks ? paint(1, 0) : paint(1, 2), blocks ? paint(1, 2) : paint(2, 2), blocks ? paint(2, 2) : paint(3, 2), blocks ? paint(3, 0) : paint(3, 1)};
}

constexpr double kJoint = 0.12;

// Little vases or square stubs between a kerb and a smooth coping. Those of a piece that runs away from us are hidden.
void add_coping(Along& piece, const Tones& tones, bool on_vases) {
    const double long_ = piece.length();
    piece.block(0, long_, 2.4, 0, 1.4, 0.5, tones.shade);
    if (piece.is_across()) {
        piece.block(0, long_, 0.4, 1, 5.6, 0.2, tones.dark);
        const int count = piece.to().is_fine() || !on_vases ? 2 : 1;
        for (int i = 0; i < count; i++) {
            const double along = long_ * (i + 0.5) / count;
            const Vector foot = piece.at(along, 0, 1.2);
            if (on_vases) piece.to().turned(foot.x, foot.y, {{1.3, 1.2}, {1.85, 2.6}, {0.9, 4.3}, {1.5, 5.6}}, tones.mid);
            else piece.block(along - 1, along + 1, 1.8, 1.2, 5.6, 0.4, tones.mid);
        }
    } else {
        piece.block(0, long_, 1.5, 1, 5.6, 0.3, tones.dark);
    }
    piece.block(kJoint, long_ - kJoint, piece.is_across() ? 2 : 2.4, 5.4, kRailHigh + 0.4, 0.8, tones.light, 0.2);
}

// A pipe with a collar where two of its pieces meet
void add_pipe(Along& piece, const Tones& tones) {
    const double long_ = piece.length(), middle = long_ / 2;
    piece.block(middle - 1.3, middle + 1.3, 2, 0, 3, 0.4, tones.dark);
    piece.rod(0, long_, 4.2, 2, tones.mid);
    piece.block(0, 1.7, 2.7, 1.5, 6.9, 1.1, tones.light);
}

// A log on two short stakes, with a rope around it
void add_log(Along& piece, const Tones& tones) {
    const double long_ = piece.length(), middle = long_ / 2;
    piece.block(middle - 1.2, middle + 1.2, 1.6, 0, 3, 0.5, tones.dark);
    piece.rod(0, long_, 4.2, 2.3, tones.mid);
    for (const double along : {middle - 1, middle + 0.2}) piece.block(along, along + 0.8, 2.5, 1.7, 6.8, 1.2, tones.light);
}

// A long soft stone on a dark kerb
void add_loaf(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    piece.block(0, long_, 2.6, 0, 2.2, 0.6, tones.dark);
    piece.block(kJoint, long_ - kJoint, 2.5, 1.8, kRailHigh, 1.6, tones.light, 0.4);
}

// A low wall with a row of beads on it
void add_beads(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    piece.block(kJoint, long_ - kJoint, 2.5, 0, 4.4, 0.8, tones.shade);
    for (int i = 0; i < 2; i++) piece.to().ball(piece.at(long_ * (i + 0.5) / 2, 0, 4.7), {1.75, 1.75, 1.7}, tones.light);
}

// A round log that is let into the next one
void add_timber(Along& piece, const Tones& tones) {
    const double long_ = piece.length(), middle = long_ / 2;
    piece.block(middle - 1.3, middle + 1.3, 1.5, 0, 3.4, 0.4, tones.dark);
    piece.rod(0, long_, 4.3, 1.6, tones.dark);
    piece.rod(0.5, long_ - 0.5, 4.3, 2.3, tones.mid);
}

// Studs on a low wall: square stones with worn edges, side by side. In rough stone no two are alike.
void add_studs(Along& piece, const Tones& tones, bool is_rough, int seed) {
    const double long_ = piece.length();
    piece.block(0, long_, 2.6, 0, 3.4, 0.6, tones.dark);
    constexpr int kStuds = 2;
    for (int i = 0; i < kStuds; i++) {
        const auto worn = [&](int which) { return is_rough ? chance(seed, i * 4 + which, 9) : 0.4; };
        const double from = long_ * i / kStuds + kJoint * 2, until = long_ * (i + 1) / kStuds - kJoint * 2, half = 2.6 - 0.4 * worn(0), high = kRailHigh + 0.4 - worn(2);
        piece.block(from, until, half, 1.6 + 0.5 * worn(3), high, 1.1 + 0.3 * worn(1), worn(1) < 0.3 ? tones.mid : tones.light, 0.35);
    }
}

}  // namespace

void build_rail(Modeller& to, const RailTile& tile) {
    const int number = std::clamp(tile.kind, 0, kFloorKinds - 1);
    const Kind& kind = kRailKinds[number];
    Tones tones = tones_of(tile.form, kind, kQuiet[number]);
    if (kOfTheWall[number]) tones = {wall_paint(number, 0, 0.6), wall_paint(number, 2, 0.6), wall_paint(number, 3, 0.62), wall_paint(number, tile.form == RailTile::kPost ? 4 : 3, 0.74)};
    if (tile.form == RailTile::kPost) {
        Tones own = tones;
        if (kind.matter == Matter::kIron) own.shade.matter = own.mid.matter = own.light.matter = Matter::kStone;
        add_post(to, rail_post(tile.kind), {0, 0, 0}, {own.shade, own.mid, own.light}, tile.seed);
        return;
    }
    // The drawing shows it from above, so it stands a little further south.
    const bool across = tile.form == RailTile::kAcross;
    Along piece(to, across ? Vector{tile.from, 5.6, 0} : Vector{4, tile.from, 0}, across, tile.to - tile.from);
    if (piece.length() < 1) return;
    switch (kind.sort) {
        case Sort::kVases:
        case Sort::kStubs: add_coping(piece, tones, kind.sort == Sort::kVases); break;
        case Sort::kPipe: add_pipe(piece, tones); break;
        case Sort::kLog: add_log(piece, tones); break;
        case Sort::kLoaves: add_loaf(piece, tones); break;
        case Sort::kBeads: add_beads(piece, tones); break;
        case Sort::kTimber: add_timber(piece, tones); break;
        case Sort::kStuds: add_studs(piece, tones, kind.matter == Matter::kRough, tile.seed); break;
    }
}

}  // namespace beyond
