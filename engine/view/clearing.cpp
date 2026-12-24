#include "view/clearing.h"

#include <algorithm>
#include <cmath>

#include "view/castle.h"
#include "view/chance.h"
#include "view/flora.h"
#include "view/masonry.h"
#include "view/place_parts.h"
#include "view/planter.h"
#include "view/plants.h"
#include "view/water.h"

namespace beyond {

namespace {

namespace parts = place_parts;

double smooth(double low, double high, double at) {
    const double part = std::clamp((at - low) / (high - low), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// --- The ground ------------------------------------------------------------------------------------------------------

class Ground {
public:
    explicit Ground(Relief& relief) : relief_(relief) {}

    // Water in the moat, over its bed
    void add_moat(const Area& part) {
        constexpr double kPiece = 20, kFrom = Clearing::kWest - 88;
        begin(Relief::kLower);
        for (double y = Castle::kFront - 8; y < Clearing::kBank + 8; y += kPiece) {
            for (double x = kFrom; x < Clearing::kEast + 88; x += kPiece) {
                const auto at = [&](double across, double down) {
                    const double u = part.x + std::fmod(x - kFrom, part.width) + across, v = part.y + std::fmod(y, part.height) + down;
                    return corner(x + across, y + down, kLowerFloor, 0, 0, 1, u, v, Matter::kWet);
                };
                add(at(0, 0), at(kPiece, 0), at(0, kPiece), at(kPiece, kPiece));
            }
        }
        end();
    }

    void add_land() {
        begin(Relief::kUpper);
        for (double y = Clearing::kBank; y < Clearing::kSouth; y += kSide) {
            for (double x = Clearing::kWest; x < Clearing::kEast; x += kSide) {
                const bool is_road = x >= parts::kWest && x + kSide <= parts::kWest + parts::kPath.width;
                const auto add_part = [&](double from, double to, bool is_paved) {
                    const auto at = [&](double across, double down) { return land(x + across, y + down, x, y, is_road, is_paved); };
                    add(at(from, 0), at(to, 0), at(from, kSide), at(to, kSide));
                };
                // Where stones pave the road it is wet, but not the turf beside it.
                if (y < 150 && x == Clearing::kMiddle - kSide) add_part(0, kSide - kPaved, false), add_part(kSide - kPaved, kSide, true);
                else if (y < 150 && x == Clearing::kMiddle) add_part(0, kPaved, true), add_part(kPaved, kSide, false);
                else add_part(0, kSide, false);
            }
        }
        end();
    }

private:
    static constexpr double kSide = 16, kPaved = 12;

    static Corner corner(double x, double y, double z, double across, double down, double open, double u, double v, Matter::Kind matter) {
        const auto part = [](double value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0, 255.0))); };
        return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z),
                part(128 + 127 * across) | part(128 + 127 * down) << 8 | part(255 * open) << 16 | 0xff000000u,
                static_cast<float>(u), static_cast<float>(v) + Relief::kMatter * static_cast<float>(matter)};
    }

    // `from` is the corner of the piece that it belongs to.
    static Corner land(double x, double y, double from_x, double from_y, bool is_road, bool is_paved) {
        constexpr double kStep = 2;
        const double rise_x = (Clearing::ground(x + kStep, y) - Clearing::ground(x - kStep, y)) / (2 * kStep);
        const double rise_y = (Clearing::ground(x, y + kStep) - Clearing::ground(x, y - kStep)) / (2 * kStep), length = std::sqrt(1 + rise_x * rise_x + rise_y * rise_y);
        // Its picture has one pixel more on every side.
        const double side = parts::kGrass.width - 2;
        double u = parts::kGrass.x + 1 + std::fmod(from_x - Clearing::kWest, side) + (x - from_x), v = parts::kGrass.y + 1 + std::fmod(from_y - Clearing::kBank, side) + (y - from_y);
        if (is_road) {
            // Further south than its picture the road goes on as in a mirror.
            const double deep = std::fmod(y - Clearing::kBank, 2.0 * parts::kPath.height);
            u = parts::kPath.x + std::clamp(x - parts::kWest, 0.2, parts::kPath.width - 0.2);
            v = std::clamp(deep < parts::kPath.height ? deep : 2.0 * parts::kPath.height - deep, 0.2, parts::kPath.height - 0.2);
        }
        return corner(x, y, Clearing::ground(x, y), -rise_x / length, -rise_y / length, 1, u, v, is_paved ? Matter::kWet : is_road ? Matter::kEarth : Matter::kGrass);
    }

    void begin(Relief::Pass pass) {
        pass_ = pass;
        first_ = static_cast<uint32_t>(relief_.corners.size() / 4);
        top_ = 1e9f;
        bottom_ = -1e9f;
    }
    void end() {
        const uint32_t count = static_cast<uint32_t>(relief_.corners.size() / 4) - first_;
        relief_.parts.push_back({pass_, Relief::kLevel, first_, count, top_, bottom_});
    }
    void add(const Corner& a, const Corner& b, const Corner& c, const Corner& d) {
        for (const Corner* const at : {&a, &b, &d, &c}) {
            relief_.corners.push_back(*at);
            top_ = std::min(top_, at->y);
            bottom_ = std::max(bottom_, at->y);
        }
    }

    Relief& relief_;
    Relief::Pass pass_ = Relief::kLower;
    uint32_t first_ = 0;
    float top_ = 0, bottom_ = 0;
};

