#include "view/chest.h"

#include <algorithm>
#include <cmath>
#include <vector>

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
          is_large_(kind.wide > 20), lip_(is_large_ ? 2.6 : 1.6) {}
    void make(ShapeFaces& to);

private:
    // Faces come in this order, those of the front and of the lid from the far ones to the near ones.
    enum Turn { kInside, kSides, kRims, kFront, kLidSides, kLid };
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
    // A bar of metal on the front, from one place to another. It stands out so far.
    void add_bar(Turn turn, Paint paint, double left, double right, double low, double top, double out, double nearer = 0);
    void add_inside();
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
    void add_wrapping();
    void add_bow(double z);

    const ChestKind& kind_;
    const double wide_, deep_, high_, base_, open_;
    const bool is_large_;
    const double lip_;  // the upright edge of the lid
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

void Maker::add_bar(Turn turn, Paint paint, double left, double right, double low, double top, double out, double nearer) {
    constexpr double kEdge = 0.42;
    const double l = left + kEdge, r = right - kEdge, t = top - kEdge, b = low + kEdge;
    // Its lower part is in the shadow of the lid.
    const double dark = 0.10 * (1 - std::clamp(top / high_, 0.0, 1.0));
    add(turn, paint, {left, 0, top}, {right, 0, top}, {l, out, t}, {r, out, t}, 0.16 + dark, 0.24 + dark, nearer + 0.3);
    add(turn, paint, {left, 0, top}, {l, out, t}, {left, 0, low}, {l, out, b}, 0.22, 0.36, nearer + 0.2);
    add(turn, paint, {r, out, t}, {right, 0, top}, {r, out, b}, {right, 0, low}, 0.48, 0.64, nearer + 0.2);
    add(turn, paint, {l, out, t}, {r, out, t}, {l, out, b}, {r, out, b}, 0.36 + dark, 0.54 + dark, nearer + 0.3);
    add(turn, paint, {l, out, b}, {r, out, b}, {left, 0, low}, {right, 0, low}, 0.72, 0.88, nearer + 0.2);
}

// --- The box ---------------------------------------------------------------------------------------------------------

void Maker::add_inside() {
    constexpr double kThick = 0.9, kFloor = 0.8;
    const double back = -deep_ + kThick, front = -kThick;
    const Paint lining = ChestKind::kVelvet;
    add(kInside, lining, {0, back, base_}, {wide_, back, base_}, {0, back, kFloor}, {wide_, back, kFloor}, 0.42, 0.90);
    add(kInside, lining, {0, back, kFloor}, {wide_, back, kFloor}, {0, front, kFloor}, {wide_, front, kFloor}, 0.90, 0.38);
    const auto rim = [&](double left, double far, double right, double near, double tone) {
        add(kRims, kind_.rim, {left, far, base_}, {right, far, base_}, {left, near, base_}, {right, near, base_}, tone, tone + 0.10);
    };
    rim(0, -deep_, wide_, back, 0.30);
    rim(0, back, kThick, front, 0.22);
    rim(wide_ - kThick, back, wide_, front, 0.22);
    rim(0, front, wide_, 0, 0.10);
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

void Maker::add_lid() {
    constexpr double kPieces = 6, kLine = 0.8;
    const double band = is_large_ ? 2.4 : 2.0;
    // Its ends
    for (int piece = 0; piece < static_cast<int>(kPieces); piece++) {
        const Way near = on_lid(0, piece / kPieces, 0, 0).at, far = on_lid(0, (piece + 1) / kPieces, 0, 0).at;
        const Way right{wide_, 0, 0}, near_foot{0, near.y, base_}, far_foot{0, far.y, base_};
        add(kLidSides, ChestKind::kBoard, far, near, far_foot, near_foot, 0.35, 0.60);
        add(kLidSides, ChestKind::kBoard, near + right, far + right, near_foot + right, far_foot + right, 0.35, 0.60);
    }
    std::vector<double> bands{0};  // where each of them begins
    if (is_large_) bands.insert(bands.end(), {8.6, wide_ - 8.6 - band});
    else bands.push_back(wide_ / 2 - 1.2);
    bands.push_back(wide_ - band);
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

// What one sees of it when it is open: its lining and its edge.
void Maker::add_mouth() {
    constexpr int kPieces = 8;
    constexpr double kThick = 0.9;
    for (int piece = 0; piece < kPieces && !kind_.is_present; piece++) {
        const double first = piece / static_cast<double>(kPieces), last = (piece + 1) / static_cast<double>(kPieces);
        const auto tone = [](double part) { return 0.45 + 0.40 * std::sin(kPi * part); };
        Spot spots[4] = {on_lid(0, first, -kThick, tone(first)), on_lid(wide_, first, -kThick, tone(first)), on_lid(0, last, -kThick, tone(last)),
                         on_lid(wide_, last, -kThick, tone(last))};
        for (Spot& spot : spots) spot.faces = spot.faces * -1;
        add(kLid, ChestKind::kVelvet, spots, -4);
    }
    if (!kind_.is_present) {
        const double front = -kThick, back = -deep_ + kThick, top = base_ + lip_;
        add(kLid, ChestKind::kVelvet, {0, front, base_}, {wide_, front, base_}, {0, front, top}, {wide_, front, top}, 0.40, 0.46, -4);
        add(kLid, ChestKind::kVelvet, {0, back, top}, {wide_, back, top}, {0, back, base_}, {wide_, back, base_}, 0.46, 0.60, -4);
    }
    if (kind_.is_present) add(kLid, ChestKind::kVelvet, {0, 0, base_ + 1.6}, {wide_, 0, base_ + 1.6}, {0, -deep_, base_ + 1.6}, {wide_, -deep_, base_ + 1.6}, 0.5, 0.8, -4);
    const auto edge = [&](double left, double near, double right, double far) {
        add(kLid, kind_.rim, {left, near, base_}, {right, near, base_}, {left, far, base_}, {right, far, base_}, 0.16, 0.28, 2);
    };
    edge(0, 0, wide_, -kThick);
    edge(0, -kThick, kThick, -deep_ + kThick);
    edge(wide_ - kThick, -kThick, wide_, -deep_ + kThick);
    edge(0, -deep_ + kThick, wide_, -deep_);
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
            if (towards_camera(cross(right, down)) < 0) std::swap(spots[0], spots[1]), std::swap(spots[2], spots[3]);
            add(kLid, kind_.bow, spots, 8);
        }
    }
    const double r = 1.1, top = z + 2.6;
    add(kLid, kind_.bow, {middle - r, y - r, top}, {middle + r, y - r, top}, {middle - r, y + r, top}, {middle + r, y + r, top}, 0.08, 0.20, 12);
    add(kLid, kind_.bow, {middle - r, y + r, top}, {middle + r, y + r, top}, {middle - r, y + r * 1.2, z}, {middle + r, y + r * 1.2, z}, 0.45, 0.75, 12);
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
