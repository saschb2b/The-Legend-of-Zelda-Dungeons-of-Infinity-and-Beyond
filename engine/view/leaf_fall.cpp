#include "view/leaf_fall.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/ground_paint.h"
#include "view/leaves.h"
#include "view/pieces.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr int kReach = 2;  // tiles, as far as a wall gathers something

// How much lies there in autumn where nothing else matters: hardly anything where people walk.
float level_on(uint8_t ground) {
    switch (ground) {
        case GroundStyle::kNothing: case GroundStyle::kPotPlate: case GroundStyle::kDunes: return 0;
        case GroundStyle::kGarden: return 0.34f;
        case GroundStyle::kTrodden: return 0.17f;
        case GroundStyle::kSteps: case GroundStyle::kDoorstep: return 0.05f;
        default: return ground >= GroundStyle::kKerbs ? 0.24f : ground >= GroundStyle::kPieces ? 0 : 0.12f;
    }
}

// The trees whose foot is on that floor. Those that the edge of the room cuts off are known by the tiles that are left of them, too.
std::vector<LeafFall::From> find_trees(const Props& props, const Season& season, bool lower, double left, double top) {
    struct Found {
        const Tree* tree;
        int column, row;
    };
    std::vector<Found> all;
    std::vector<LeafFall::From> trees;
    for (int at = 0; at < static_cast<int>(props.cells.size()); at++) {
        const Prop& prop = props.cells[static_cast<size_t>(at)].prop;
        if (prop.shape != Prop::kStand || !prop.piece) continue;
        const Piece& piece = kPieceTable[prop.piece - 1];
        const Tree* const tree = find_tree(piece.left, piece.top);
        if (!tree || !tree->has_crown()) continue;
        const int column = at % props.width - prop.at % piece.width, row = at / props.width % props.height - prop.at / piece.width;
        if (std::any_of(all.begin(), all.end(), [&](const Found& one) { return one.tree == tree && one.column == column && one.row == row; })) continue;
        all.push_back({tree, column, row});
        const int foot = row + piece.height, plane = at / props.width / props.height, middle = std::clamp(column + piece.width / 2, 0, props.width - 1);
        if (props.is_on_lower(plane, middle, std::clamp(foot, 1, props.height)) != lower) continue;
        const double x = props.x + column * kTile, y = props.y + foot * kTile;
        Tree own = *tree;
        own.season = season;
        const SeasonCrown crown(own, season_variant(x, y));
        LeafFall::From from{static_cast<float>(x + tree->middle - left), static_cast<float>(y - tree->stands - top), static_cast<float>(tree->radius), {}, 1};
        // In spring only blossoms fall, and only from those that have some.
        int count = 0;
        for (int i = 0; i < 4 * LeafFall::kColours && count < LeafFall::kColours; i++) {
            const SeasonLeaf leaf = crown.leaf(1.5, (i * 0.618034 + 0.31) - std::floor(i * 0.618034 + 0.31));
            if (season.is(Season::kSpring) && leaf.what != SeasonLeaf::kBlossom) continue;
            from.colours[count++] = leaf.what == SeasonLeaf::kGone ? crown.most() : leaf.colours;
        }
        if (count < LeafFall::kColours) continue;
        from.much = static_cast<float>(season.is(Season::kSpring) ? 0.35 + 0.65 * crown.blossoms() : 0.65 + 0.35 * softly(0, 0.5, crown.bare()));
        trees.push_back(from);
    }
    return trees;
}

// What stands around a place, from the tiles near it: how close the next wall is, from 0 to 1, whether it is in the west, from -1 to 1, and how much of a corner it is
struct Shelter {
    float near = 0, west = 0, corner = 0, hedge = 0;
};
Shelter shelter_at(const GroundPlan& ground, const std::vector<uint8_t>& hedges, float x, float y) {
    const int column = static_cast<int>(x) / kTile, row = static_cast<int>(y) / kTile;
    Shelter shelter;
    float closest = 1000, hedge = 1000;
    int around = 0;
    for (int down = std::max(row - kReach, -1); down <= std::min(row + kReach, ground.rows); down++) {
        for (int across = std::max(column - kReach, -1); across <= std::min(column + kReach, ground.columns); across++) {
            const size_t at = ground.around(across, down);
            if (!ground.walls[at]) continue;
            around += std::abs(across - column) < 2 && std::abs(down - row) < 2;
            const float left = static_cast<float>(across * kTile), top = static_cast<float>(down * kTile), side = static_cast<float>(kTile);
            const float right = std::clamp(x, left, left + side) - x, below = std::clamp(y, top, top + side) - y, far = std::hypot(right, below);
            if (hedges[at]) hedge = std::min(hedge, far);
            if (far >= closest) continue;
            closest = far;
            shelter.west = -right / std::max(far, 1.0f);
        }
    }
    shelter.near = 1 - soft_step(1.5f, 12, closest);
    shelter.corner = unit((static_cast<float>(around) - 3.5f) / 1.5f);
    shelter.hedge = 1 - soft_step(2, 11, hedge);
    return shelter;
}