// --- What stands on it -----------------------------------------------------------------------------------------------

enum Kind { kTree, kShrub, kLowShrub, kKinds };
// The large one of the game's forest, and two sizes of the bush that Link can cut, which nobody can carry
constexpr Tree kShrubs[] = {
    {0, 0, 16, 13, 5.6, 0.6, kBushColours, 15.0, 11.0, 7.0, {6, 3, 1}},
    {0, 0, 12, 9, 5.0, 0.6, kBushColours, 11.0, 7.5, 5.8, {6, 0, 1}},
};
const Tree& kind_of(int kind) { return kind == kTree ? *find_tree(93, 76) : kShrubs[kind - kShrub]; }

struct Planted {
    Kind kind;
    double x, y;  // the middle of its foot, x from the middle of the place
    bool turned;
};
// The forest is open in the middle. The first ones frame the picture on narrow screens, the last ones on wide ones.
constexpr Planted kForest[] = {
    {kTree, -178, 176, false}, {kTree, 184, 170, true}, {kTree, -148, 240, true}, {kTree, 160, 250, false},
    {kTree, -228, 156, true}, {kTree, 232, 150, false}, {kTree, -214, 214, false}, {kTree, 224, 212, true},
    {kTree, -282, 176, false}, {kTree, 286, 178, true}, {kTree, -272, 244, true}, {kTree, 286, 250, false},
    {kTree, -334, 152, true}, {kTree, 338, 154, false}, {kTree, -330, 214, false}, {kTree, 338, 220, true},
    {kTree, -388, 182, true}, {kTree, 390, 186, false}, {kTree, -392, 246, false}, {kTree, 398, 252, true},
    {kTree, -444, 160, false}, {kTree, 446, 162, true}, {kTree, -182, 306, false}, {kTree, 198, 318, true},
    {kTree, -146, 376, true}, {kTree, 156, 388, false}, {kTree, -196, 440, false}, {kTree, 206, 450, true}, {kTree, -156, 510, true}, {kTree, 166, 520, false},
    {kShrub, -122, 146, false}, {kShrub, 128, 144, true}, {kLowShrub, -99, 141, true}, {kLowShrub, 152, 139, false},
    {kShrub, -112, 196, false}, {kLowShrub, 118, 203, true}, {kShrub, -262, 138, false}, {kShrub, 268, 138, true},
    {kLowShrub, -88, 262, true}, {kShrub, 104, 282, false}, {kShrub, -106, 330, false}, {kLowShrub, 112, 344, true},
    {kLowShrub, -139, 155, false}, {kLowShrub, 111, 139, true}, {kShrub, 136, 216, false}, {kLowShrub, -96, 207, true},
    {kTree, -450, 224, true}, {kTree, 456, 230, false}, {kTree, -506, 176, true}, {kTree, 508, 172, false},
};

