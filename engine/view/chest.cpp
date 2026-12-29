#include "view/chest.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/modeller.h"
#include "view/model_files.h"
#include "view/soft_noise.h"
#include "view/wood_grain.h"

namespace beyond {

using Paint = ChestKind::Paint;

const ChestKind kChestTable[kChestKinds] = {
    {ModelFiles::kChest, "sItem_Treasure", 16, 10, 11, ChestKind::kRed, ChestKind::kGold, ChestKind::kSilver},
    {ModelFiles::kGolden, "sItem_Treasure_Key", 16, 10, 11, ChestKind::kGold, ChestKind::kSilver, ChestKind::kSilver},
    {ModelFiles::kLarge, "sTreasureLarge", 32, 14, 17, ChestKind::kRed, ChestKind::kGold, ChestKind::kGold},
    {ModelFiles::kGreen, "sItem_Treasure_Xmas1", 16, 10, 9, ChestKind::kGreen, ChestKind::kGold, ChestKind::kGreen, true, ChestKind::kScarlet},
    {ModelFiles::kRed, "sItem_Treasure_Xmas2", 16, 10, 9, ChestKind::kScarlet, ChestKind::kSilver, ChestKind::kScarlet, true, ChestKind::kGreen},
    {ModelFiles::kRibbon, "sItem_Treasure_XmasKey", 16, 10, 11, ChestKind::kGold, ChestKind::kSilver, ChestKind::kSilver, false, ChestKind::kGreen},
};

const ChestKind* chest_for(ModelFiles::Name model) {
    for (const auto& chest : kChestTable) if (chest.model == model) return &chest;
    return nullptr;
}

namespace {

using Way = Vector;
Way whole(const Way& a) { return a * (1 / std::max(std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z), 1e-6)); }
double towards_camera(const Way& a) { return a.y * kTowardsY + a.z * kTowardsZ; }
// The eye of today's camera is over the middle of the picture. What stands beside that it sees also from the side, and what stands before or behind it a little steeper or
// flatter. So a chest has all faces that one of these eyes may see, and which ones it does see turns out when it is drawn (SolidThings::draw).
bool may_show(const Way& a) {
    constexpr double kAside = 0.47, kAlong = 0.27;  // half of the widest picture, and half of its height, as parts of the way to the eye
    return towards_camera(a) + kAside * std::fabs(a.x) + kAlong * std::fabs(a.y * kTowardsZ - a.z * kTowardsY) > 0.01;
}
double towards_mirror(const Way& a) { return a.y * kTowardsY - a.z * kTowardsZ; }  // where it seems to be in a floor that shows this

class Maker {
public:
    Maker(const ChestKind& kind, double open, bool fine = true, ChestPieces::Eye eye = ChestPieces::kOver)
        : eye_(eye), kind_(kind), wide_(kind.wide), deep_(kind.deep), high_(kind.high), base_(kind.high * (kind.is_present ? 0.66 : 0.54)), open_(open),
          is_large_(kind.wide > 20), fine_(fine || kind.is_present), thick_(kind.is_present ? 0.9 : is_large_ ? 1.7 : 1.2) {}
    ChestPieces make(ShapeFaces& to);
    ChestMouth mouth() const {
        const double l = thick_ + (is_large_ ? 1 : 0);
        return {l, wide_ - l, -deep_ + thick_, -thick_, base_, kFloor};
    }

private:
    // Faces come in this order, those of the front and of the lid from the far ones to the near ones.
    enum Turn { kInside, kSides, kRims, kFront, kLidSides, kLid, kHasp };
    static constexpr double kFloor = 0.8;  // the thickness of its bottom
    // A corner of a face: where it is, the way it faces there, and how dark its paint is, from 0 to 1.
    struct Spot {
        Way at, faces;
        double tone = 0.4;
    };
    struct Face {
        ChestPieces::Piece piece;
        Turn turn;
        bool is_seen, is_mirrored;
        double order, mirrored_order;  // from the back to the front
        Corner corners[4];
    };