template <typename Number>
float between(const std::vector<Number>& field, int across, int down, float x, float y) {
    if (field.empty()) return 0;
    const float right = std::clamp(x / LeafFall::kStep, 0.0f, static_cast<float>(across - 1) - 0.001f), below = std::clamp(y / LeafFall::kStep, 0.0f, static_cast<float>(down - 1) - 0.001f);
    const int column = static_cast<int>(right), row = static_cast<int>(below);
    const auto number = [&](int i, int j) { return static_cast<float>(field[static_cast<size_t>((row + j) * across + column + i)]); };
    const float part = right - static_cast<float>(column), upper = number(0, 0) + (number(1, 0) - number(0, 0)) * part, lower = number(0, 1) + (number(1, 1) - number(0, 1)) * part;
    return upper + (lower - upper) * (below - static_cast<float>(row));
}

}  // namespace

bool LeafFall::can_lie_on(uint8_t ground) { return level_on(ground) > 0; }

float LeafFall::at(float x, float y) const { return between(much, across, down, x, y); }

// The closest tree has the most, and the wind has mixed some of all others among them.
PlantColours LeafFall::colours_at(float x, float y, double first, double second) const {
    if (season.is(Season::kAutumn) && second * 255 < static_cast<double>(between(hedges, across, down, x, y))) {
        const PlantColours own = leaf_of_hedge(season, false, season_patch_at(static_cast<double>(x), static_cast<double>(y)) + 0.35, first).colours;
        return own == kLateLeaves ? kGoldLeaves : own;
    }
    const From* from = nullptr;
    float best = 1e9f;
    for (size_t i = 0; i < trees.size(); i++) {
        const float own = static_cast<float>(first * 7.31 + static_cast<double>(i) * 0.618034), part = own - std::floor(own);
        const float score = (std::hypot(trees[i].x - x, (trees[i].y - y) * 1.2f) + 9) * (0.25f + part);
        if (score < best) best = score, from = &trees[i];
    }
    if (from) return from->colours[static_cast<int>(second * (kColours - 0.01))];
    if (season.is(Season::kSpring)) return second < 0.6 ? kWhiteColours : kPinkColours;
    constexpr PlantColours kOthers[] = {kGoldLeaves, kCopperLeaves, kOrangeLeaves, kGoldLeaves, kRedLeaves};
    return kOthers[static_cast<int>(second * 4.99)];
}

