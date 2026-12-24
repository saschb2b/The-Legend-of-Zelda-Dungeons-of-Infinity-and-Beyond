#include "view/castle.h"

#include <cmath>

#include "view/cells.h"
#include "view/masonry.h"
#include "view/place_parts.h"

namespace beyond {

namespace {

namespace parts = place_parts;
using Stuff = Masonry::Stuff;

constexpr double kFoot = kLowerFloor;  // everything stands in the water

// The castle is the right half of the picture. It lies on the second canvas for scenery.
Stuff stuff(const Area& part, Matter::Kind matter = Matter::kStone) {
    Stuff made;
    made.part = {part.x - 352, part.y, part.width, part.height};
    made.matter = matter;
    return made;
}
Stuff lit(const Area& part) {
    Stuff made = stuff(part);
    made.shines = true;
    return made;
}

Stuff merlons() {
    Stuff made = stuff(parts::kMerlon);
    made.kinds = 4;
    return made;
}
Stuff slates() {
    Stuff made = stuff(parts::kSlates, Matter::kWet);
    made.again = parts::kSlatesAgain;
    return made;
}

struct Tower {
    double x, y, radius, high;
    double roof;    // how high that is
    Area part;
    bool gallery;   // with battlements around the foot of the roof
};
constexpr double kM = Castle::kMiddle;
// From the back to the front. Those further away stand where no name lies over them.
constexpr Tower kFar[] = {
    {kM - 292, -24, 15, 96, 40, parts::kSmall, false},
    {kM + 300, -26, 19, 112, 48, parts::kGreat, true},
    {kM - 402, -10, 19, 92, 42, parts::kGreat, true},
    {kM + 410, -6, 16, 84, 40, parts::kSmall, false},
};
constexpr Tower kNear[] = {
    {kM - 166, 38, 23, 112, 50, parts::kGreat, true},
    {kM + 166, 38, 23, 112, 50, parts::kGreat, true},
    {kM - 256, 40, 18, 70, 34, parts::kSmall, false},
    {kM + 256, 40, 18, 70, 34, parts::kSmall, false},
    {kM - 356, 38, 22, 96, 44, parts::kGreat, true},
    {kM + 356, 38, 22, 96, 44, parts::kGreat, true},
};
constexpr double kGateAside = 30, kGateRadius = 17, kGateHigh = 48, kGateRow = 51;  // the two towers at the gate

void add_tower(Masonry& masonry, const Tower& tower) {
    const Stuff roof = slates(), front = merlons(), top = stuff(parts::kTop), tip = stuff(parts::kLead, Matter::kIron);
    const double wide = tower.radius + 3.5;
    masonry.tower(tower.x, tower.y, tower.radius, kFoot, tower.high, lit(tower.part));
    if (!tower.gallery) {
        masonry.cone(tower.x, tower.y, wide, tower.high - 1, tower.high + tower.roof, roof);
        masonry.tower(tower.x, tower.y, 1, tower.high + tower.roof - 3, tower.high + tower.roof + 5, tip);
        return;
    }
    // A gallery on small arches, and in its middle the drum that carries the roof
    constexpr double kRing = 11, kDrum = 12;
    const double floor = tower.high + 2, inner = tower.radius - 4;
    masonry.disc(tower.x, tower.y, inner - 1, wide, floor, stuff(parts::kRound));
    masonry.crown(tower.x, tower.y, wide, floor, true, front, top);
    Stuff drum = lit(tower.part);
    drum.row = 6;
    masonry.tower(tower.x, tower.y, inner, floor, floor + kDrum, drum);
    masonry.cone(tower.x, tower.y, inner + 4, floor + kDrum - 1, floor + kDrum + tower.roof, roof);
    masonry.tower(tower.x, tower.y, 1.2, floor + kDrum + tower.roof - 3, floor + kDrum + tower.roof + 6, tip);
    masonry.tower(tower.x, tower.y, wide, floor - kRing, floor, stuff(parts::kRing));
    masonry.crown(tower.x, tower.y, wide, floor, false, front, top);
}

void add_wall(Masonry& masonry, double x0, double x1) {
    constexpr double kHigh = 36;
    masonry.level(x0, x1, Castle::kBack, Castle::kFront, kHigh, stuff(parts::kTop));
    masonry.battlements(x0, x1, Castle::kFront, kHigh, merlons(), stuff(parts::kTop));
    masonry.wall(x0, x1, Castle::kFront, kFoot, kHigh, stuff(parts::kWall));
}

void add_gate(Masonry& masonry) {
    constexpr double kHigh = 40, kTall = kGateHigh, kRadius = kGateRadius, kSouth = kGateRow;
    const double half = parts::kGate.width / 2.0;
    masonry.level(kM - half, kM + half, Castle::kBack, Castle::kGateDoor, kHigh, stuff(parts::kTop));
    masonry.battlements(kM - half + 3, kM + half - 3, Castle::kGateDoor, kHigh, merlons(), stuff(parts::kTop));
    masonry.wall(kM - half, kM + half, Castle::kGateDoor, kFoot, kHigh, stuff(parts::kGate));
    for (const int side : {-1, 1}) {
        const double x = kM + side * kGateAside;
        masonry.tower(x, kSouth, kRadius, kFoot, kTall, lit(parts::kGateTower));
        masonry.disc(x, kSouth, 0, kRadius + 3, kTall + 2, stuff(parts::kRound));
        masonry.crown(x, kSouth, kRadius + 3, kTall + 2, true, merlons(), stuff(parts::kTop));
        masonry.tower(x, kSouth, kRadius + 3, kTall - 9, kTall + 2, stuff(parts::kRing));
        masonry.crown(x, kSouth, kRadius + 3, kTall + 2, false, merlons(), stuff(parts::kTop));
    }
}

// The windows in the pictures of towers, as they are painted there: column and row of their middle.
struct Painted {
    const Area* part;
    int column, row;
};
constexpr Painted kPainted[] = {{&parts::kGreat, 23, 27}, {&parts::kGreat, 49, 65}, {&parts::kSmall, 29, 21}, {&parts::kGateTower, 27, 21}};

}  // namespace

void add_castle(PropBuilder& builder, int group, int row) {
    Masonry masonry(builder, group, row);
    for (const Tower& tower : kFar) add_tower(masonry, tower);
    constexpr double kEnd = 600;
    add_wall(masonry, kM - kEnd, kM - 30);
    add_wall(masonry, kM + 30, kM + kEnd);
    for (const Tower& tower : kNear) add_tower(masonry, tower);
    add_gate(masonry);
    // The holders of its torches. A side of them goes back to the wall.
    for (const Torch& torch : castle_torches()) {
        const Stuff holder = stuff(parts::kHolder, Matter::kIron);
        const double half = parts::kHolder.width / 2.0, low = torch.z - parts::kHolder.height;
        for (const int side : {-1, 1}) {
            Stuff arm = holder;
            arm.from = 3;
            masonry.side(torch.x + side * 2, torch.y - 3, torch.y, low + 2, torch.z - 2, side < 0, arm);
        }
        masonry.wall(torch.x - half, torch.x + half, torch.y, low, torch.z, holder);
    }
}

std::vector<CastleTower> castle_towers() {
    std::vector<CastleTower> towers;
    for (const int side : {-1, 1}) towers.push_back({kM + side * kGateAside, kGateRow, kGateRadius, kGateRadius + 3, kGateHigh + 2, 0, 0, 0});
    for (const Tower& tower : kNear) {
        const double eaves = tower.high + (tower.gallery ? 13 : -1);
        towers.push_back({tower.x, tower.y, tower.radius, tower.radius + 3, tower.high + 2, tower.radius + (tower.gallery ? 0 : 3.5), eaves, eaves + tower.roof + 1});
    }
    return towers;
}

std::vector<Torch> castle_torches() {
    std::vector<Torch> torches;
    constexpr double kBeside = 100, kOff = 3.2;
    for (const int side : {-1, 1}) {
        // On the side of the towers that is turned to the gate
        constexpr double kTurned = 11;
        torches.push_back({kM + side * (kGateAside - kTurned), kGateRow + std::sqrt(kGateRadius * kGateRadius - kTurned * kTurned) + kOff, 24, true});
        torches.push_back({kM + side * kBeside, Castle::kFront + kOff, 19, false});
    }
    return torches;
}

std::vector<LitWindow> castle_windows() {
    std::vector<LitWindow> windows;
    const auto add = [&](double x, double y, double radius, double high, const Area& part) {
        for (const Painted& painted : kPainted) {
            if (painted.part->x != part.x || painted.part->y != part.y) continue;
            const double turn = (painted.column / static_cast<double>(part.width) - 0.5) * 3.14159265;
            windows.push_back({x + std::sin(turn) * radius, y + std::cos(turn) * radius, high - painted.row});
        }
    };
    for (const Tower& tower : kNear) add(tower.x, tower.y, tower.radius, tower.high, tower.part);
    for (const int side : {-1, 1}) add(kM + side * kGateAside, kGateRow, kGateRadius, kGateHigh, parts::kGateTower);
    return windows;
}

}  // namespace beyond
