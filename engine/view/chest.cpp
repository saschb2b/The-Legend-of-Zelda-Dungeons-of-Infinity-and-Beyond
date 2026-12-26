#include "view/chest.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/soft_noise.h"

namespace beyond {

using Paint = ChestKind::Paint;

const ChestKind kChestTable[kChestKinds] = {
    {"sItem_Treasure", 16, 10, 11, ChestKind::kRed, ChestKind::kGold, ChestKind::kSilver},
    {"sItem_Treasure_Key", 16, 10, 11, ChestKind::kGold, ChestKind::kSilver, ChestKind::kSilver},
    {"sTreasureLarge", 32, 14, 17, ChestKind::kRed, ChestKind::kGold, ChestKind::kGold},
    {"sItem_Treasure_Xmas1", 16, 10, 9, ChestKind::kGreen, ChestKind::kGold, ChestKind::kGreen, true, ChestKind::kScarlet},
    {"sItem_Treasure_Xmas2", 16, 10, 9, ChestKind::kScarlet, ChestKind::kSilver, ChestKind::kScarlet, true, ChestKind::kGreen},
    {"sItem_Treasure_XmasKey", 16, 10, 11, ChestKind::kGold, ChestKind::kSilver, ChestKind::kSilver, false, ChestKind::kGreen},
};

namespace {

constexpr double kPi = 3.14159265;
constexpr Matter::Kind kMadeOf[ChestKind::kPaints] = {Matter::kVarnish, Matter::kGold, Matter::kGold, Matter::kSteel, Matter::kIron,
                                                       Matter::kCloth, Matter::kWood, Matter::kGlaze, Matter::kGlaze};

struct Way {
    double x = 0, y = 0, z = 0;
};
Way operator+(const Way& a, const Way& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Way operator-(const Way& a, const Way& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Way operator*(const Way& a, double size) { return {a.x * size, a.y * size, a.z * size}; }
Way cross(const Way& a, const Way& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Way whole(const Way& a) { return a * (1 / std::max(std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z), 1e-6)); }
double towards_camera(const Way& a) { return a.y * kTowardsY + a.z * kTowardsZ; }
double towards_mirror(const Way& a) { return a.y * kTowardsY - a.z * kTowardsZ; }  // where it seems to be in a floor that shows this

class Maker {
public:
    Maker(const ChestKind& kind, double open)
        : kind_(kind), wide_(kind.wide), deep_(kind.deep), high_(kind.high), base_(kind.high * (kind.is_present ? 0.66 : 0.54)), open_(open),
          is_large_(kind.wide > 20), lip_(is_large_ ? 2.6 : 1.6), thick_(kind.is_present ? 0.9 : is_large_ ? 1.7 : 1.2) {}
    void make(ShapeFaces& to);
    ChestMouth mouth() const { return {thick_, wide_ - thick_, -deep_ + thick_, -thick_, base_, kFloor}; }

private:
    // Faces come in this order, those of the front and of the lid from the far ones to the near ones.
    enum Turn { kInside, kSides, kRims, kFront, kLidSides, kLid };
    static constexpr double kFloor = 0.8;  // the thickness of its bottom
    // A corner of a face: where it is, the way it faces there, and how dark its paint is, from 0 to 1.
    struct Spot {
        Way at, faces;
        double tone = 0.4;
    };
    struct Face {
        Turn turn;
        bool is_seen, is_mirrored;
        double order, mirrored_order;  // from the back to the front
        Corner corners[4];
    };

    // The corners are the upper left, the upper right, the lower left and the lower right one, as seen from outside.
    void add(Turn turn, Paint paint, const Spot (&spots)[4], double nearer = 0);
    void add(Turn turn, Paint paint, const Way& a, const Way& b, const Way& c, const Way& d, double upper, double lower, double nearer = 0);
    // One of its sides as one sees it from there: the lower left corner, the way to the right and the way out.
    struct Wall {
        Way corner, along{1, 0, 0}, out{0, 1, 0};
        Way at(double x, double far, double z) const { return corner + along * x + out * far + Way{0, 0, z}; }
    };
    // A bar of metal on the front, or on another side, from one place to another. It stands out so far.
    void add_bar(Turn turn, Paint paint, double left, double right, double low, double top, double out, double nearer = 0) { add_bar(turn, paint, {}, left, right, low, top, out, nearer); }
    void add_bar(Turn turn, Paint paint, const Wall& wall, double left, double right, double low, double top, double out, double nearer = 0);
    void add_inside();
    // Cloth in folds that run along a way from one of its ends to the other, between two sides of the chest.
    void add_folds(Turn turn, double left, double right, const std::vector<Spot>& way, double nearer);
    // Its edge, that of the box or that of the lid: gold outside and white inside, as the game draws it, and round, so that mist runs over it.
    void add_rim(Turn turn, bool is_lid, double nearer);
    void add_box();
    void add_lock();
    // The round of the lid: `part` runs from its front to its back.
    Spot on_lid(double x, double part, double out, double tone) const;
    // How white the light on its round is there, as it is drawn.
    static double gleam(double part);
    void add_ground(double left, double right);
    void add_panel(double left, double right);
    void add_band(double left, double right);
    void add_stud(double x, double part);
    void add_lid();
    void add_mouth();
    std::vector<double> find_bands() const;  // where each of them begins
    double band_wide() const { return is_large_ ? 2.4 : 2.0; }
    void add_wrapping();
    void add_bow(double z);
    // What only an eye sees that goes around it (all_around.h)
    void add_ends();
    void add_end(const Wall& wall, bool is_east);
    void add_back(const Wall& wall);
    void add_paper();

    const ChestKind& kind_;
    const double wide_, deep_, high_, base_, open_;
    const bool is_large_;
    const double lip_;    // the upright edge of the lid
    const double thick_;  // its walls
    std::vector<Face> faces_;
};

void Maker::add(Turn turn, Paint paint, const Spot (&spots)[4], double nearer) {
    constexpr double kWidest = 1.92;  // how far the lid leans back
    const double sprung = 1 - std::pow(1 - open_, 3) + 0.10 * std::sin(kPi * open_) * open_, angle = turn >= kLidSides ? kWidest * sprung : 0;
    const double cosine = std::cos(angle), sine = std::sin(angle);
    const auto turned = [&](const Way& way) { return Way{way.x, way.y * cosine - way.z * sine, way.y * sine + way.z * cosine}; };
    const Way hinge{0, -deep_, base_};
    Way at[4];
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
    face.is_seen = is_side || towards_camera(outwards) > 0.01;
    face.is_mirrored = turn >= kSides && turn != kRims && (is_side || towards_mirror(outwards) > 0.01);
    face.order = static_cast<int>(turn) * 1000.0 + (turn >= kFront ? depth : 0) + nearer;
    face.mirrored_order = (is_lid ? 0 : 10000) + static_cast<int>(turn) * 1000.0 + depth_below + nearer;
    // As much of the patch as the face is wide, somewhere else for each.
    const double long_ = std::sqrt(std::pow(at[1].x - at[0].x, 2) + std::pow(at[1].y - at[0].y, 2) + std::pow(at[1].z - at[0].z, 2));
    const double shown = std::min(long_ * 1.5, kChestPatch - 3.0), from = 1.5 + (kChestPatch - 3 - shown) * chance(static_cast<int>(spots[0].at.x * 4), static_cast<int>(depth * 4), 900);
    for (int i = 0; i < 4; i++) {
        Way faces = angle > 0 ? turned(spots[i].faces) : spots[i].faces;
        faces.z = std::max(faces.z, 0.0);
        faces = whole(faces);
        const double height = std::clamp(at[i].z / high_, 0.0, 1.0), light = faces.z + (1 - faces.z) * (0.66 + 0.34 * height);
        face.corners[i] = {static_cast<float>(at[i].x), static_cast<float>(at[i].y), static_cast<float>(at[i].z), body_colour(faces.x, faces.y, light * 255, kMadeOf[paint]),
                           static_cast<float>(paint * kChestPatch + from + i % 2 * shown), static_cast<float>(1.5 + std::clamp(spots[i].tone, 0.0, 1.0) * (kChestPaintTall - 3))};
    }
    faces_.push_back(face);
}

void Maker::add(Turn turn, Paint paint, const Way& a, const Way& b, const Way& c, const Way& d, double upper, double lower, double nearer) {
    const Way faces = whole(cross(b - a, c - a));
    add(turn, paint, {{a, faces, upper}, {b, faces, upper}, {c, faces, lower}, {d, faces, lower}}, nearer);
}

void Maker::add_bar(Turn turn, Paint paint, const Wall& wall, double left, double right, double low, double top, double out, double nearer) {
    constexpr double kEdge = 0.42;
    const double l = left + kEdge, r = right - kEdge, t = top - kEdge, b = low + kEdge;
    // Its lower part is in the shadow of the lid.
    const double dark = 0.10 * (1 - std::clamp(top / high_, 0.0, 1.0));
    add(turn, paint, wall.at(left, 0, top), wall.at(right, 0, top), wall.at(l, out, t), wall.at(r, out, t), 0.16 + dark, 0.24 + dark, nearer + 0.3);
    add(turn, paint, wall.at(left, 0, top), wall.at(l, out, t), wall.at(left, 0, low), wall.at(l, out, b), 0.22, 0.36, nearer + 0.2);
    add(turn, paint, wall.at(r, out, t), wall.at(right, 0, top), wall.at(r, out, b), wall.at(right, 0, low), 0.48, 0.64, nearer + 0.2);
    add(turn, paint, wall.at(l, out, t), wall.at(r, out, t), wall.at(l, out, b), wall.at(r, out, b), 0.36 + dark, 0.54 + dark, nearer + 0.3);
    add(turn, paint, wall.at(l, out, b), wall.at(r, out, b), wall.at(left, 0, low), wall.at(right, 0, low), 0.72, 0.88, nearer + 0.2);
}

// --- The box ---------------------------------------------------------------------------------------------------------

void Maker::add_folds(Turn turn, double left, double right, const std::vector<Spot>& way, double nearer) {
    constexpr double kFold = 2.6, kRound = 0.62, kDeeper = 0.24;
    const int halves = 2 * std::max(static_cast<int>(std::lround((right - left) / kFold)), 1);
    for (size_t part = 0; part + 1 < way.size(); part++) {
        const Spot &above = way[part], &below = way[part + 1];
        for (int half = 0; half < halves; half++) {
            const double x0 = left + (right - left) * half / halves, x1 = left + (right - left) * (half + 1) / halves;
            const bool rises = half % 2 == 0;  // from a hollow to a crest
            Spot spots[4] = {above, above, below, below};
            for (int i = 0; i < 4; i++) {
                const bool is_crest = (i % 2 == 1) == rises;
                spots[i].at.x = i % 2 ? x1 : x0;
                spots[i].faces = whole(spots[i].faces + Way{is_crest ? 0 : rises ? -kRound : kRound, 0, 0});
                spots[i].tone += is_crest ? -kDeeper / 2 : kDeeper / 2;
            }
            add(turn, ChestKind::kVelvet, spots, nearer);
        }
    }
}

void Maker::add_rim(Turn turn, bool is_lid, double nearer) {
    // Across it from outside: so far in, so high, and how light.
    struct Step {
        double in, high, tone;
        Paint paint;
    };
    const double edge = thick_ * 0.24;
    const Paint outer = kind_.band, inner = kind_.band == ChestKind::kSilver ? ChestKind::kSilver : ChestKind::kGleam;
    const Step steps[] = {{0, -edge, 0.62, outer}, {edge, 0, 0.26, outer}, {thick_ * 0.52, edge * 0.3, 0.18, outer}, {thick_ - edge, 0, 0.12, inner}, {thick_, -edge, 0.40, inner}};
    const double up = is_lid ? -1 : 1;
    const auto corner = [&](const Step& step, bool right, bool back) {
        return Way{right ? wide_ - step.in : step.in, back ? -deep_ + step.in : -step.in, base_ + up * step.high};
    };
    for (size_t i = 0; i + 1 < std::size(steps); i++) {
        const Step &from = steps[i], &to = steps[i + 1];
        const Paint paint = to.paint;
        // The front, the back and both sides, each seen from above. The mouth of the lid looks down while that is shut.
        const auto side = [&](const Way& a, const Way& b, const Way& c, const Way& d, double tone_ab, double tone_cd) {
            if (is_lid) add(turn, paint, b, a, d, c, tone_ab, tone_cd, nearer);
            else add(turn, paint, a, b, c, d, tone_ab, tone_cd, nearer);
        };
        side(corner(to, false, false), corner(to, true, false), corner(from, false, false), corner(from, true, false), to.tone, from.tone);
        side(corner(from, false, true), corner(from, true, true), corner(to, false, true), corner(to, true, true), from.tone, to.tone);
        side(corner(from, false, false), corner(from, false, true), corner(to, false, false), corner(to, false, true), from.tone, to.tone);
        side(corner(from, true, true), corner(from, true, false), corner(to, true, true), corner(to, true, false), from.tone, to.tone);
    }
}

// Lined with cloth: its back hangs in folds, and it is dark at its bottom.
void Maker::add_inside() {
    const double left = thick_, right = wide_ - thick_, back = -deep_ + thick_, front = -thick_;
    const Paint lining = ChestKind::kVelvet;
    if (kind_.is_present) {
        add(kInside, lining, {0, back, base_}, {wide_, back, base_}, {0, back, kFloor}, {wide_, back, kFloor}, 0.42, 0.90);
        add(kInside, lining, {0, back, kFloor}, {wide_, back, kFloor}, {0, front, kFloor}, {wide_, front, kFloor}, 0.90, 0.38);
        const auto rim = [&](double from, double far, double to, double near, double tone) {
            add(kRims, kind_.rim, {from, far, base_}, {to, far, base_}, {from, near, base_}, {to, near, base_}, tone, tone + 0.10);
        };
        rim(0, -deep_, wide_, back, 0.30);
        rim(0, back, thick_, front, 0.22);
        rim(wide_ - thick_, back, wide_, front, 0.22);
        rim(0, front, wide_, 0, 0.10);
        return;
    }
    // It lies on its bottom like a cushion, a little higher in the middle.
    const double middle = (back + front) / 2;
    add(kInside, lining, {left, back, kFloor}, {right, back, kFloor}, {left, middle, kFloor + 0.7}, {right, middle, kFloor + 0.7}, 0.92, 0.44);
    add(kInside, lining, {left, middle, kFloor + 0.7}, {right, middle, kFloor + 0.7}, {left, front, kFloor}, {right, front, kFloor}, 0.44, 0.62);
    add_folds(kInside, left, right, {{{0, back, base_}, {0, 1, 0}, 0.34}, {{0, back, base_ * 0.5}, {0, 1, 0}, 0.62}, {{0, back, kFloor}, {0, 1, 0}, 0.92}}, 1);
    add(kInside, lining, {left, front, base_}, {left, back, base_}, {left, front, kFloor}, {left, back, kFloor}, 0.46, 0.88, 2);
    add(kInside, lining, {right, back, base_}, {right, front, base_}, {right, back, kFloor}, {right, front, kFloor}, 0.40, 0.84, 2);
    add_rim(kRims, false, 0);
}

void Maker::add_box() {
    constexpr double kPost = 1.9, kFoot = 2.0, kBelt = 1.1, kOut = 0.5;
    const Paint side = kind_.is_present ? kind_.panel : ChestKind::kBoard;
    add(kSides, side, {0, -deep_, base_}, {0, 0, base_}, {0, -deep_, 0}, {0, 0, 0}, 0.35, 0.65);
    add(kSides, side, {wide_, 0, base_}, {wide_, -deep_, base_}, {wide_, 0, 0}, {wide_, -deep_, 0}, 0.35, 0.65);
    if (kind_.is_present) {
        add(kFront, kind_.panel, {0, 0, base_}, {wide_, 0, base_}, {0, 0, 0}, {wide_, 0, 0}, 0.36, 0.62, -1);
        add_bar(kFront, kind_.band, wide_ / 2 - 1.4, wide_ / 2 + 1.4, 0, base_, 0.3);
        return;
    }
    // Dark wood, and set into it a panel on both sides of the lock
    add(kFront, ChestKind::kIron, {0, 0, base_}, {wide_, 0, base_}, {0, 0, 0}, {wide_, 0, 0}, 0.45, 0.70, -9);
    const double middle = wide_ / 2, lock = is_large_ ? 4 : 2.6;
    for (const double left : {kPost + 0.5, middle + lock}) {
        const double right = left + middle - lock - kPost - 0.5, low = kFoot + 0.4, top = base_ - kBelt - 0.4;
        add(kFront, kind_.panel, {left, 0, top}, {right, 0, top}, {left, 0, low}, {right, 0, low}, 0.22, 0.48, -7);
    }
    add_bar(kFront, kind_.band, 0, wide_, base_ - kBelt, base_, kOut);
    add_bar(kFront, kind_.band, 0, wide_, 0, kFoot, kOut);
    add_bar(kFront, kind_.band, 0, kPost, 0, base_, kOut + 0.1);
    add_bar(kFront, kind_.band, wide_ - kPost, wide_, 0, base_, kOut + 0.1);
    add_lock();
}

void Maker::add_lock() {
    const double middle = wide_ / 2, half = is_large_ ? 3 : 2.1, low = base_ - (is_large_ ? 6.2 : 3.7), out = 0.9;
    add_bar(kFront, kind_.band, middle - half, middle + half, low, base_ + 0.2, out);
    const double key = half * 0.30, top = base_ - 1.2;
    add(kFront, ChestKind::kIron, {middle - key, out, top}, {middle + key, out, top}, {middle - key, out, low + 0.9}, {middle + key, out, low + 0.9}, 0.95, 0.95, 1);
}

// --- The lid ---------------------------------------------------------------------------------------------------------

Maker::Spot Maker::on_lid(double x, double part, double out, double tone) const {
    const double angle = kPi * part, half = deep_ / 2, crest = high_ - base_ - lip_;
    const Way faces = whole({0, std::cos(angle) / half, std::sin(angle) / crest});
    return {{x, half * (std::cos(angle) - 1) + faces.y * out, base_ + lip_ + crest * std::sin(angle) + faces.z * out}, faces, tone};
}

double Maker::gleam(double part) { return std::clamp((part - 0.16) / 0.09, 0.0, 1.0) * std::clamp((0.58 - part) / 0.09, 0.0, 1.0); }

// The dark wood that everything on the lid lies on
void Maker::add_ground(double left, double right) {
    constexpr int kPieces = 8;
    for (int piece = 0; piece < kPieces; piece++) {
        const double first = piece / static_cast<double>(kPieces), last = (piece + 1) / static_cast<double>(kPieces);
        const Spot spots[4] = {on_lid(left, last, 0, 0.45), on_lid(right, last, 0, 0.45), on_lid(left, first, 0, 0.60), on_lid(right, first, 0, 0.60)};
        add(kLid, ChestKind::kIron, spots, -2.5);
    }
}

// Staves side by side, each a little round, between two dark lines.
void Maker::add_panel(double left, double right) {
    const int staves = is_large_ ? 6 : 5;
    constexpr double kRound = 0.34, kGap = 0.72, kBack = 0.34, kLit = 0.26, kOut = 0.25;
    for (int half = 0; half < 2 * staves; half++) {
        const double first = half / (2.0 * staves), last = (half + 1) / (2.0 * staves);
        const double far = kBack - kLit * gleam(last), near = kBack - kLit * gleam(first);
        Spot spots[4] = {on_lid(left, last, kOut, far), on_lid(right, last, kOut, far), on_lid(left, first, kOut, near), on_lid(right, first, kOut, near)};
        const bool is_front = half % 2 == 0;  // the half of a stave that faces the front
        for (int i = is_front ? 2 : 0; i < (is_front ? 4 : 2); i++) {
            const Way along{0, spots[i].faces.z, -spots[i].faces.y};  // towards the front
            spots[i].faces = whole(spots[i].faces + along * (is_front ? kRound : -kRound));
            spots[i].tone += kGap - kBack;
        }
        add(kLid, kind_.panel, spots);
    }
}

// Its round gleams white, by which one knows a chest from afar.
void Maker::add_band(double left, double right) {
    constexpr int kPieces = 12;
    constexpr double kEdge = 0.45, kOut = 0.6;
    for (int piece = 0; piece < kPieces; piece++) {
        const double first = piece / static_cast<double>(kPieces), last = (piece + 1) / static_cast<double>(kPieces);
        const bool gleams = gleam(first) + gleam(last) > 0;
        const Paint paint = gleams && kind_.band == ChestKind::kGold ? ChestKind::kGleam : kind_.band;
        const auto strip = [&](double x0, double out0, double x1, double out1, double aside, double tone) {
            const double plain = paint == ChestKind::kGleam ? 0.80 + tone * 0.5 : tone, lit = tone * 0.4;
            const double far = plain + (lit - plain) * gleam(last), near = plain + (lit - plain) * gleam(first);
            Spot spots[4] = {on_lid(x0, last, out0, far), on_lid(x1, last, out1, far), on_lid(x0, first, out0, near), on_lid(x1, first, out1, near)};
            for (Spot& spot : spots) spot.faces = whole(spot.faces + Way{aside, 0, 0});
            add(kLid, paint, spots, 0.2);
        };
        strip(left, 0, left + kEdge, kOut, -0.9, 0.10);
        strip(left + kEdge, kOut, right - kEdge, kOut, 0, 0.36);
        strip(right - kEdge, kOut, right, 0, 0.9, 0.55);
    }
}

void Maker::add_stud(double x, double part) {
    constexpr double kFoot = 0.85, kHead = 0.42, kOut = 0.7;
    const Spot middle = on_lid(x, part, 0, 0);
    const Way right{1, 0, 0}, down{0, middle.faces.z, -middle.faces.y};
    const auto at = [&](int side, int end, double half, double out) { return middle.at + right * (side * half) + down * (end * half) + middle.faces * out; };
    add(kLid, ChestKind::kSilver, at(-1, -1, kHead, kOut), at(1, -1, kHead, kOut), at(-1, 1, kHead, kOut), at(1, 1, kHead, kOut), 0.05, 0.20, 1);
    add(kLid, ChestKind::kSilver, at(-1, -1, kFoot, 0), at(1, -1, kFoot, 0), at(-1, -1, kHead, kOut), at(1, -1, kHead, kOut), 0.40, 0.15, 0.9);
    add(kLid, ChestKind::kSilver, at(-1, 1, kHead, kOut), at(1, 1, kHead, kOut), at(-1, 1, kFoot, 0), at(1, 1, kFoot, 0), 0.45, 0.85, 0.9);
    add(kLid, ChestKind::kSilver, at(-1, -1, kFoot, 0), at(-1, -1, kHead, kOut), at(-1, 1, kFoot, 0), at(-1, 1, kHead, kOut), 0.25, 0.45, 0.9);
    add(kLid, ChestKind::kSilver, at(1, -1, kHead, kOut), at(1, -1, kFoot, 0), at(1, 1, kHead, kOut), at(1, 1, kFoot, 0), 0.50, 0.75, 0.9);
}

std::vector<double> Maker::find_bands() const {
    if (is_large_) return {0, 8.6, wide_ - 8.6 - band_wide(), wide_ - band_wide()};
    return {0, wide_ / 2 - 1.2, wide_ - band_wide()};
}

void Maker::add_lid() {
    constexpr double kPieces = 6, kLine = 0.8;
    const double band = band_wide();
    // Its ends
    for (int piece = 0; piece < static_cast<int>(kPieces); piece++) {
        const Way near = on_lid(0, piece / kPieces, 0, 0).at, far = on_lid(0, (piece + 1) / kPieces, 0, 0).at;
        const Way right{wide_, 0, 0}, near_foot{0, near.y, base_}, far_foot{0, far.y, base_};
        add(kLidSides, ChestKind::kBoard, far, near, far_foot, near_foot, 0.35, 0.60);
        add(kLidSides, ChestKind::kBoard, near + right, far + right, near_foot + right, far_foot + right, 0.35, 0.60);
    }
    const std::vector<double> bands = find_bands();
    for (size_t i = 0; i + 1 < bands.size(); i++) {
        const double wider = i > 0 && !is_large_ ? 0.4 : 0, left = bands[i] + band + wider, right = bands[i + 1], middle = (left + right) / 2;
        add_ground(left, right);
        add_panel(left + kLine, right - kLine);
        add_stud(middle, 0.30);
        add_stud(middle, 0.62);
    }
    for (size_t i = 0; i < bands.size(); i++) add_band(bands[i], bands[i] + band + (i == 1 && !is_large_ ? 0.4 : 0));
    // Its lip, with a rivet below each band, and the hasp over the lock
    const Turn turn = kLid;
    add_bar(turn, kind_.band, 0, wide_, base_, base_ + lip_, 0.6);
    for (size_t i = 0; is_large_ && i < bands.size(); i++) {
        const double middle = bands[i] + band / 2;
        add_bar(turn, ChestKind::kSilver, middle - 0.8, middle + 0.8, base_ + 0.5, base_ + lip_ - 0.3, 1.2, 2);
    }
    const double half = is_large_ ? 2.4 : 1.6;
    add_bar(turn, is_large_ ? kind_.band : ChestKind::kSilver, wide_ / 2 - half, wide_ / 2 + half, base_ - 0.8, base_ + lip_ + 0.4, 1.2);
}

// What one sees of it when it is open: its edge, boards below its bands, and cloth between them.
void Maker::add_mouth() {
    if (kind_.is_present) {
        add(kLid, ChestKind::kVelvet, {0, 0, base_ + 1.6}, {wide_, 0, base_ + 1.6}, {0, -deep_, base_ + 1.6}, {wide_, -deep_, base_ + 1.6}, 0.5, 0.8, -4);
        const auto edge = [&](double left, double near, double right, double far) {
            add(kLid, kind_.rim, {left, near, base_}, {right, near, base_}, {left, far, base_}, {right, far, base_}, 0.16, 0.28, 2);
        };
        edge(0, 0, wide_, -thick_);
        edge(0, -thick_, thick_, -deep_ + thick_);
        edge(wide_ - thick_, -thick_, wide_, -deep_ + thick_);
        edge(0, -deep_ + thick_, wide_, -deep_);
        return;
    }
    // Down its inside, from the front edge of the lid, which hangs over all of that once it is open, to the hinge
    constexpr int kPieces = 6;
    constexpr double kBoard = 0.9, kHalf = 1.0;
    const auto inner = [&](double out) {
        std::vector<Spot> way{{{0, -thick_ - out, base_}, {0, -1, 0}, 0.50}};
        for (int piece = 0; piece <= kPieces; piece++) {
            const double part = piece / static_cast<double>(kPieces);
            Spot spot = on_lid(0, part, -thick_ - out, 0.90 - 0.62 * part);
            spot.faces = spot.faces * -1;
            way.push_back(spot);
        }
        way.push_back({{0, -deep_ + thick_ + out, base_}, {0, 1, 0}, 0.30});
        return way;
    };
    const std::vector<double> bands = find_bands();
    const std::vector<Spot> cloth = inner(0), board = inner(kBoard);
    for (size_t i = 0; i + 1 < bands.size(); i++) {
        const double left = i == 0 ? thick_ : bands[i] + band_wide() / 2, right = i + 2 == bands.size() ? wide_ - thick_ : bands[i + 1] + band_wide() / 2;
        add_folds(kLid, left, right, cloth, -9);
    }
    // The boards stand out from it: their two sides and the face.
    for (size_t i = 1; i + 1 < bands.size(); i++) {
        const double middle = bands[i] + band_wide() / 2;
        const Way left{middle - kHalf, 0, 0}, right{middle + kHalf, 0, 0};
        for (size_t part = 0; part + 1 < cloth.size(); part++) {
            const double upper = 0.12 + board[part].tone * 0.6, lower = 0.12 + board[part + 1].tone * 0.6;
            add(kLid, ChestKind::kBoard, cloth[part].at + left, board[part].at + left, cloth[part + 1].at + left, board[part + 1].at + left, upper, lower, -7);
            add(kLid, ChestKind::kBoard, board[part].at + right, cloth[part].at + right, board[part + 1].at + right, cloth[part + 1].at + right, upper + 0.2, lower + 0.2, -7);
            add(kLid, ChestKind::kBoard, board[part].at + left, board[part].at + right, board[part + 1].at + left, board[part + 1].at + right, upper, lower, -6);
        }
    }
    // Both of its ends are of boards as well.
    for (size_t part = 0; part + 1 < cloth.size(); part++) {
        const Way far = cloth[part].at, near = cloth[part + 1].at, far_foot{0, far.y, base_}, near_foot{0, near.y, base_}, left{thick_, 0, 0}, right{wide_ - thick_, 0, 0};
        const double upper = 0.30 + cloth[part].tone * 0.5, lower = 0.30 + cloth[part + 1].tone * 0.5;
        add(kLidSides, ChestKind::kBoard, far + left, near + left, far_foot + left, near_foot + left, upper, lower, 100);
        add(kLidSides, ChestKind::kBoard, near + right, far + right, near_foot + right, far_foot + right, lower, upper, 100);
    }
    add_rim(kLid, true, 2);
}

// --- A present -------------------------------------------------------------------------------------------------------

void Maker::add_wrapping() {
    constexpr double kOver = 0.5, kEdge = 0.4, kRibbon = 1.4, kRaised = 0.25;
    const double l = -kOver, r = wide_ + kOver, back = -deep_ - kOver, front = kOver, top = high_, low = base_ - 0.2, middle = wide_ / 2;
    add(kLidSides, kind_.panel, {l, back, top}, {l, front, top}, {l, back, low}, {l, front, low}, 0.30, 0.55);
    add(kLidSides, kind_.panel, {r, front, top}, {r, back, top}, {r, front, low}, {r, back, low}, 0.30, 0.55);
    add(kLid, kind_.panel, {l, back, top}, {r, back, top}, {l, front - kEdge, top}, {r, front - kEdge, top}, 0.34, 0.26);
    add(kLid, kind_.panel, {l, front - kEdge, top}, {r, front - kEdge, top}, {l, front, top - kEdge}, {r, front, top - kEdge}, 0.05, 0.10, 0.1);
    add(kLid, kind_.panel, {l, front, top - kEdge}, {r, front, top - kEdge}, {l, front, low}, {r, front, low}, 0.34, 0.56);
    // Its ribbon goes around it both ways.
    const double over = top + kRaised, before = front + kRaised, half = (back + front) / 2;
    add(kLid, kind_.band, {middle - kRibbon, back, over}, {middle + kRibbon, back, over}, {middle - kRibbon, front, over}, {middle + kRibbon, front, over}, 0.32, 0.24, 6);
    add(kLid, kind_.band, {middle - kRibbon, before, top}, {middle + kRibbon, before, top}, {middle - kRibbon, before, low}, {middle + kRibbon, before, low}, 0.30, 0.55, 6);
    add(kLid, kind_.band, {l, half - kRibbon, over}, {r, half - kRibbon, over}, {l, half + kRibbon, over}, {r, half + kRibbon, over}, 0.32, 0.24, 6);
}

// Two loops and a knot.
void Maker::add_bow(double z) {
    constexpr int kPieces = 10;
    constexpr double kLong = 4.6, kTall = 1.5, kHalf = 1.35;
    const double middle = wide_ / 2, y = -deep_ / 2;
    for (const int side : {-1, 1}) {
        for (int piece = 0; piece < kPieces; piece++) {
            Spot spots[4];
            for (int i = 0; i < 4; i++) {
                const double angle = 2 * kPi * (piece + (i % 2 ? 1 : 0)) / kPieces, far = i < 2 ? -kHalf : kHalf, out = 0.5 - 0.5 * std::cos(angle);
                spots[i].at = {middle + side * (0.4 + kLong * out), y + far * (0.55 + 0.45 * out), z + kTall * (1 + std::sin(angle) * (0.4 + 0.6 * out))};
                spots[i].faces = whole({side * -std::cos(angle) * 0.6, i < 2 ? -0.15 : 0.25, std::sin(angle)});
                spots[i].tone = 0.42 - 0.30 * std::sin(angle);
            }
            // Both sides of the ribbon are seen.
            const Way right = spots[1].at - spots[0].at, down = spots[2].at - spots[0].at;
            const auto turn_over = [&] { std::swap(spots[0], spots[1]), std::swap(spots[2], spots[3]); };
            if (towards_camera(cross(right, down)) < 0) turn_over();
            add(kLid, kind_.bow, spots, 8);
            if (!AllAround::is_on()) continue;
            turn_over();
            for (Spot& spot : spots) spot.faces = spot.faces * -1, spot.at = spot.at + spot.faces * 0.15, spot.tone += 0.12;  // its inner side
            add(kLid, kind_.bow, spots, 8);
        }
    }
    const double r = 1.1, top = z + 2.6;
    add(kLid, kind_.bow, {middle - r, y - r, top}, {middle + r, y - r, top}, {middle - r, y + r, top}, {middle + r, y + r, top}, 0.08, 0.20, 12);
    add(kLid, kind_.bow, {middle - r, y + r, top}, {middle + r, y + r, top}, {middle - r, y + r * 1.2, z}, {middle + r, y + r * 1.2, z}, 0.45, 0.75, 12);
    if (!AllAround::is_on()) return;
    add(kLid, kind_.bow, {middle + r, y - r, top}, {middle - r, y - r, top}, {middle + r, y - r * 1.2, z}, {middle - r, y - r * 1.2, z}, 0.45, 0.75, 12);
    add(kLid, kind_.bow, {middle - r, y - r, top}, {middle - r, y + r, top}, {middle - r, y - r * 1.2, z}, {middle - r, y + r * 1.2, z}, 0.40, 0.70, 12);
    add(kLid, kind_.bow, {middle + r, y + r, top}, {middle + r, y - r, top}, {middle + r, y + r * 1.2, z}, {middle + r, y - r * 1.2, z}, 0.40, 0.70, 12);
}

// --- From all sides --------------------------------------------------------------------------------------------------

void Maker::add_ends() {
    const Wall east{{wide_, 0, 0}, {0, -1, 0}, {1, 0, 0}}, west{{0, -deep_, 0}, {0, 1, 0}, {-1, 0, 0}}, back{{wide_, -deep_, 0}, {-1, 0, 0}, {0, -1, 0}};
    if (open_ > 0) {
        // The inside of its front
        const double left = thick_, right = wide_ - thick_, front = -thick_;
        add(kInside, ChestKind::kVelvet, {right, front, base_}, {left, front, base_}, {right, front, kFloor}, {left, front, kFloor}, 0.36, 0.84, 2);
    }
    if (kind_.is_present) return add_paper();
    add_end(east, true);
    add_end(west, false);
    add_back(back);
}

// Two boards between its corners, and a handle to carry it. The round of the lid has an edge of metal there, too.
void Maker::add_end(const Wall& wall, bool is_east) {
    constexpr double kPost = 1.9, kFoot = 2.0, kBelt = 1.1, kOut = 0.5, kLift = 0.18, kGap = 0.25;
    const double middle = deep_ / 2, low = kFoot + 0.3, top = base_ - kBelt - 0.3, joint = (low + top) / 2;
    add(kSides, ChestKind::kIron, wall.at(0, 0.05, base_), wall.at(deep_, 0.05, base_), wall.at(0, 0.05, 0), wall.at(deep_, 0.05, 0), 0.60, 0.80, 1);
    for (const bool upper : {false, true}) {
        const double from = upper ? joint + kGap / 2 : low, till = upper ? top : joint - kGap / 2;
        add(kSides, ChestKind::kBoard, wall.at(kPost + 0.2, kLift, till), wall.at(deep_ - kPost - 0.2, kLift, till), wall.at(kPost + 0.2, kLift, from), wall.at(deep_ - kPost - 0.2, kLift, from), upper ? 0.25 : 0.38, upper ? 0.45 : 0.60, 2);
    }
    add_bar(kSides, kind_.band, wall, 0, deep_, base_ - kBelt, base_, kOut, 3);
    add_bar(kSides, kind_.band, wall, 0, deep_, 0, kFoot, kOut, 3);
    for (const double x : {0.0, deep_ - kPost}) add_bar(kSides, kind_.band, wall, x, x + kPost, 0, base_, kOut + 0.1, 4);
    const double half = is_large_ ? 2.6 : 1.7, high = joint + (is_large_ ? 1.2 : 0.7), hangs = is_large_ ? 2.4 : 1.5;
    for (const double side : {-1.0, 1.0}) add_bar(kSides, ChestKind::kIron, wall, middle + side * half - 0.5, middle + side * half + 0.5, high - hangs, high + 0.5, 0.9, 5);
    add_bar(kSides, ChestKind::kIron, wall, middle - half - 0.3, middle + half + 0.3, high - hangs - 0.5, high - hangs + 0.4, 1.3, 6);
    // Its lid
    constexpr int kPieces = 8;
    const double x = is_east ? wide_ : 0, out = is_east ? 1 : -1;
    const Way core{x + out * 0.35, -middle, base_ + lip_ * 0.7};
    for (int piece = 0; piece < kPieces; piece++) {
        const double first = piece / static_cast<double>(kPieces), last = (piece + 1) / static_cast<double>(kPieces);
        const Way near = on_lid(x + out * 0.35, first, 0.1, 0).at, far = on_lid(x + out * 0.35, last, 0.1, 0).at, near_in = near + (core - near) * 0.24, far_in = far + (core - far) * 0.24;
        const double lit = 0.42 - 0.22 * std::sin(kPi * (first + last) / 2);
        if (is_east) add(kLidSides, kind_.band, near, far, near_in, far_in, lit, lit + 0.2, 4);
        else add(kLidSides, kind_.band, far, near, far_in, near_in, lit, lit + 0.2, 4);
    }
    add_bar(kLidSides, kind_.band, wall, 0, deep_, base_, base_ + lip_, 0.6, 5);
}

// Boards along it, and a hinge below each band of the lid
void Maker::add_back(const Wall& wall) {
    constexpr double kPost = 1.9, kFoot = 2.0, kOut = 0.5, kLift = 0.18, kGap = 0.25;
    const double low = kFoot + 0.3, top = base_ - 0.2, joint = (low + top) / 2;
    add(kSides, ChestKind::kIron, wall.at(0, 0, base_), wall.at(wide_, 0, base_), wall.at(0, 0, 0), wall.at(wide_, 0, 0), 0.60, 0.80, 1);
    for (const bool upper : {false, true}) {
        const double from = upper ? joint + kGap / 2 : low, till = upper ? top : joint - kGap / 2;
        add(kSides, ChestKind::kBoard, wall.at(kPost + 0.2, kLift, till), wall.at(wide_ - kPost - 0.2, kLift, till), wall.at(kPost + 0.2, kLift, from), wall.at(wide_ - kPost - 0.2, kLift, from), upper ? 0.35 : 0.45, upper ? 0.55 : 0.68, 2);
    }
    add_bar(kSides, kind_.band, wall, 0, wide_, 0, kFoot, kOut, 3);
    for (const double x : {0.0, wide_ - kPost}) add_bar(kSides, kind_.band, wall, x, x + kPost, 0, base_, kOut + 0.1, 4);
    add_bar(kLid, kind_.band, wall, 0, wide_, base_, base_ + lip_, 0.6, 5);
    for (const double part : {0.27, 0.73}) {
        const double middle = wide_ * part, half = is_large_ ? 1.5 : 1.0;
        add_bar(kSides, ChestKind::kIron, wall, middle - half, middle + half, base_ - (is_large_ ? 4 : 2.6), base_, 0.75, 5);
        add_bar(kLid, ChestKind::kIron, wall, middle - half, middle + half, base_, base_ + lip_ + 0.6, 1, 6);
        add_bar(kSides, ChestKind::kIron, wall, middle - half - 0.5, middle + half + 0.5, base_ - 0.55, base_ + 0.55, 1.5, 7);
    }
}

// The ribbon goes around all of a present.
void Maker::add_paper() {
    constexpr double kOver = 0.5, kRibbon = 1.4;
    const double low = base_ - 0.2, middle = wide_ / 2, half = deep_ / 2;
    const Wall back{{wide_, -deep_, 0}, {-1, 0, 0}, {0, -1, 0}}, east{{wide_, 0, 0}, {0, -1, 0}, {1, 0, 0}}, west{{0, -deep_, 0}, {0, 1, 0}, {-1, 0, 0}};
    const auto sheet = [&](Turn turn, Paint paint, const Wall& wall, double left, double right, double out, double from, double till, double nearer) {
        add(turn, paint, wall.at(left, out, till), wall.at(right, out, till), wall.at(left, out, from), wall.at(right, out, from), 0.34, 0.58, nearer);
    };
    sheet(kSides, kind_.panel, back, 0, wide_, 0, 0, base_, 1);
    sheet(kLidSides, kind_.panel, back, -kOver, wide_ + kOver, kOver, low, high_, 1);
    sheet(kSides, kind_.band, back, middle - kRibbon, middle + kRibbon, 0.25, 0, base_, 2);
    sheet(kLidSides, kind_.band, back, middle - kRibbon, middle + kRibbon, kOver + 0.25, low, high_, 2);
    for (const Wall& wall : {east, west}) {
        sheet(kSides, kind_.band, wall, half - kRibbon, half + kRibbon, 0.25, 0, base_, 2);
        sheet(kLidSides, kind_.band, wall, half - kRibbon, half + kRibbon, kOver + 0.25, low, high_, 2);
    }
    if (open_ <= 0) return;
    // Both of its sides from inside, and the lid as a flat box: its four sides, and the edge that hangs over the box below it.
    constexpr double kLining = 1.6;  // so deep it is, as add_mouth() has it
    const double l = thick_, r = wide_ - thick_, near = -thick_, far = -deep_ + thick_;
    const auto inner = [&](Turn turn, double from, double till, double tone, double nearer, bool is_whole) {
        add(turn, ChestKind::kVelvet, {l, near, till}, {l, far, till}, {l, near, from}, {l, far, from}, tone, tone + 0.42, nearer);
        add(turn, ChestKind::kVelvet, {r, far, till}, {r, near, till}, {r, far, from}, {r, near, from}, tone - 0.06, tone + 0.38, nearer);
        if (!is_whole) return;
        add(turn, ChestKind::kVelvet, {r, near, till}, {l, near, till}, {r, near, from}, {l, near, from}, tone - 0.06, tone + 0.38, nearer);
        add(turn, ChestKind::kVelvet, {l, far, till}, {r, far, till}, {l, far, from}, {r, far, from}, tone, tone + 0.42, nearer);
    };
    inner(kInside, kFloor, base_, 0.46, 2, false);
    inner(kLid, base_, base_ + kLining, 0.42, -3, true);
    const auto hem = [&](double x0, double y0, double x1, double y1, double x2, double y2, double x3, double y3, double z0, double z1, double z2, double z3) {
        add(kLid, kind_.panel, {x0, y0, z0}, {x1, y1, z1}, {x2, y2, z2}, {x3, y3, z3}, 0.5, 0.6, 1);
    };
    const double w = wide_, d = -deep_, o = kOver, z = base_;
    hem(-o, o, w + o, o, 0, 0, w, 0, low, low, z, z);
    hem(0, d, w, d, -o, d - o, w + o, d - o, z, z, low, low);
    hem(-o, o, 0, 0, -o, d - o, 0, d, low, z, low, z);
    hem(w, 0, w + o, o, w, d, w + o, d - o, z, low, z, low);
}

void Maker::make(ShapeFaces& to) {
    if (open_ > 0) {
        add_inside();
        add_mouth();
    }
    add_box();
    if (kind_.is_present) add_wrapping();
    else add_lid();
    if (kind_.bow != ChestKind::kPaints) add_bow(high_ + (kind_.is_present ? 0.2 : 0.4));
    if (AllAround::is_on()) add_ends();
    const auto put = [](const Face& face, std::vector<Corner>& list) { list.insert(list.end(), std::begin(face.corners), std::end(face.corners)); };
    std::stable_sort(faces_.begin(), faces_.end(), [](const Face& a, const Face& b) { return a.mirrored_order < b.mirrored_order; });
    for (const Face& face : faces_) {
        if (face.is_mirrored) put(face, to.mirrored);
    }
    std::stable_sort(faces_.begin(), faces_.end(), [](const Face& a, const Face& b) { return a.order < b.order; });
    for (const Face& face : faces_) {
        if (face.is_seen) put(face, to.seen);
        else if (face.turn != kInside) put(face, to.behind);
    }
    to.feet.push_back({wide_ / 2, -deep_ / 2, 0, wide_ / 2 + 2.5, deep_ / 2 + 2.5, false});
}

}  // namespace

void add_chest(const ChestKind& kind, double open, ShapeFaces& to) { Maker(kind, open).make(to); }
ChestMouth mouth_of(const ChestKind& kind) { return Maker(kind, 1).mouth(); }

// --- What they are painted with --------------------------------------------------------------------------------------

Pixels paint_chests() {
    constexpr int kTones = 4;
    constexpr struct {
        uint32_t tones[kTones];
        double grain, streaks;  // how much a place differs from the next one, and how long such places are
    } kRamps[ChestKind::kPaints] = {
        {{0xd8847c, 0xae5450, 0x7c3a3a, 0x3c1a1c}, 0.10, 6},   // red lacquer
        {{0xfff2a8, 0xe4b434, 0xa87a1a, 0x4c340a}, 0.05, 3},   // gold
        {{0xffffff, 0xfbf3dc, 0xf0d378, 0xe4b434}, 0.02, 3},   // where it gleams
        {{0xffffff, 0xdcd8e0, 0x9a96a6, 0x464452}, 0.05, 3},   // silver
        {{0x746a68, 0x464040, 0x2e2a2a, 0x121010}, 0.10, 6},   // dark wood
        {{0x7272cc, 0x4848a0, 0x303068, 0x121228}, 0.08, 1},   // velvet
        {{0xa87c5c, 0x7a5038, 0x4a2e20, 0x1c100c}, 0.14, 7},   // boards
        {{0xb0ec88, 0x62b044, 0x3a8232, 0x183c18}, 0.03, 1},   // green paper
        {{0xff9a88, 0xe84e40, 0xaa322a, 0x501410}, 0.03, 1},   // red paper
    };
    Pixels picture{kChestPaintWide, kChestPaintTall, std::vector<uint8_t>(static_cast<size_t>(4 * kChestPaintWide * kChestPaintTall), 255)};
    const NoiseField noise(64, 64, 77);
    for (int y = 0; y < kChestPaintTall; y++) {
        for (int x = 0; x < kChestPaintWide; x++) {
            const auto& ramp = kRamps[x / kChestPatch];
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