    // The corners are the upper left, the upper right, the lower left and the lower right one, as seen from outside.
    void add(Turn turn, Paint paint, const Spot (&spots)[4], double nearer = 0);
    double order_of(Turn turn, const Way& middle, const Way& looks, double nearer) const;
    void work_of(Paint paint, const Spot (&spots)[4], Corner (&corners)[4]) const;
    double opening() const { return open_of(kind_) * open_; }
    Vector hinge_;
    const ChestPieces::Eye eye_;
    const ChestKind& kind_;
    const double wide_, deep_, high_, base_, open_;
    const bool is_large_, fine_;
    const double thick_;  // its walls
    ChestPieces::Piece piece_ = ChestPieces::kBox;  // that the next faces of the box belong to
    // That the next faces of the lid belong to: one of its boards, by a place on it and the way it looks. What has no such way is the inside or an end.
    struct Shell {
        Way at, out;
        bool is_set() const { return out.y != 0 || out.z != 0; }
    } shell_;
    std::vector<Face> faces_;
};

void Maker::add(Turn turn, Paint paint, const Spot (&spots)[4], double nearer) {
    const double angle = turn == kLidSides || turn == kLid ? opening() : 0;
    const double cosine = std::cos(angle), sine = std::sin(angle);
    const auto turned = [&](const Way& way) { return Way{way.x, way.y * cosine - way.z * sine, way.y * sine + way.z * cosine}; };
    Way at[4];
    const Way hinge = hinge_;
    double depth = 0, depth_below = 0;
    for (int i = 0; i < 4; i++) {
        at[i] = angle > 0 ? hinge + turned(spots[i].at - hinge) : spots[i].at;
        depth += towards_camera(at[i]) / 4;
        depth_below += towards_mirror(at[i]) / 4;
    }
    const Way outwards = whole(cross(at[1] - at[0], at[2] - at[0]) + cross(at[2] - at[3], at[1] - at[3]));
    const bool is_side = turn == kSides || turn == kLidSides, is_lid = turn >= kLidSides;
    Face face;
    face.turn = turn;
    face.piece = piece_;
    face.is_seen = kind_.is_present ? is_side || towards_camera(outwards) > 0.01 : may_show(outwards);
    face.is_mirrored = turn >= kSides && turn != kRims && (is_side || towards_mirror(outwards) > 0.01);
    face.order = static_cast<int>(turn) * 1000.0 + (turn >= kFront ? depth : 0) + nearer;
    if (!kind_.is_present) face.order = order_of(turn, (spots[0].at + spots[1].at + spots[2].at + spots[3].at) * 0.25, turned(shell_.out), nearer) + depth;
    face.mirrored_order = (is_lid ? 0 : 10000) + static_cast<int>(turn) * 1000.0 + depth_below + nearer;
    // As much of the patch as the face is wide, somewhere else for each.
    const double long_ = std::sqrt(std::pow(at[1].x - at[0].x, 2) + std::pow(at[1].y - at[0].y, 2) + std::pow(at[1].z - at[0].z, 2));
    const double shown = std::min(long_ * 1.5, kChestPatch - 3.0), from = 1.5 + (kChestPatch - 3 - shown) * chance(static_cast<int>(spots[0].at.x * 4), static_cast<int>(depth * 4), 900);
    const int flags = !kind_.is_present && paint == kind_.panel && paint == ChestKind::kGold ? kBeaten : 0;  // its sheet is another metal than its straps
    for (int i = 0; i < 4; i++) {
        Way faces = angle > 0 ? turned(spots[i].faces) : spots[i].faces;
        faces.z = std::max(faces.z, 0.0);
        faces = whole(faces);
        const double height = std::clamp(at[i].z / high_, 0.0, 1.0), light = faces.z + (1 - faces.z) * (0.66 + 0.34 * height);
        face.corners[i] = {static_cast<float>(at[i].x), static_cast<float>(at[i].y), static_cast<float>(at[i].z), body_colour(faces.x, faces.y, light * 255, ModelFiles::patch(paint).matter | flags),
                           static_cast<float>(paint * kChestPatch + from + i % 2 * shown), static_cast<float>(1.5 + std::clamp(spots[i].tone, 0.0, 1.0) * (kChestPaintTall - 3))};
    }
    if (!kind_.is_present) work_of(paint, spots, face.corners);
    find_small_light(face.corners);
    faces_.push_back(face);
}

// Which part of a chest comes when, if its faces that look away are left out: what is inside, then the walls and boards around that, and on each of these last what stands out
// most. The sides of a strap or of a nail never look away for all eyes. So where their board does they come before the inside, which hides them.
double Maker::order_of(Turn turn, const Way& middle, const Way& looks, double nearer) const {
    constexpr double kLayer = 1e5, kRear = 0, kLining = 1, kEdges = 2, kWalls = 3;
    constexpr double kStep = 1000;  // for each pixel that something stands out
    switch (turn) {
        case kInside: return kLining * kLayer + nearer;
        case kSides: return piece_ == ChestPieces::kBox ? kRear * kLayer : kStep * (std::fabs(middle.x - wide_ / 2) - wide_ / 2);
        case kRims: return kEdges * kLayer;
        case kFront: return kWalls * kLayer + kStep * middle.y;
        case kLidSides: return kEdges * kLayer;
        case kLid: break;
        case kHasp: return nearer;
    }
    if (!shell_.is_set()) return (nearer < 0 ? kLining : kWalls) * kLayer + nearer;
    const Way from = middle - shell_.at;
    // Of two boards beside each other the one that looks away more is behind the edge between them.
    const double towards = towards_camera(looks), out = from.y * shell_.out.y + from.z * shell_.out.z;
    return ((towards > 0 ? kWalls : kRear) + 0.2 * towards) * kLayer + kStep * ((towards > 0 ? out : -out) + nearer);
}

// Wood has fibres along its boards, in real lengths, and each board is another piece (wood_grain.h). Metal is as the hammer left it, and cloth is woven.
// None of them has a pattern in its paint, which would be drawn out to stripes.
void Maker::work_of(Paint paint, const Spot (&spots)[4], Corner (&corners)[4]) const {
    const Matter::Kind matter = ModelFiles::patch(paint).matter;
    const bool is_wood = has_fibres(matter);
    if (!is_wood && matter != Matter::kCloth && kSurfaces[matter].metal <= 0) return;
    for (Corner& corner : corners) {
        corner.u = static_cast<float>(paint * kChestPatch + kChestPatch / 2) + 0.5F;
        corner.v = std::floor(corner.v) + 0.5F + static_cast<float>(Modeller::kPlain);
    }
    if (!is_wood) return;
    const Way right = spots[1].at - spots[0].at, down = spots[2].at - spots[0].at, out = whole(cross(right, down));
    const bool upright = dot(down, down) > dot(right, right);
    const Way along = whole(upright ? down : right), across = whole(cross(out, along));
    const WoodPlace begins = begins_there({spots[0].at.x, spots[0].at.y, spots[0].at.z}, {along.x, along.y, along.z});
    WoodPlace places[4];
    for (int i = 0; i < 4; i++) {
        const Way way = spots[i].at - spots[0].at;
        places[i] = {begins.along + dot(way, along), begins.across + dot(way, across)};
    }
    WoodGrain::tell(corners, places, false);
}

ChestPieces Maker::make(ShapeFaces& to) {
    constexpr const char* kParts[] = {"lining", "body", "left", "left-grip", "right", "right-grip", "lid", "lock"};
    const auto& file = ModelFiles::get(kind_.model);
    const bool fine = file.workshop_detail.value_or(fine_);
    ChestPieces pieces;
    if (file.parts.empty()) return pieces;
    for (int i = 0; i < ChestPieces::kPieces; i++) {
        if (const auto* part = file.part(kParts[i], fine)) pieces.hinges[i] = part->pivot;
    }
    hinge_ = pieces.hinges[ChestPieces::kLid];
    // The tongue hangs straight down. Its barrel stands a little proud of
    // the moving board and keeps that distance as it rises.
    const Vector rest = pieces.hinges[ChestPieces::kHasp];
    const double proud = 0.44 * (is_large_ ? 1.52 : 1), reach = rest.y - hinge_.y - proud;
    const double angle = opening();
    const Vector moved{rest.x, hinge_.y + reach * std::cos(angle) + proud,
                       hinge_.z + reach * std::sin(angle) + (rest.z - hinge_.z) * std::cos(angle)};
    pieces.hinges[ChestPieces::kHasp] = moved;
    for (int i = 0; i < ChestPieces::kPieces; i++) {
        const auto* part = file.part(kParts[i], fine);
        if (!part) continue;
        piece_ = static_cast<ChestPieces::Piece>(i);
        for (const auto& face : part->faces) {
            const float* cut = face.surface;
            const int flags = static_cast<int>(cut[2]);
            const bool shut = open_ <= 0, above = !AllAround::is_on();
            if ((shut && (flags & 1)) || (above && (flags & 4))) continue;
            const auto paint = shut && (flags & 2) ? ChestKind::kIron : static_cast<Paint>(ModelFiles::paint(face.paint).patch);
            Spot spots[4];
            for (int j = 0; j < 4; j++) {
                const auto& point = face.points[above && (flags & 8) ? j ^ 1 : j];
                spots[j] = {point.place() + pieces.hinges[i], point.normal(), shut ? point.v : point.u};
            }
            shell_ = {{0, cut[4], cut[5]}, {0, cut[6], cut[7]}};
            const bool near_bow = cut[3] == 8 && (eye_ == ChestPieces::kInWest ? spots[0].at.x < wide_ / 2 :
                                                  eye_ == ChestPieces::kInEast && spots[0].at.x > wide_ / 2);
            add(static_cast<Turn>(static_cast<int>(cut[1])), paint, spots, near_bow ? 14 : cut[3]);
        }
    }
    const auto put = [](const Face& face, std::vector<Corner>& list, ChestPieces::Block (&blocks)[ChestPieces::kPieces]) {
        ChestPieces::Block& block = blocks[face.piece];
        if (block.count++ == 0) block.from = static_cast<uint32_t>(list.size() / 4);
        list.insert(list.end(), std::begin(face.corners), std::end(face.corners));
    };
    const auto sort = [&](const ChestPieces::Piece (&pieces_in)[ChestPieces::kPieces], double Face::*order) {
        int ranks[ChestPieces::kPieces];
        for (int i = 0; i < ChestPieces::kPieces; i++) ranks[pieces_in[i]] = i;
        std::stable_sort(faces_.begin(), faces_.end(), [&](const Face& a, const Face& b) { return a.piece != b.piece ? ranks[a.piece] < ranks[b.piece] : a.*order < b.*order; });
    };
    sort(ChestPieces::kMirroredOrder, &Face::mirrored_order);
    for (const Face& face : faces_) {
        if (face.is_mirrored) put(face, to.mirrored, pieces.mirrored);
    }
    sort(ChestPieces::kSeenOrder[eye_], &Face::order);
    for (const Face& face : faces_) {
        if (face.is_seen || AllAround::is_on()) put(face, to.seen, pieces.seen);
        else if (face.turn != kInside) put(face, to.behind, pieces.behind);
    }
    to.feet.push_back({wide_ / 2, -deep_ / 2, 0, wide_ / 2 + 2.5, deep_ / 2 + 2.5, false});
    return pieces;
}

}  // namespace

