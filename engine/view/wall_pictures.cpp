#include "view/wall_pictures.h"

#include <algorithm>
#include <cmath>

#include "view/arcade_neon.h"
#include "view/gate_arch.h"
#include "view/modeller.h"
#include "view/wall_lights.h"

namespace beyond {

namespace {

constexpr double kDeep = Walls::kDeep * kTile;

constexpr double kWide = 32, kBelow = 8;  // the drawing of a light leaves out the first rows of the wall
constexpr double kFoot = 23.6;            // the row of its foot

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
    {"sNovaArcade_Neon_Gates", WallPicture::kNeon, WallFrame::kNorth}, {"sNovaArcade_Neon_Cucco", WallPicture::kNeon, WallFrame::kNorth},
    {"sNovaArcade_Neon_Sword", WallPicture::kNeon, WallFrame::kNorth}, {"sNovaArcade_Neon_Heart", WallPicture::kNeon, WallFrame::kWest},
    {"sNovaArcade_Neon_Rupee", WallPicture::kNeon, WallFrame::kWest}, {"sNovaArcade_Neon_Boomerang", WallPicture::kNeon, WallFrame::kEast},
    {"sNovaArcade_Neon_Arrow", WallPicture::kNeon, WallFrame::kEast},
    {"sNovaArcade_Neon_LineWest", WallPicture::kNeon, WallFrame::kWest}, {"sNovaArcade_Neon_LineEast", WallPicture::kNeon, WallFrame::kEast},
    {"sNovaArcade_Neon_LineLeft", WallPicture::kNeon, WallFrame::kSouth}, {"sNovaArcade_Neon_LineRight", WallPicture::kNeon, WallFrame::kSouth},
};

const WallPicture& WallPicture::put_out() const {
    for (const WallPicture& other : kWallPictureTable) {
        if (kind == kLit && other.kind == kDark && other.side == side) return other;
    }
    return *this;
}

void WallPicture::corner_of(double& x, double& y) const {
    const bool aside = side == WallFrame::kWest || side == WallFrame::kEast;
    const double outwards = side == WallFrame::kNorth || side == WallFrame::kWest ? -8 : 24;
    x -= aside ? outwards : 16;
    y -= aside ? 16 : outwards;
}

bool WallPicture::find_frame(const Walls& walls, double left, double top, WallFrame& frame) const {
    if (is_light()) {
        frame = WallFrame(side, side == WallFrame::kWest ? left - kBelow : left, side == WallFrame::kNorth ? top - kBelow : top, kWide, kDeep);
        WallFrame upright = frame;
        const bool hangs = frame.hang(walls);
        // South of a lower floor another piece of wall may be near, which ends before it gets here.
        if (hangs && std::fmax(frame.last(0), frame.last(kDeep)) > 0 && std::fmin(frame.first(0), frame.first(kDeep)) < kWide) return true;
        if (!upright.stand(walls, kFoot)) return hangs;
        frame = upright;
        return true;
    }
    if (kind == kNeon) {
        const NeonSize size = size_of_neon(sprite);
        frame = WallFrame(side, side == WallFrame::kEast ? left + size.on_floor : left, side == WallFrame::kSouth ? top + size.on_floor : top, size.wide, kDeep);
        return frame.hang(walls);
    }
    // It reaches down to the floor in front of the wall. In the middle there may be a door.
    constexpr double kSize = 32, kBeside = 4;
    frame = WallFrame(side, left, top, kSize, kSize);
    if (!frame.hang(walls, kBeside, kDeep)) return false;
    frame.gather();
    frame.set_back();
    return true;
}

Rectangle WallPicture::coloured(const WallFrame& frame) const {
    constexpr double kStrands = 21;  // the strands of a curtain have those above (wall_roots.cpp)
    const double rows = is_light() ? kDeep : kind == kNeon ? kDeep + size_of_neon(sprite).on_floor : kStrands;
    const WallFrame::Shown one = frame.shown(0, 0), other = frame.shown(frame.wide(), rows);
    return {static_cast<float>(std::min(one.u, other.u)), static_cast<float>(std::min(one.v, other.v)), static_cast<float>(std::max(one.u, other.u)), static_cast<float>(std::max(one.v, other.v))};
}

int WallPicture::shape_of(const WallFrame& frame, int wall_kind) const {
    return is_light() ? wall_kind + 1 : kind == kNeon ? 0 : static_cast<int>(std::lround((frame.left() + frame.top()) / frame.wide())) & 1;
}

void WallPicture::add_faces(const WallFrame& frame, int shape, bool fine, std::vector<Corner>& to, const RootFall& fall, int gate) const {
    constexpr double kBeforePosts = 3, kComes = 5;  // steps in which one that falls gets so far out
    if (is_light()) {
        const size_t first = to.size();
        Modeller model(light_space(frame), fine, to);
        build_wall_light(model, frame, kind == kLit, shape - 1);
        if (kind == kLit) light_its_stones(frame, to, first);
        frame.cut(to);
    } else if (kind == kNeon) {
        add_neon(sprite, frame, fine, to);
    } else {
        const size_t first = to.size();
        add_roots(frame, {kind != kCurtain, shape % 2 == 1, kind == kCutOverDoor ? kBeforePosts * std::min((fall.step + 1) / kComes, 1.0) : 0, fine, fall, RootFires::of(shape / 2)}, to);
        if (gate) {
            const WallFrame::Place foot = frame.at(16, frame.tall(), 0);
            const double size = static_cast<double>(gate) / Door::kWide;
            enlarge_gate({foot.x, foot.y, foot.z}, to, size, first);
        }
    }
}

bool WallPicture::has_flame(const WallFrame& frame, int number) {
    constexpr double kBowl = 4.2, kRow = 18, kAlong[kFlames] = {11.1, 20.9};
    return frame.is_wall(kAlong[number] - kBowl, kRow) && frame.is_wall(kAlong[number] + kBowl, kRow);
}

Vector WallPicture::flame(const WallFrame& frame, int number) { return place_of_flame(frame, number); }

double WallPicture::flame_height(const WallFrame& frame) { return height_of_flame(frame); }

}  // namespace beyond
