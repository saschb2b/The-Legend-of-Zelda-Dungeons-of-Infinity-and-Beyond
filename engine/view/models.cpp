#include "view/models.h"

#include "view/carvings.h"

namespace beyond {

namespace {

// Where the sheet has the furniture: for every kind of floor four pieces in the first of six rows.
constexpr int kPieces = 116, kPieceColumns = 4, kKindsTop = 4, kKindRows = 6;
constexpr int kPillar = 136, kOtherPillar = 140, kPillarLine = 4;
constexpr int kMaskBlock = 134, kMaskBlockRow = 84;  // the one that only the last floor has

const FloorModels* models_of(int kind) {
    // Caves and mines have those of the village.
    const FloorModels* const kAll[kFloorKinds] = {&kCastleModels, &kBasementModels, &kPrisonModels, &kCatacombsModels, &kSewersModels, nullptr, &kLanmolaModels, &kRuinsModels, &kTempleModels, nullptr, &kMoldormModels,
                                                  &kFortressModels};
    return kind >= 0 && kind < kFloorKinds ? kAll[kind] : nullptr;
}

}  // namespace

Model find_piece_model(int column, int row) {
    const int at = column - kPieces, line = row - kKindsTop, kind = line / kKindRows;
    if (row == 0) return find_station_model(column);
    if (column == kMaskBlock && row == kMaskBlockRow) return mask_block_model();
    if (line < 0 || kind >= kFloorKinds) return nullptr;
    if ((column == kPillar || column == kOtherPillar) && line % kKindRows == kPillarLine) return find_pillar_model(kind, column == kOtherPillar);
    if (at < 0 || at % kPieceColumns || at / kPieceColumns >= 4 || line % kKindRows) return nullptr;
    const FloorModels* const models = models_of(kind);
    return models ? models->pieces[at / kPieceColumns] : nullptr;
}

Model find_mural_model(int kind, int style) {
    const FloorModels* const models = models_of(kind);
    return models && style >= 0 && style < kMuralStyles ? models->murals[style] : nullptr;
}

// Close to the floor there is less light.
ModelSpace space_on_floor(double x, double y, double z, double u, double v) {
    ModelSpace space;
    space.corner = {x, y, z};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    space.u = u;
    space.v = v;
    space.light = 0.66;
    space.light_out = 0.03;
    space.least = 0.5;
    return space;
}

ModelSpace space_on_wall(const WallFrame& frame) {
    const auto vector = [](const WallFrame::Place& place) { return Vector{place.x, place.y, place.z}; };
    ModelSpace space;
    space.corner = vector(frame.at(0, 0, 0));
    space.right = vector(frame.at(1, 0, 0)) - space.corner;
    space.down = vector(frame.at(0, 1, 0)) - space.corner;
    space.out = vector(frame.at(0, 0, 1)) - space.corner;
    const WallFrame::Shown corner = frame.shown(0, 0), right = frame.shown(1, 0), down = frame.shown(0, 1);
    space.u = corner.u;
    space.v = corner.v;
    space.right_u = right.u - corner.u;
    space.right_v = right.v - corner.v;
    space.down_u = down.u - corner.u;
    space.down_v = down.v - corner.v;
    space.light = 0.66 + 0.30 * frame.up(0);
    space.light_down = 0.30 * (frame.up(1) - frame.up(0));
    space.least = 0.5;
    return space;
}

}  // namespace beyond
