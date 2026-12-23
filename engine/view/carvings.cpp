#include "view/carvings.h"

#include "view/solids.h"

namespace beyond {

namespace {

constexpr Carving mirrored(const char* heights, Matter::Kind own, Matter::Kind other = Matter::kStone, int flags = 0) {
    return {16, 12, Carving::kMirrored, heights, own, other, static_cast<uint8_t>(flags)};
}
constexpr Carving repeated(const char* heights, Matter::Kind own) { return {16, 12, Carving::kRepeated, heights, own, own, 0}; }

constexpr const char* kBanner =
    "44444444"
    "44455444"
    "55555555"
    ".6666666"
    ".CDEEDCE"
    ".CDEEDCE"
    ".CDEEDCE"
    ".CDEEDCE"
    ".CDEEDCE"
    ".CDEEDCE"
    "..DEED.E"
    "...EE..E";
// Three triangles in a golden frame, and wings behind them
constexpr const char* kTrophy =
    "55555555"
    ".5555555"
    "..444444"
    ".33332.7"
    "33333277"
    ".3333755"
    "..337755"
    "...77666"
    "..775733"
    ".7755773"
    ".7555557"
    ".6666667";
constexpr const char* kLattice =
    "55555555"
    "55555555"
    "44111111"
    "44111111"
    "44111111"
    "44411111"
    ".4444444"
    "..333333"
    "........"
    "........"
    "........"
    "........";
constexpr const char* kBarredWindow =
    "55555555"
    "55555555"
    "44411111"
    "44111331"
    "44333333"
    "44111331"
    "44433333"
    ".4441331"
    "........"
    "........"
    "........"
    "........";
constexpr const char* kBones =
    "........"
    "........"
    "..22.356"
    "233.4578"
    ".23.3568"
    ".32.4647"
    ".32.4568"
    ".23.5457"
    ".2334577"
    "..234568"
    "....3445"
    "........";
constexpr const char* kSkullNiche =
    "...55555"
    "..566666"
    ".5666666"
    "55665555"
    "55511111"
    "55511222"
    "55511333"
    "55511345"
    ".5511457"
    ".5544467"
    ".5544445"
    "..544444";
constexpr const char* kPipe =
    "........"
    "....7777"
    "...88888"
    "..888888"
    "..881111"
    "..871111"
    "..871111"
    "..871111"
    "..871111"
    "..887777"
    "...88888"
    "....8888";
constexpr const char* kDrain =
    "........"
    "........"
    "........"
    "........"
    "44444444"
    "44444444"
    "44111331"
    "44111331"
    "44333333"
    "44111331"
    "44333333"
    ".4111331";
constexpr const char* kLanmolaFace =
    "....5678"
    "...45678"
    ".23FF678"
    ".43GG678"
    "345GG778"
    "34556678"
    ".3456778"
    "45334567"
    "45.34322"
    ".5.23322"
    ".4434444"
    "..443333";
// A gem in a ring of stones
constexpr const char* kEye =
    "....4444"
    "...44677"
    "..445677"
    "..566677"
    ".5566566"
    ".4566455"
    ".444.FGG"
    ".44.5GHH"
    ".44.5GHH"
    "..444FGG"
    "..444444"
    "....4444";
constexpr const char* kOwl =
    "........"
    "....4444"
    "...45555"
    "..456666"
    "..456CD7"
    "..456CD7"
    "..356557"
    "..345678"
    "...45667"
    ".3334556"
    ".3334445"
    "..333334";
// Two kinds of drops that hang down
constexpr const char* kDrops =
    "...35653"
    "3..46764"
    "53.46754"
    "64.35653"
    "43333565"
    "4565.465"
    "5676.354"
    "6777.343"
    "6776..3."
    "56653553"
    "35533553"
    ".33..33.";
constexpr const char* kGlassWindow =
    "55555555"
    "55555555"
    "55555555"
    "44444444"
    "44BBBBBB"
    "44BBBBBB"
    "44BBBBBB"
    "44BBBBBB"
    ".44BBBBB"
    ".444BBBB"
    "..444BBB"
    "...44444";
constexpr const char* kMerman =
    "55555555"
    "55555555"
    "54444444"
    "43333333"
    "43112256"
    "43134278"
    "43124278"
    "43234267"
    "43223466"
    "43233455"
    "43123456"
    "43222345";
constexpr const char* kHornedFace =
    ".3334567"
    ".4566667"
    "..566667"
    "..456678"
    "..455567"
    "..4EEE58"
    "..4EEE57"
    "..455568"
    "...45566"
    "..FF4556"
    "..FF4555"
    "..F.4444";
constexpr const char* kStoneFace =
    "44444444"
    "44444444"
    ".4445555"
    "..455566"
    "..456667"
    "..45EE67"
    "..44EE57"
    "..445EE7"
    "..445567"
    "..435566"
    "..435545"
    "...44444";

constexpr Carving kMurals[kFloorKinds][kMuralStyles] = {
    {mirrored(kBanner, Matter::kStone, Matter::kCloth), mirrored(kTrophy, Matter::kGold)},
    {mirrored(kBanner, Matter::kStone, Matter::kCloth), mirrored(kLattice, Matter::kIron)},
    {mirrored(kBanner, Matter::kStone, Matter::kCloth), mirrored(kBarredWindow, Matter::kIron)},
    {mirrored(kBones, Matter::kBone), mirrored(kSkullNiche, Matter::kBone)},
    {mirrored(kPipe, Matter::kIron), mirrored(kDrain, Matter::kIron)},
    {},  // caves of the village
    {mirrored(kLanmolaFace, Matter::kStone, Matter::kCrystal), mirrored(kEye, Matter::kStone, Matter::kCrystal)},
    {mirrored(kOwl, Matter::kStone, Matter::kGlass), repeated(kDrops, Matter::kStone)},
    {mirrored(kGlassWindow, Matter::kGlaze, Matter::kGlass), mirrored(kMerman, Matter::kGlaze)},
    {},  // mines
    {mirrored(kEye, Matter::kStone, Matter::kCrystal), repeated(kDrops, Matter::kSlime)},
    {mirrored(kHornedFace, Matter::kStone, Matter::kCrystal), mirrored(kStoneFace, Matter::kStone, Matter::kCrystal)},
};

}  // namespace

char Carving::at(int column, int row) const {
    if (column < 0 || row < 0 || column >= columns || row >= rows) return '.';
    const int given = fold == kWhole ? columns : columns / 2;
    if (column >= given) column = fold == kMirrored ? columns - 1 - column : column - given;
    return heights[row * given + column];
}

int Carving::height(int column, int row) const {
    const char here = at(column, row);
    return here == '.' ? kNothing : here >= 'A' ? here - 'A' : here - '0';
}

bool Carving::is_other(int column, int row) const { return at(column, row) >= 'A'; }

const Carving* find_mural(int kind, int style) {
    const Carving& carving = kMurals[kind][style];
    return carving.heights ? &carving : nullptr;
}

const Carving* find_large_mural(int) { return nullptr; }

}  // namespace beyond
