// What hangs on the walls of rooms, each in the middle of a wall that is as long as one likes.
#include <utility>

#include "catalogue/gather.h"
#include "catalogue/hall.h"
#include "view/arcade_neon.h"
#include "view/carvings.h"
#include "view/door_carvings.h"
#include "view/trophies.h"
#include "view/wall_pictures.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {

constexpr const char* kSideNames[] = {"", "on a southern wall", "on a western wall", "on an eastern wall"};

// Decoration: a model that is as wide as its drawing, whose upper `deep` rows are on the wall
Build on_wall(Model model, int wide, int tall, WallFrame::Side side = WallFrame::kNorth) {
    return [=](bool fine, Built& to) {
        const Dot at = middle_of(side, wide);
        WallFrame frame(side, at.x, at.y, wide, tall);
        frame.hang(walls_of_hall(), wide / 2.0, kDeep);
        frame.set_back();
        Modeller modeller(space_on_wall(frame), fine, to.seen), flat = modeller.laid({0, 0, 0}, {0, 1, 0}, {0, 0, 1});
        model(flat);
        bring_home(frame, to);
    };
}

void add_murals(Bodies& to) {
    // Where the sheet has them: for every kind of floor six rows, and for each of two styles ten columns
    constexpr int kFirst = 132, kStyle = 10, kTop = 4, kRows = 6, kWide = 4;
    const auto add = [&](int left, int top, int columns, int rows, Model model, bool on_all = false) {
        if (!model) return;
        Body body;
        body.key = at("hanging", left, top);
        body.place = Body::kHangs;
        body.drawing = drawing_of(left, top, columns, rows);
        if (on_all) body.also = {drawing_of(left, top + rows, columns, rows), drawing_of(left + columns, top, rows, columns), drawing_of(left + columns + rows, top, rows, columns)};
        body.build = on_wall(model, columns * kTile, rows * kTile);
        to.push_back(std::move(body));
    };
    for (int at = 0; at < kFloorKinds * kMuralStyles; at++) {
        const int kind = at / kMuralStyles, style = at % kMuralStyles;
        add(kFirst + style * kStyle, kTop + kind * kRows, kWide, Walls::kDeep, find_mural_model(kind, style), true);
    }
    for (const int style : {0, 1}) add(118 + style * 8, 84, 8, Walls::kDeep, find_great_mural_model(style));
    // What guards the door to a boss: pillars in pairs, and the halves of a head
    for (int at = 0; at < 6; at++) add(40 + at * 2, 0, 2, 4, find_guard_model(static_cast<GuardLook>(at / 2), at % 2 == 1));
    for (int at = 0; at < 2; at++) add(74 + at * 3, 0, 3, 4, find_guard_model(GuardLook::kHead, at % 2 == 1));
}

void add_pictures(Bodies& to) {
    for (const WallPicture& picture : kWallPictureTable) {
        const bool light = picture.is_light(), neon = picture.kind == WallPicture::kNeon;
        // Every kind of walls has a light of its own, and there are two curtains of each kind.
        for (int shape = 0; shape < (light ? kWallKinds : neon ? 1 : 2); shape++) {
            if (light && shape && picture.side != WallFrame::kNorth) continue;  // on the others only that of the castle
            Body body;
            body.key = std::string("hung ") + picture.sprite;
            body.place = Body::kHangs;
            body.state = light ? area_of(shape) : shape ? "the other" : "";
            const char* const more = picture.kind == WallPicture::kDark ? "dark" : picture.kind == WallPicture::kCut ? "cut" : picture.kind == WallPicture::kCutOverDoor ? "cut, over a door" : "";
            for (const char* const one : {more, neon ? "" : kSideNames[picture.side]}) {
                if (*one) body.state += (body.state.empty() ? "" : ", ") + std::string(one);
            }
            body.drawing.kind = GameDrawing::kSprite;
            body.drawing.name = picture.sprite;
            if (picture.is_curtain()) body.drawing.frame = 2;  // The first two are of cloth, and no floor of the game has them. The roots of the ruins are the fourth.
            body.build = [&picture, shape, light, neon](bool fine, Built& built) {
                const NeonSize size = neon ? size_of_neon(picture.sprite) : NeonSize{};
                Dot at = middle_of(picture.side, neon ? size.wide : 32);
                // The drawing of a light begins one tile below the upper edge of the wall, and that of the others ends on the floor before it.
                const double before = light ? 0 : neon ? size.on_floor : kTile;
                if (picture.side == WallFrame::kNorth && light) at.y += kTile;
                if (picture.side == WallFrame::kWest && light) at.x += kTile;
                if (picture.side == WallFrame::kSouth) at.y -= before;
                if (picture.side == WallFrame::kEast) at.x -= before;
                WallFrame frame;
                if (!picture.find_frame(walls_of_hall(), at.x, at.y, frame)) return;
                picture.add_faces(frame, light ? shape + 1 : shape, fine, built.seen);
                bring_home(frame, built);
            };
            to.push_back(std::move(body));
        }
    }
}

void add_all_trophies(Bodies& to) {
    for (int kind = 0; kind < Trophy::kKinds; kind++) {
        Body body;
        body.key = "trophy " + std::to_string(kind);
        body.place = Body::kHangs;
        std::vector<int> tiles;
        for (int at = 0; at < Trophy::kColumns * Trophy::kRows; at++) tiles.push_back(Trophy::tile(kind, at));
        body.drawing = drawing_of(std::move(tiles), Trophy::kColumns);
        body.build = [kind](bool fine, Built& built) {
            constexpr double kHigh = 30;
            Modeller modeller(space_on_floor(0, 0, 0, 0, 0), fine, built.seen), upright = modeller.upright({0, 0, kHigh});
            add_trophy(upright, kind);
            built.ground = {{0, 0, kHigh}, {1, 0, 0}, {0, 0, -1}};
        };
        to.push_back(std::move(body));
    }
}

}  // namespace

void add_hangings(Bodies& to) {
    add_murals(to);
    add_pictures(to);
    add_all_trophies(to);
}

}  // namespace beyond
