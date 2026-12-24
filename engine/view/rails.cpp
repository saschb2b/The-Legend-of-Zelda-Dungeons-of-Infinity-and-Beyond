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

enum class Sort : uint8_t { kVases, kBars, kBones, kPipe, kLog, kPillows, kBeads, kRings, kBeam, kRocks };
struct Kind {
    Sort sort;
    Matter::Kind matter;
    bool in_blocks;  // its drawing has two stones in each tile, and not one round bar
};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Kind kRailKinds[kFloorKinds] = {
    {Sort::kVases, Matter::kStone, false}, {Sort::kBars, Matter::kIron, false}, {Sort::kBars, Matter::kIron, false}, {Sort::kBones, Matter::kBone, true},
    {Sort::kPipe, Matter::kIron, false}, {Sort::kLog, Matter::kWood, true}, {Sort::kPillows, Matter::kStone, false}, {Sort::kBeads, Matter::kStone, true},
    {Sort::kRings, Matter::kGlaze, true}, {Sort::kBeam, Matter::kWood, false}, {Sort::kRocks, Matter::kRough, true}, {Sort::kVases, Matter::kMarble, true},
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

// Little vases between a kerb and a coping. Those of a piece that runs away from us are hidden.
void add_vases(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    piece.block(0, long_, 2.4, 0, 1.4, 0.5, tones.shade);
    if (piece.is_across()) {
        piece.block(0, long_, 0.4, 1, 5.6, 0.2, tones.dark);
        const int count = piece.to().is_fine() ? 2 : 1;
        for (int i = 0; i < count; i++) {
            const Vector foot = piece.at(long_ * (i + 0.5) / count, 0, 1.2);
            piece.to().turned(foot.x, foot.y, {{1.3, 1.2}, {1.85, 2.6}, {0.9, 4.3}, {1.5, 5.6}}, tones.mid);
        }
    } else {
        piece.block(0, long_, 1.5, 1, 5.6, 0.3, tones.dark);
    }
    piece.block(kJoint, long_ - kJoint, piece.is_across() ? 2 : 2.4, 5.4, kRailHigh + 0.4, 0.8, tones.light, 0.2);
}

// Iron bars with round heads through a flat rail, on a kerb of stone
void add_bars(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    Paint stone = tones.shade;
    stone.matter = Matter::kStone;
    piece.block(kJoint, long_ - kJoint, 2.4, 0, 1.8, 0.7, stone);
    constexpr int kBars = 2;
    for (int i = 0; i < kBars && piece.is_across(); i++) {
        const double along = long_ * (i + 0.5) / kBars;
        piece.to().rod({{piece.at(along, 0, 1.4), 0.7}, {piece.at(along, 0, 6.4), 0.7}}, tones.mid);
    }
    piece.block(0, long_, 1.3, 5, 6.5, 0.6, tones.mid);
    for (int i = 0; i < kBars; i++) piece.to().ball(piece.at(long_ * (i + 0.5) / kBars, 0, 6.9), {1.25, 1.25, 1.3}, tones.light);
}

// A long bone for every piece
void add_bones(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    piece.block(kJoint, long_ - kJoint, 2.2, 0, 2.6, 0.8, tones.shade);
    piece.to().rod({{piece.at(1.2, 0, 4.4), 1.5}, {piece.at(long_ / 2, 0, 4.3), 1.15}, {piece.at(long_ - 1.2, 0, 4.4), 1.5}}, tones.light);
    for (const double end : {1.1, long_ - 1.1}) {
        for (const double aside : {-1.1, 1.1}) piece.to().ball(piece.at(end, aside, 4.6), {1.4, 1.4, 1.4}, tones.light);
    }
}

// A pipe with a collar where two of its pieces meet
void add_pipe(Along& piece, const Tones& tones) {
    const double long_ = piece.length(), middle = long_ / 2;
    piece.block(middle - 1.3, middle + 1.3, 2, 0, 3, 0.4, tones.dark);
    piece.rod(0, long_, 4.2, 2, tones.mid);
    piece.block(0, 1.7, 2.7, 1.5, 6.9, 1.1, tones.light);
}

// Glazed rings, one wide and one narrow, on a tube
void add_rings(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    piece.block(0, long_, 2.4, 0, 2, 0.6, tones.shade);
    piece.rod(0, long_, 4, 1.9, tones.mid);
    piece.to().ball(piece.at(long_ * 0.3, 0, 4.2), {piece.is_across() ? 2.3 : 2.6, piece.is_across() ? 2.6 : 2.3, 2.7}, tones.light);
    piece.block(long_ * 0.72, long_ * 0.88, 2.5, 1.6, 6.4, 1, tones.mid);
}

// A log on two short stakes, with a rope around it
void add_log(Along& piece, const Tones& tones) {
    const double long_ = piece.length(), middle = long_ / 2;
    piece.block(middle - 1.2, middle + 1.2, 1.6, 0, 3, 0.5, tones.dark);
    piece.rod(0, long_, 4.2, 2.3, tones.mid);
    for (const double along : {middle - 1, middle + 0.2}) piece.block(along, along + 0.8, 2.5, 1.7, 6.8, 1.2, tones.light);
}

// Two soft stones on a kerb
void add_pillows(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    piece.block(0, long_, 2.6, 0, 1.8, 0.6, tones.dark);
    for (int i = 0; i < 2; i++) piece.block(long_ * i / 2 + kJoint, long_ * (i + 1) / 2 - kJoint, 2.5, 1.4, kRailHigh - 0.4 * i, 1.3, i ? tones.mid : tones.light, 0.4);
}

// A low wall with a row of beads on it
void add_beads(Along& piece, const Tones& tones) {
    const double long_ = piece.length();
    piece.block(kJoint, long_ - kJoint, 2.5, 0, 4.4, 0.8, tones.shade);
    for (int i = 0; i < 2; i++) piece.to().ball(piece.at(long_ * (i + 0.5) / 2, 0, 4.7), {1.75, 1.75, 1.7}, tones.light);
}

// A squared beam that is held by iron
void add_beam(Along& piece, const Tones& tones) {
    const double long_ = piece.length(), middle = long_ / 2;
    piece.block(middle - 1.3, middle + 1.3, 1.5, 0, 3.4, 0.4, tones.dark);
    piece.block(0, long_, 2, 2.8, 6.2, 0.6, tones.mid);
    Paint iron = tones.dark;
    iron.matter = Matter::kIron;
    piece.block(middle - 1.1, middle + 1.1, 2.3, 2.6, 6.6, 0.4, iron);
}

// Rocks beside each other
void add_rocks(Along& piece, const Tones& tones, int seed) {
    const double long_ = piece.length();
    const auto by = [&](int which) { return chance(seed, which, 9); };
    const Vector a = piece.at(-0.5, -2.6, 0), b = piece.at(long_ + 0.5, 2.6, 0);
    const double cut = 1.2 + by(1), wide = b.x - a.x, deep = b.y - a.y;
    piece.to().rock({{a.x + cut, a.y + by(2) * 0.6}, {b.x - 0.8 - by(3), a.y + 0.2}, {b.x, a.y + deep * 0.4}, {b.x - 0.4, b.y - 1}, {b.x - wide * 0.4, b.y}, {a.x + 0.8, b.y - by(4) * 0.8}, {a.x, a.y + deep * 0.5}},
                    {a.x + wide * (0.35 + 0.3 * by(5)), a.y + deep * (0.4 + 0.2 * by(6)), 5.6 + by(7) * 1.8}, 0, 3.4 + by(8), seed % 2 ? tones.mid : tones.light);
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
        add_post(to, post_form(tile.kind), {0, 0, 0}, {own.shade, own.mid, own.light}, tile.seed);
        return;
    }
    // The drawing shows it from above, so it stands a little further south.
    const bool across = tile.form == RailTile::kAcross;
    Along piece(to, across ? Vector{tile.from, 5.6, 0} : Vector{4, tile.from, 0}, across, tile.to - tile.from);
    if (piece.length() < 1) return;
    switch (kind.sort) {
        case Sort::kVases: add_vases(piece, tones); break;
        case Sort::kBars: add_bars(piece, tones); break;
        case Sort::kBones: add_bones(piece, tones); break;
        case Sort::kPipe: add_pipe(piece, tones); break;
        case Sort::kLog: add_log(piece, tones); break;
        case Sort::kPillows: add_pillows(piece, tones); break;
        case Sort::kBeads: add_beads(piece, tones); break;
        case Sort::kRings: add_rings(piece, tones); break;
        case Sort::kBeam: add_beam(piece, tones); break;
        case Sort::kRocks: add_rocks(piece, tones, tile.seed); break;
    }
}

}  // namespace beyond
