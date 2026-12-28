#include "view/hedge_snow.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/all_around.h"
#include "view/cells.h"
#include "view/hedge_form.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

constexpr double kRim = 4;       // the radius of its corners, and
constexpr double kSoft = 1.7;    // so far from its edge it is as thick as it gets
constexpr double kRoom = 0.50;   // of a step, for a third place around a corner
constexpr double kSpeck = 0.20;  // of a step: what is smaller than that nobody sees
constexpr double kViewer[2] = {0.559, 0.829};

struct Node {
    Vector at, facing;
    double much = 0;  // below 0 nothing lies there
};

class HedgeSnow {
public:
    HedgeSnow(const HedgeTile& tile, bool fine) : tile_(tile), roof_(tile.deep <= 0), step_(static_cast<double>(kTile) / (fine ? 5 : 2)) {}
    std::vector<Corner> make();

private:
    double inside(double across, double down) const;
    double much_at(double across, double down) const;
    double over_at(double across, double down) const;
    double rise_at(double across, double down) const { return roof_ ? hedge_rise_at(tile_, std::clamp(across / kTile, 0.0, 1.0), std::clamp(down / kTile, 0.0, 1.0)) : 0; }
    double foot_at(double across, double down) const { return rise_at(across, down) + over_at(across, down); }
    double thick_at(double across, double down) const;
    Node node_at(double across, double down) const;
    Node edge_between(const Node& there, const Node& bare) const;
    void put(const Node* const (&around)[4]);
    void put_cell(const Node& upper_left, const Node& upper_right, const Node& lower_left, const Node& lower_right);

    const HedgeTile& tile_;
    const bool roof_;
    const double step_;
    std::vector<Corner> corners_;
};

// How far a place lies inside of the hedge, up to kRim. Below 0 it lies beyond an edge.
double HedgeSnow::inside(double across, double down) const {
    const auto near = [&](HedgeTile::Side side, double far) { return tile_.open[side] ? std::max(kRim - far, 0.0) : 0.0; };
    const double aside = std::max(near(HedgeTile::kWest, across), near(HedgeTile::kEast, kTile - across));
    double far = kRim - std::hypot(aside, std::max(near(HedgeTile::kNorth, down), near(HedgeTile::kSouth, kTile - down)));
    for (int corner = 0; corner < 4; corner++) {
        if (tile_.notch[corner]) far = std::min(far, std::hypot(across - corner % 2 * kTile, down - corner / 2 * kTile));
    }
    return far;
}

double HedgeSnow::much_at(double across, double down) const {
    // Places are never below 0, so that rooms beside each other do not look alike.
    const double x = tile_.x + across + 200, y = tile_.y + down + 200;
    const double patch = 0.62 * hedge_tone_at(x, y) + 0.38 * hedge_tone_at(x * 2.3, y * 2.3), uneven = hedge_tone_at(x * 1.9 + 31, y * 1.9 + 77);
    const double over = roof_ ? -2.6 + 2.8 * uneven : -1.4 + 3.4 * uneven;
    return std::min({(patch - (roof_ ? 0.31 : 0.36)) / 0.13, (inside(across, down) + over) / kSoft, 1.0});
}

// How high it lies over the slope of a roof, or on a hedge. Beyond an edge it hangs.
double HedgeSnow::over_at(double across, double down) const {
    const double beyond = std::min(inside(across, down), 0.0);
    return tile_.z + (roof_ ? kHedgeThick * (0.5 + 0.4 * hedge_lobe_at(tile_.x + across, tile_.y + down).high) - 1.0 : 0.5) - 0.45 * beyond * beyond;
}

double HedgeSnow::thick_at(double across, double down) const {
    return (roof_ ? 2.0 : 1.7) * (0.75 + 0.5 * hedge_tone_at((tile_.x + across) * 1.6 + 390, (tile_.y + down) * 1.6 + 290));
}

Node HedgeSnow::node_at(double across, double down) const {
    constexpr double kBeside = 0.5;
    Node node;
    node.much = much_at(across, down);
    const double in = std::clamp(node.much, 0.0, 1.0), thick = thick_at(across, down);
    node.at = {across, down, foot_at(across, down) + thick * std::sqrt(in * (2 - in))};
    // It begins round, so there it is steeper than two places beside each other can tell.
    const double begins = std::max(in, 0.07), steep = thick * (1 - begins) / std::sqrt(begins * (2 - begins));
    const double right = std::clamp(across / kTile, 0.0, 1.0), below = std::clamp(down / kTile, 0.0, 1.0);
    const auto slope = [&](int way) {
        const double (&all)[4][2] = tile_.slope;
        const double aside = way == 0 ? kBeside : 0, ahead = way == 0 ? 0 : kBeside;
        const auto rise = [&](auto what) { return ((this->*what)(across + aside, down + ahead) - (this->*what)(across - aside, down - ahead)) / (2 * kBeside); };
        const double upper = all[0][way] * (1 - right) + all[1][way] * right, lower = all[2][way] * (1 - right) + all[3][way] * right;
        return upper * (1 - below) + lower * below + rise(&HedgeSnow::over_at) + steep * rise(&HedgeSnow::much_at);
    };
    node.facing = unit({-slope(0), -slope(1), 1});
    return node;
}