// Every tree and bush has a few forms, and trees as many sizes.
void add_forest(PropBuilder& builder, bool leaves) {
    constexpr double kSizes[kTreeVariants] = {1, 0.88, 1.10, 0.94, 1.05, 0.91};
    std::vector<Plant> looks[kKinds];
    int number = 0;
    for (const Planted& planted : kForest) {
        number++;
        const Tree& tree = kind_of(planted.kind);
        std::vector<Plant>& all = looks[planted.kind];
        for (int i = static_cast<int>(all.size()); i < kTreeVariants; i++) {
            Tree own = tree;
            const double size = planted.kind == kTree ? kSizes[i] : 1;
            own.high *= size;
            own.radius *= size;
            own.rise *= size;
            own.bulge *= size;
            // There are only pictures of the game's plants. A shrub is a large bush there.
            if (leaves) all.push_back(grow_tree(own, i, Clearing::kSight));
            else all.push_back(grow_net(own, i, Clearing::kSight, planted.kind == kTree ? size : own.radius / flora_of(0).bush.radius));
        }
        const Plant& look = all[static_cast<size_t>(number % kTreeVariants)];
        const bool turned = planted.turned && leaves;  // the light in the pictures comes from one side
        const double x = Clearing::kMiddle + planted.x, z = Clearing::ground(x, planted.y), left = turned ? x + tree.middle : x - tree.middle;
        const int row = builder.row_of(planted.y), own = static_cast<int>(chance(number, 9, 143) * PlantCorner::kBoughs);
        std::vector<Corner> corners;
        plant_there(look.foot, left, planted.y, z, turned, own, corners);
        plant_there(look.crown, left, planted.y, z, turned, own, corners);
        builder.add_plant({Props::kOnUpper, row, PropBuilder::kBodyTurn, planted.y, planted.x}, corners);
        const double wide = tree.trunk > 0 ? tree.trunk * 2.5 : tree.radius * 0.95;
        builder.add_foot(row, x, planted.y - tree.stands + 2, z, wide, wide * 0.6, 200, true);
    }
}

// Grass hangs over the edges of the road and over the stones at the moat. Beside that stand tufts, more of them below the trees.
Meadow grow_meadow() {
    Planter planter(0, Clearing::kSouth);
    const auto go_to = [&](double x, double y) { planter.go_to(Meadow::kOnUpper, Clearing::ground(x, y)); };
    const auto thick = [](double x, double y) {
        // Two waves that never meet in the same way
        return 0.5 + 0.28 * std::sin(x * 0.083 + 1.7 * std::sin(y * 0.041)) + 0.22 * std::sin(y * 0.127 + x * 0.031 + 2.0);
    };
    const auto plant = [&](double x, double y, int high, double lean, double own) {
        go_to(x, y);
        planter.add_blade(x, y, high, lean, 0.65 + 0.3 * own);
    };
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 760; i++) {
            const double y = Clearing::kBank + 9 + i * 0.50, own = chance(i, side, 201), here = thick(side * 90 + y * 0.6, y * 2.3);
            if (own > here * 1.15) continue;
            double half;
            const double middle = Clearing::road(y, half), aside = (chance(i, side, 202) - 0.25) * (4 + 5 * here);
            plant(middle + side * (half + aside), y, 3 + static_cast<int>(own * 3 + here * 4), side * (chance(i, side, 203) - 0.6) * 5, own);
        }
    }
    for (int i = 0; i < 900; i++) {
        const double x = Clearing::kMiddle + (i - 450) * 1.03, own = chance(i, 7, 201), here = thick(x * 1.7, 40);
        if (std::fabs(x - Clearing::kMiddle) < 17 || own > here * 0.65) continue;
        plant(x, Clearing::kBank + 10 + 3 * chance(i, 7, 202), 2 + static_cast<int>(own * 3 + here * 3), (chance(i, 7, 203) - 0.5) * 5, own);
    }
    for (int i = 0; i < 620; i++) {
        const double x = Clearing::kMiddle + (chance(i, 1, 204) - 0.5) * 780, y = Clearing::kBank + 14 + chance(i, 2, 204) * 300;
        double half;
        const double aside = std::fabs(x - Clearing::road(y, half)) - half;
        if (aside < 5 || chance(i, 6, 204) > thick(x, y) + 0.15 * (aside > 60)) continue;
        go_to(x, y);
        planter.add_tuft(x, y, 3 + 2.4 * chance(i, 3, 204), 5 + static_cast<int>(4 * chance(i, 4, 204)), 5 + 6 * chance(i, 5, 204));
    }
    return planter.take();
}

Masonry::Stuff stuff(const Area& part, Matter::Kind matter) {
    Masonry::Stuff made;
    made.part = {part.x - 352, part.y, part.width, part.height};
    made.matter = matter;
    return made;
}