double open_of(const ChestKind& kind) { return kind.is_present ? 1.92 : 1.64; }
ChestPieces add_chest(const ChestKind& kind, double open, ShapeFaces& to, bool fine, ChestPieces::Eye eye) { return Maker(kind, open, fine, eye).make(to); }
ChestPieces::Eye eye_on(const ChestKind& kind, double aside) {
    return kind.is_present || std::fabs(aside) < kind.wide / 2.0 ? ChestPieces::kOver : aside > 0 ? ChestPieces::kInWest : ChestPieces::kInEast;
}
ChestMouth mouth_of(const ChestKind& kind) { return Maker(kind, 1).mouth(); }

// --- What they are painted with --------------------------------------------------------------------------------------

Pixels paint_chests() {
    constexpr int kTones = 4;
    Pixels picture{kChestPaintWide, kChestPaintTall, std::vector<uint8_t>(static_cast<size_t>(4 * kChestPaintWide * kChestPaintTall), 255)};
    const NoiseField noise(64, 64, 77);
    for (int y = 0; y < kChestPaintTall; y++) {
        for (int x = 0; x < kChestPaintWide; x++) {
            const auto& ramp = ModelFiles::patch(x / kChestPatch);
            const double soft = noise.at(x / ramp.streaks, y * 0.9) - 0.5, tone = (y - 1.5) / (kChestPaintTall - 3) + soft * 2 * ramp.grain;
            const double at = std::clamp(tone, 0.0, 1.0) * (kTones - 1);
            const int first = std::min(static_cast<int>(at), kTones - 2);
            for (int i = 0; i < 3; i++) {
                const int shift = 16 - 8 * i;
                const double from = ramp.tones[first] >> shift & 0xff, till = ramp.tones[first + 1] >> shift & 0xff;
                picture.rgba[static_cast<size_t>((y * kChestPaintWide + x) * 4 + i)] = static_cast<uint8_t>(from + (till - from) * (at - first) + 0.5);
            }
        }
    }
    return picture;
}

}  // namespace beyond