// Where it ends on the way from one node to the next. That is found on the way itself, so its outline is round.
Node HedgeSnow::edge_between(const Node& there, const Node& bare) const {
    double part = there.much / (there.much - bare.much);
    const auto place = [&](double at) { return there.at + (bare.at - there.at) * at; };
    const Vector near = place(part);
    const double much = much_at(near.x, near.y);
    part += much > 0 ? (1 - part) * much / (much - bare.much) : -part * much / (there.much - much);
    const Vector at = place(std::clamp(part, 0.0, 1.0));
    Node node = node_at(at.x, at.y);
    node.at.z = foot_at(at.x, at.y) - 0.2;
    node.much = 0;
    return node;
}

void HedgeSnow::put(const Node* const (&around)[4]) {
    static const Modeller::Paint paint = painted(PaintBox::kSnow, Matter::kSand);
    for (const Node* const node : around) {
        const double light = 0.86 + 0.14 * std::clamp(node->much * 2, 0.0, 1.0);
        corners_.push_back({static_cast<float>(tile_.x + node->at.x), static_cast<float>(tile_.y + node->at.y), static_cast<float>(node->at.z),
                            body_colour(node->facing.x, node->facing.y, 255 * light, paint.matter), static_cast<float>(paint.column), static_cast<float>(paint.row + Modeller::kPlain)});
    }
}

void HedgeSnow::put_cell(const Node& upper_left, const Node& upper_right, const Node& lower_left, const Node& lower_right) {
    const Node* const around[4] = {&upper_left, &upper_right, &lower_right, &lower_left};  // around it
    std::array<Node, 4> edges;
    const Node* outline[8];
    int count = 0, covered = 0;
    for (size_t i = 0; i < 4; i++) {
        const Node &here = *around[i], &next = *around[(i + 1) % 4];
        if (here.much > 0) outline[count++] = &here, covered++;
        if ((here.much > 0) == (next.much > 0)) continue;
        edges[i] = here.much > 0 ? edge_between(here, next) : edge_between(next, here);
        outline[count++] = &edges[i];
    }
    if (count < 3) return;
    if (covered % 2 == 1) {
        // One corner is the only one with snow, or the only one without. Around that its edge goes over a third place, so that it is round, if there is room for one.
        size_t alone = 0;
        while ((around[alone]->much > 0) != (covered == 1)) alone++;
        const Node &corner = *around[alone], &opposite = *around[(alone + 2) % 4], &before = edges[(alone + 3) % 4], &after = edges[alone];
        const auto far = [&](const Node& edge) { return std::hypot(edge.at.x - corner.at.x, edge.at.y - corner.at.y); };
        if (std::max(far(before), far(after)) < kSpeck * step_) {
            if (covered == 3) put({&upper_left, &upper_right, &lower_left, &lower_right});
            return;
        }
        if (std::min(far(before), far(after)) > kRoom * step_) {
            const Node third = covered == 1 ? edge_between(corner, opposite) : edge_between(opposite, corner);
            if (covered == 1) return put({&after, &third, &corner, &before});
            put({&before, &third, around[(alone + 3) % 4], &opposite});
            return put({&after, around[(alone + 1) % 4], &third, &opposite});
        }
    }
    // What faces away from the viewer lies behind the rest.
    const Vector way = cross(outline[1]->at - outline[0]->at, outline[2]->at - outline[0]->at);
    if (count == 4 && !AllAround::is_on() && way.y * kViewer[0] + way.z * kViewer[1] + 0.38 * std::fabs(way.x) < 0) return;
    for (int i = 1; i + 1 < count; i += 2) {
        const Node* const last = outline[std::min(i + 2, count - 1)];
        put({outline[0], outline[i], last, outline[i + 1]});
    }
}

std::vector<Corner> HedgeSnow::make() {
    // Beyond an edge it goes on for two steps, and it always ends there.
    constexpr int kBeyond = 2;
    const int cells = static_cast<int>(std::lround(kTile / step_));
    const int left = tile_.open[HedgeTile::kWest] ? -kBeyond : 0, right = cells + (tile_.open[HedgeTile::kEast] ? kBeyond : 0);
    const int top = tile_.open[HedgeTile::kNorth] ? -kBeyond : 0, bottom = cells + (tile_.open[HedgeTile::kSouth] ? kBeyond : 0);
    const size_t across = static_cast<size_t>(right - left + 1);
    std::vector<Node> nodes;
    nodes.reserve(across * static_cast<size_t>(bottom - top + 1));
    for (int row = top; row <= bottom; row++) {
        for (int column = left; column <= right; column++) nodes.push_back(node_at(column * step_, row * step_));
    }
    for (size_t at = 0; at + across < nodes.size(); at++) {
        if (at % across + 1 < across) put_cell(nodes[at], nodes[at + 1], nodes[at + across], nodes[at + across + 1]);
    }
    return std::move(corners_);
}

}  // namespace

std::vector<Corner> cover_hedge(const HedgeTile& tile, bool fine) { return HedgeSnow(tile, fine).make(); }

}  // namespace beyond