// Old stones along the moat. No two of them lie alike.
void add_bank(PropBuilder& builder) {
    constexpr int kStones = 8;
    constexpr double kCell = parts::kCurb.width / kStones, kDeep = 11, kBridge = 14;
    int number = 0;
    for (double x = Clearing::kWest; x < Clearing::kEast; number++) {
        const auto own = [&](int which) { return chance(number, which, 221); };
        const double wide = 11 + 9 * own(0), north = Clearing::kBank - 2 + 3.5 * own(1), high = 1.0 + 2.4 * own(2), left = x;
        x += wide + 0.6;
        if (left < Clearing::kMiddle + kBridge && left + wide > Clearing::kMiddle - kBridge) continue;
        // Its corners are not cut off: the picture is a bit wider than the stone.
        const Area part{parts::kCurb.x + static_cast<int>(kCell * std::floor(own(3) * kStones)), parts::kCurb.y, static_cast<int>(kCell) - 4, parts::kCurb.height};
        Masonry stone(builder, Props::kOnUpper, builder.row_of(Clearing::kBank));
        const double south = north + kDeep;
        const Masonry::Point top[4] = {{left, north, high}, {left + wide, north, high + 0.8 * (own(4) - 0.5)}, {left, south, high}, {left + wide, south, high}};
        Masonry::Stuff face = stuff(part, Matter::kStone);
        face.part.height = static_cast<int>(kDeep) - 1;
        stone.face(top, 0, 0, face);
        face.part.y += face.part.height;
        face.part.height = parts::kCurb.height - face.part.height;
        const Masonry::Point front[4] = {{left, south, high}, {left + wide, south, high}, {left, south, 0}, {left + wide, south, 0}};
        stone.face(front, 0, 1, face);
    }
}

// A bridge that has been let down over the moat.
void add_bridge(PropBuilder& builder) {
    constexpr double kNorth = Castle::kGateDoor - 1, kSouth = Clearing::kBank + 5, kHigh = 1.8, kHalf = 12;
    const double middle = Clearing::kMiddle, board = parts::kPlanks.height;
    // Behind whoever walks on it
    Masonry bridge(builder, Props::kOnUpper, builder.row_of(kNorth));
    for (double y = kNorth; y < kSouth; y += board) bridge.level(middle - kHalf, middle + kHalf, y, std::min(y + board, kSouth), kHigh, stuff(parts::kPlanks, Matter::kWood));
    bridge.wall(middle - kHalf, middle + kHalf, kSouth, 0, kHigh, stuff(parts::kBeam, Matter::kWood));
    for (const int side : {-1, 1}) {
        const double x = middle + side * (kHalf - 1);
        bridge.level(x - 1.2, x + 1.2, kNorth, kSouth, kHigh + 1.4, stuff(parts::kBeam, Matter::kWood));
        // Its chains
        const double high = middle + side * 15.5, low = middle + side * (kHalf + 0.5);
        const Masonry::Point chain[4] = {{high - 1.5, kNorth + 2, 34}, {high + 1.5, kNorth + 2, 34}, {low - 1.5, kSouth - 12, 3}, {low + 1.5, kSouth - 12, 3}};
        bridge.face(chain, 0, 0.7, stuff(parts::kChain, Matter::kIron));
    }
}

}  // namespace

double Clearing::road(double y, double& half) {
    half = 12 + 7 * smooth(116, 170, y) + 12 * smooth(170, 400, y);
    return kMiddle + 13 * std::sin((y - 168) / 58) * smooth(150, 230, y);
}

double Clearing::ground(double x, double y) {
    double half;
    const double aside = std::fabs(x - road(y, half)) - half;
    return (12 * smooth(40, 150, aside) + 22 * smooth(150, 380, aside)) * smooth(kBank + 6, kBank + 70, y);
}

// Half of the width of a crown, so many pixels of its picture over the foot.
double Clearing::crown(int kind, double rise) {
    const Tree& tree = kind_of(kind);
    constexpr double kSine = 0.875;  // of the camera's tilt
    const double above = rise - tree.high, most = above < 0 ? tree.radius * 0.7 : (tree.rise + tree.bulge * 0.7) * kSine;
    return tree.radius * std::sqrt(std::max(1 - above * above / (most * most), 0.0));
}

