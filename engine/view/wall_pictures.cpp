#include "view/wall_pictures.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/carving_faces.h"
#include "view/carvings.h"
#include "view/matter.h"
#include "view/solids.h"
#include "view/wall_roots.h"

namespace beyond {

namespace {

constexpr double kDeep = Walls::kDeep * kTile;

// --- Lights: two stones at the sides, and between them two bowls in front of a niche ----------------------------------

constexpr double kWide = 32, kBelow = 8;  // the drawing of one leaves out the first rows of the wall
constexpr double kStoneWide = 8, kBowls[WallPicture::kFlames] = {11.5, 20.5};
constexpr Carving kStones{16, 8, Carving::kMirrored,
    "2445...."
    "2445...."
    "2445...."
    "2334...."
    "2555...."
    "2444...."
    "2333...4"
    "2333...4", Matter::kStone, Matter::kStone, 0, 0};

// A bowl from its rim to its foot: the row in the drawing, half its width in the room and in the drawing, how far it has come towards the
// foot that both share, and the light from above.
struct Ring {
    double row, wide, shown, towards, light;
};
constexpr Ring kRings[] = {{18.3, 4.2, 3.0, 0, 1}, {19.8, 3.9, 2.9, 0, 0.86}, {21.4, 2.8, 1.6, 0.4, 0.70}, {23.6, 1.3, 0.6, 1.4, 0.55}};
constexpr int kBands = static_cast<int>(std::size(kRings)) - 1, kSides = 6;
constexpr double kInner = 3.3, kFilled = 0.8;  // half the width inside, and how far below the rim it is filled

class LightFaces {
public:
    LightFaces(const WallFrame& frame, bool lit, std::vector<Corner>& to) : frame_(frame), lit_(lit), to_(to), along_(frame.way(1, 0, 0)), out_(frame.way(0, 0, 1)) {
        const double size = std::hypot(out_.x, out_.y);
        out_ = {out_.x / size, out_.y / size, 0};
    }
    // Two bowls without a wall behind them
    void add_free();
    void add();

private:
    struct Seen { double along, row; };  // the place of the drawing that has the colour
    void put(const WallFrame::Place& at, const WallFrame::Place& way, double light, int matter, const Seen& seen) {
        const WallFrame::Shown shown = frame_.shown(seen.along, seen.row);
        to_.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(way.x, way.y, 255 * light, matter),
                       static_cast<float>(shown.u), static_cast<float>(shown.v)});
    }
    // A direction over the floor: from one side at the wall, straight away from it, to the other side.
    WallFrame::Place turned(int side) const {
        constexpr double kPi = 3.14159265;
        const double along = -std::cos(kPi * side / kSides), out = std::sin(kPi * side / kSides);
        return {along_.x * along + out_.x * out, along_.y * along + out_.y * out, 0};
    }
    WallFrame::Place around(double middle, double row, int side, double wide) const {
        const WallFrame::Place at = frame_.at(middle, row, 0), way = turned(side);
        return {at.x + way.x * wide, at.y + way.y * wide, at.z};
    }
    void add_niche();
    void add_bowl(int number);
    void add_stones(int first, int last) { add_carving(kStones, frame_, {0, kBelow, 0, 1, first, last}, 0, to_); }

    const WallFrame& frame_;
    const bool lit_;
    std::vector<Corner>& to_;
    WallFrame::Place along_, out_;  // over the floor
};

// The flames and bowls are in the picture as well. Between them one sees the niche alone.
void LightFaces::add_niche() {
    constexpr double kFree = 15.5, kLast = 20.5;
    constexpr double kAlong[] = {kStoneWide - 1, kStoneWide + 3, kWide - kStoneWide - 3, kWide - kStoneWide + 1}, kRows[] = {kBelow, 12, 20, kDeep};
    constexpr double kAcross[] = {0.55, 0.95, 0.95, 0.55}, kDown[] = {0.62, 1, 0.95, 0.80};
    const WallFrame::Place way = frame_.way(0, 0, 1);
    const auto place = [&](int across, int down) { return std::clamp(kAlong[across], frame_.first(kRows[down]), frame_.last(kRows[down])); };
    for (int at = 0; at < 9; at++) {
        if (place(at % 3, at / 3) >= place(at % 3 + 1, at / 3)) continue;
        for (int i = 0; i < 4; i++) {
            const int across = at % 3 + i % 2, down = at / 3 + i / 2;
            put(frame_.at(place(across, down), kRows[down], 0.1), way, kAcross[across] * kDown[down], Matter::kStone,
                {kFree, std::clamp(kRows[down], kBelow + 0.5, kLast)});
        }
    }
}

void LightFaces::add_bowl(int number) {
    if (!WallPicture::has_flame(frame_, number)) return;
    const double middle = kBowls[number], towards = number ? -1 : 1;
    const auto shown = [&](const Ring& ring, int side) { return middle + towards * ring.towards - std::cos(3.14159265 * side / kSides) * ring.shown; };
    for (int side = 0; side < kSides; side++) {
        // The far side of one is never seen.
        if (turned(side).y + turned(side + 1).y < -0.2) continue;
        for (int band = kBands - 1; band >= 0; band--) {
            for (int i = 0; i < 4; i++) {
                const Ring& ring = kRings[band + i / 2];
                put(around(middle + towards * ring.towards, ring.row, side + i % 2, ring.wide), turned(side + i % 2), ring.light, Matter::kIron,
                    {shown(ring, side + i % 2), ring.row});
            }
        }
    }
    const Ring& rim = kRings[0];
    const WallFrame::Place up{0, 0, 1};
    for (int side = 0; side < kSides; side++) {
        for (int i = 0; i < 4; i++) {
            WallFrame::Place at = around(middle, rim.row, side + i % 2, i / 2 ? kInner : 0);
            at.z -= kFilled;
            if (lit_) put(at, up, 1, Matter::kFire, {middle, 17.5});
            else put(at, up, 0.5, Matter::kEarth, {15.5, 20.5});
        }
    }
    for (int side = 0; side < kSides; side++) {
        for (int i = 0; i < 4; i++) {
            put(around(middle, rim.row, side + i % 2, i / 2 ? rim.wide : kInner), up, 1, Matter::kIron, {shown(kRings[1], side + i % 2), 19.5});
        }
    }
}