LeafFall find_leaf_fall(const GroundPlan& ground, const std::vector<House>& houses, const std::vector<Rectangle>& stalls, const Props& props, double left, double top) {
    static_assert(LeafFall::kStep * 2 == kTile);
    LeafFall fall;
    fall.season = props.season;
    const bool autumn = props.season.is(Season::kAutumn);
    if (!autumn && !props.season.is(Season::kSpring)) return fall;
    fall.trees = find_trees(props, props.season, ground.lower, left, top);
    if (!autumn && fall.trees.empty()) return fall;
    fall.across = ground.width() / LeafFall::kStep + 1, fall.down = ground.height() / LeafFall::kStep + 1;
    fall.much.resize(static_cast<size_t>(fall.across * fall.down));
    fall.hedges.resize(fall.much.size());
    std::vector<uint8_t> hedges(ground.walls.size());
    for (int at = 0; at < ground.columns * ground.rows; at++) {
        const PropCell& cell = props.cell(ground.lower ? Props::kLower : Props::kUpper, at % ground.columns, at / ground.columns);
        hedges[ground.around(at % ground.columns, at / ground.columns)] = cell.prop.is_top() && cell.matter == Matter::kLeaves;
    }
    const auto far = static_cast<double>(props.season.far);
    const float all = static_cast<float>(autumn ? 0.35 + 0.65 * softly(-0.05, 0.45, far) : open_by(props.season) * (0.7 + 0.3 * softly(0, 0.6, far)));
    const NoiseField uneven(16, 16, 661), broad(16, 16, 662);
    const auto place_of = [&](size_t i) {
        const int column = static_cast<int>(i) % fall.across, row = static_cast<int>(i) / fall.across;
        return std::pair(static_cast<float>(column * LeafFall::kStep), static_cast<float>(row * LeafFall::kStep));
    };
    for (size_t i = 0; i < fall.much.size(); i++) {
        const auto [x, y] = place_of(i);
        const uint8_t kind = ground.ground(std::min(static_cast<int>(x), ground.width() - 1), std::min(static_cast<int>(y), ground.height() - 1));
        if (!LeafFall::can_lie_on(kind)) continue;
        const float patch = static_cast<float>(uneven.at(static_cast<double>(x) / 13, static_cast<double>(y) / 13)), wide = static_cast<float>(broad.at(static_cast<double>(x) / 41, static_cast<double>(y) / 41));
        const Shelter shelter = shelter_at(ground, hedges, x, y);
        const float wall = shelter.near * (1 + 0.35f * shelter.west), some = 0.15f + 1.7f * patch * wide * 2;
        // In a few places much of it has come together, and along most of a wall there is little.
        const float drift = wall * (0.10f + 0.75f * soft_step(0.45f, 0.75f, patch) * (0.4f + 0.6f * wide) + 0.55f * shelter.corner);
        fall.much[i] = autumn ? level_on(kind) * some + drift : 0.05f * some + 0.42f * drift;
        fall.hedges[i] = static_cast<uint8_t>(shelter.hedge * 215);
    }
    // Below each tree, and around it
    for (const LeafFall::From& tree : fall.trees) {
        const float reach = tree.radius * 2.6f;
        for (int row = std::max(static_cast<int>((tree.y - reach) / LeafFall::kStep), 0); row <= std::min(static_cast<int>((tree.y + reach) / LeafFall::kStep), fall.down - 1); row++) {
            for (int column = std::max(static_cast<int>((tree.x - reach) / LeafFall::kStep), 0); column <= std::min(static_cast<int>((tree.x + reach) / LeafFall::kStep), fall.across - 1); column++) {
                const size_t i = static_cast<size_t>(row * fall.across + column);
                const auto [x, y] = place_of(i);
                const float away = std::hypot(x - tree.x + tree.radius * 0.25f, (y - tree.y - 2) * 1.3f) / tree.radius;  // the wind goes to the west
                const float patch = static_cast<float>(uneven.at(static_cast<double>(x) / 9 + 5, static_cast<double>(y) / 9));
                if (fall.much[i] <= 0) continue;
                fall.much[i] += tree.much * (autumn ? 0.62f : 0.80f) * (1 - soft_step(0.7f, 2.4f, away)) * (0.45f + 0.9f * patch);
                fall.hedges[i] = static_cast<uint8_t>(static_cast<float>(fall.hedges[i]) * soft_step(0.9f, 2.2f, away));
            }
        }
    }
    for (size_t i = 0; i < fall.much.size(); i++) {
        if (fall.much[i] <= 0) continue;
        const auto [x, y] = place_of(i);
        const float ragged = static_cast<float>(uneven.at(static_cast<double>(x) / 13, static_cast<double>(y) / 13)) - 0.5f;
        float left_over = 1;
        for (const House& house : houses) {
            if (house.door < 0) continue;
            const float middle = static_cast<float>(house.x - left + house.door + kTile), foot = static_cast<float>(house.y - top + house.deep());
            const float aside = std::fabs(x - middle) / 15, ahead = (y - foot) / 26;
            if (ahead > -0.3f) left_over *= soft_step(0.45f, 1.35f, std::hypot(aside, ahead) + 0.6f * ragged);
        }
        for (const Rectangle& stall : stalls) {
            const float x_there = x + static_cast<float>(left), y_there = y + static_cast<float>(top);
            const float away = std::hypot(std::max({stall.left - x_there, x_there - stall.right, 0.0f}), std::max({stall.top - y_there, y_there - stall.bottom, 0.0f}));
            left_over *= soft_step(2, 18, away + 16 * ragged * std::min(away / 6, 1.0f));
        }
        fall.much[i] = unit(fall.much[i] * left_over * all);
    }
    return fall;
}

}  // namespace beyond