Cover Clearing::seen(const TiltedCamera& camera, double across, double down) {
    // The way from the eye through that place of the picture, to where it meets something level or upright
    const TiltedCamera::Way eye = camera.eye();
    const double right = (across - camera.width() / 2) / camera.focal(), below = (down - camera.height() / 2) / camera.focal();
    const double south = below * camera.cosine() - camera.sine(), up = -camera.cosine() - below * camera.sine();
    struct Place {
        double x, y, z;
    };
    const auto level = [&](double z) { return Place{eye.x + right * (z - eye.z) / up, eye.y + south * (z - eye.z) / up, z}; };
    const auto upright = [&](double y) { return Place{eye.x + right * (y - eye.y) / south, y, eye.z + up * (y - eye.y) / south}; };
    const auto cover = [](Cover::On on, const Place& at) { return Cover{on, static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)}; };

    const Planted* nearest = nullptr;
    for (const Planted& planted : kForest) {
        if (nearest && nearest->y > planted.y) continue;
        const Place at = upright(planted.y);
        const double aside = std::fabs(at.x - kMiddle - planted.x);
        if (aside < 32 && aside < crown(planted.kind, (at.z - ground(at.x, planted.y)) * camera.sine())) nearest = &planted;
    }
    if (nearest) return cover(Cover::kLeaves, upright(nearest->y));

    Place at = level(0);
    if (at.y > kBank) {
        at = level(ground(at.x, at.y));
        double half;
        const double aside = std::fabs(at.x - road(at.y, half));
        if (at.y < kBank + 9) return cover(Cover::kStone, level(1.5));
        return cover(aside < half ? Cover::kEarth : Cover::kGrass, at);
    }
    if (std::fabs(at.x - kMiddle) < 12 && at.y > Castle::kGateDoor) return cover(Cover::kWood, level(1.8));
    static const std::vector<CastleTower> towers = castle_towers();
    at = level(kLowerFloor);
    const auto stands_in = [&](const CastleTower& tower) { return std::hypot(at.x - tower.x, at.y - tower.y) < tower.radius; };
    if (at.y > Castle::kFront && std::none_of(towers.begin(), towers.end(), stands_in)) return cover(Cover::kWater, at);
    for (const CastleTower& tower : towers) {
        at = level(tower.top);
        if (tower.roof_radius == 0 && std::hypot(at.x - tower.x, at.y - tower.y) < tower.crown) return cover(Cover::kStone, at);
        at = upright(tower.y);
        const double aside = std::fabs(at.x - tower.x);
        if (aside < tower.crown && at.z < tower.top) return {};
        if (tower.roof_radius > 0 && at.z > tower.eaves && aside < tower.roof_radius * (tower.tip - at.z) / (tower.tip - tower.eaves)) return cover(Cover::kStone, at);
    }
    at = level(36);
    return at.y > Castle::kBack && at.y < Castle::kFront ? cover(Cover::kStone, at) : Cover{};
}

Cover Clearing::rim(double which, double around) {
    constexpr int kNear = 10;
    const Planted& planted = kForest[static_cast<int>(which * kNear)];
    const Tree& tree = kind_of(planted.kind);
    const double turn = around * 6.283185307, wide = tree.radius * 0.95, x = kMiddle + planted.x + wide * std::cos(turn), y = planted.y + wide * std::sin(turn);
    return {Cover::kLeaves, static_cast<float>(x), static_cast<float>(y), static_cast<float>(ground(x, y) + tree.high / 0.875)};
}

std::unique_ptr<RoomModel> Clearing::build(Graphics& graphics, Quality quality) {
    const bool leaves = is_full(quality);
    auto model = std::make_unique<RoomModel>();
    model->index = 0;
    model->floor = kTitlePlace;
    model->liquids[0] = Liquid::kBlue;
    model->place.is_outdoors = true;
    model->left = model->relief.x = static_cast<float>(kWest);
    model->top = model->relief.y = 0;
    model->right = kEast;
    model->bottom = kSouth;
    model->relief.meadow = model->relief.sky = true;
    model->relief.width = static_cast<int>((kEast - kWest) / kTile);
    model->relief.height = static_cast<int>(kSouth / kTile);
    Ground land(model->relief);
    land.add_moat(parts::kBed);
    land.add_land();

    Props& props = model->props;
    props.x = kWest;
    props.height = static_cast<int>(kSouth / kTile);
    PropBuilder builder(props);
    add_castle(builder, Props::kOnLower, builder.row_of(Castle::kFront));
    add_bank(builder);
    add_bridge(builder);
    add_forest(builder, leaves);
    model->meadow = grow_meadow();
    builder.finish(leaves ? Meadow() : model->meadow);
    if (!leaves) model->meadow = {};

    model->relief_mesh = graphics.add_mesh(model->relief.corners.data(), model->relief.corners.size() / 4);
    model->relief.corners = {};
    model->props_mesh = graphics.add_mesh(props.corners.data(), props.corners.size() / 4);
    props.corners = {};
    if (leaves) model->meadow_mesh = graphics.add_mesh(model->meadow.corners.data(), model->meadow.corners.size() / 4);
    model->meadow.corners = {};
    return model;
}

}  // namespace beyond