void LightFaces::add_free() {
    for (int number = 0; number < WallPicture::kFlames; number++) {
        for (const double south : {-1.0, 1.0}) {
            out_ = {0, south, 0};
            add_bowl(number);
        }
    }
}

void LightFaces::add() {
    constexpr int kHalf = 8, kAll = 16;
    add_niche();
    if (frame_.side() == WallFrame::kNorth || frame_.side() == WallFrame::kSouth) {
        add_stones(0, kAll - 1);
        add_bowl(0);
        add_bowl(1);
        return;
    }
    // From the north to the south
    const int first = frame_.side() == WallFrame::kWest ? 1 : 0;
    add_stones(first * kHalf, first * kHalf + kHalf - 1);
    add_bowl(first);
    add_bowl(1 - first);
    add_stones((1 - first) * kHalf, (1 - first) * kHalf + kHalf - 1);
}

}  // namespace

const WallPicture kWallPictureTable[kWallPictures] = {
    {"sWallLightT_Back", WallPicture::kLit, WallFrame::kNorth}, {"sWallLightB_Back", WallPicture::kLit, WallFrame::kSouth},
    {"sWallLightL_Back", WallPicture::kLit, WallFrame::kWest}, {"sWallLightR_Back", WallPicture::kLit, WallFrame::kEast},
    {"sWallLightT_Off", WallPicture::kDark, WallFrame::kNorth}, {"sWallLightB_Off", WallPicture::kDark, WallFrame::kSouth},
    {"sWallLightL_Off", WallPicture::kDark, WallFrame::kWest}, {"sWallLightR_Off", WallPicture::kDark, WallFrame::kEast},
    {"sCurtain_Top", WallPicture::kCurtain, WallFrame::kNorth}, {"sCurtain_Bottom", WallPicture::kCurtain, WallFrame::kSouth},
    {"sCurtain_Left", WallPicture::kCurtain, WallFrame::kWest}, {"sCurtain_Right", WallPicture::kCurtain, WallFrame::kEast},
    {"sCurtain_Top_Open", WallPicture::kCut, WallFrame::kNorth}, {"sCurtain_Bottom_Open", WallPicture::kCut, WallFrame::kSouth},
    {"sCurtain_Left_Open", WallPicture::kCut, WallFrame::kWest}, {"sCurtain_Right_Open", WallPicture::kCut, WallFrame::kEast},
    {"sCurtain_Top_Open_Secret", WallPicture::kCutOverDoor, WallFrame::kNorth}, {"sCurtain_Bottom_Open_Secret", WallPicture::kCutOverDoor, WallFrame::kSouth},
    {"sCurtain_Left_Open_Secret", WallPicture::kCutOverDoor, WallFrame::kWest}, {"sCurtain_Right_Open_Secret", WallPicture::kCutOverDoor, WallFrame::kEast},
};

const WallPicture& WallPicture::put_out() const {
    for (const WallPicture& other : kWallPictureTable) {
        if (kind == kLit && other.kind == kDark && other.side == side) return other;
    }
    return *this;
}

bool WallPicture::find_frame(const Walls& walls, double left, double top, WallFrame& frame) const {
    if (is_light()) {
        frame = WallFrame(side, side == WallFrame::kWest ? left - kBelow : left, side == WallFrame::kNorth ? top - kBelow : top, kWide, kDeep);
        return frame.hang(walls) || frame.stand(walls, kRings[kBands].row);
    }
    // It reaches down to the floor in front of the wall. In the middle there may be a door.
    constexpr double kSize = 32, kBeside = 4;
    frame = WallFrame(side, left, top, kSize, kSize);
    if (!frame.hang(walls, kBeside, kDeep)) return false;
    frame.gather();
    return true;
}

int WallPicture::shape_of(const WallFrame& frame) const {
    return is_light() ? 0 : static_cast<int>(std::lround((frame.left() + frame.top()) / frame.wide())) & 1;
}

void WallPicture::add_faces(const WallFrame& frame, int shape, std::vector<Corner>& to) const {
    constexpr double kBeforePosts = 3;
    if (is_light() && frame.is_standing()) LightFaces(frame, kind == kLit, to).add_free();
    else if (is_light()) LightFaces(frame, kind == kLit, to).add();
    else add_roots(frame, {kind != kCurtain, shape == 1, kind == kCutOverDoor ? kBeforePosts : 0}, to);
}

bool WallPicture::has_flame(const WallFrame& frame, int number) {
    const Ring& rim = kRings[0];
    return frame.is_wall(kBowls[number] - rim.wide, rim.row) && frame.is_wall(kBowls[number] + rim.wide, rim.row);
}

WallFrame::Place WallPicture::flame(const WallFrame& frame, int number) {
    constexpr double kBefore = 2;
    return frame.at(kBowls[number], kRings[0].row, frame.is_standing() ? 0 : kBefore);
}

}  // namespace beyond
