#include "view/fallen_bough.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>

#include "view/all_around.h"
#include "view/leaves.h"
#include "view/limbs.h"
#include "view/models.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;

// From the north-west corner of the ground that the old tree takes up. The trunk stands at 24,55.
class FallenBough {
public:
    FallenBough(bool fine, bool leaves) : fine_(fine), simple_(!leaves) {}

    void grow() {
        // The break faces the standing tree. Two of the forks are buried in the turf.
        limb({{{1, 5, -1}, 0.6}, {{4.5, 4.5, 4.2}, 2.9}, {{14, 8, 4.8}, 5.2}, {{24, 7.8, 5.6}, 5.8},
              {{33, 8.5, 5.5}, 5.9}, {{39.5, 15, 5.1}, 5.8}}, 0.59, true);
        limb({{{29, 8, 5}, 3.4}, {{38, 6.2, 4.1}, 3.6}, {{44, 4, 4.3}, 2.2}, {{47.5, 7, -1}, 0.4}}, 0.55);
        limb({{{12, 8, 4}, 3.2}, {{6, 15, 4.8}, 3.1}, {{4, 24, 3.8}, 2.4}, {{8, 33, -1}, 0.5}}, 0.82);
        limb({{{6, 16, 5}, 1.6}, {{12, 19, 7}, 1.1}, {{14, 26, 6}, 0.65}, {{19, 29, 7}, 0.13}}, 0.36);
        limb({{{21, 7, 5}, 2.2}, {{18, 12, 9.5}, 1.4}, {{13, 14, 12}, 0.3}}, 0.1);
        // Long, pale splinters still on the underside of the break.
        limb({{{38, 14, 7}, 1.9}, {{41, 18, 8.5}, 1.2}, {{42, 23, 9.7}, 0.18}}, 0.12);
        limb({{{36, 16, 5}, 1.6}, {{35, 20, 6}, 0.9}, {{37, 26, 4}, 0.14}}, 0.24);
        limb({{{39, 13, 8}, 1.6}, {{38, 19, 10}, 0.9}, {{40, 22, 12}, 0.12}}, 0.04);
        shelf({29, 3.5, 6.4}, {0, -1, 0}, 2.6);
        shelf({25.5, 3.2, 5.3}, {0, -1, 0}, 1.7);
        shelf({41.4, 12, 6.4}, {1, 0, 0}, 3.2);
        shelf({41.7, 11, 4.5}, {1, 0, 0}, 2.4);

        // Roots rise and disappear again, one through the fork on the west, another under the broken end.
        limb({{{23, 54, 4}, 5.3}, {{14, 49, 4.8}, 4.9}, {{9, 46, 4}, 4.25}, {{6, 43, 3.5}, 3.6},
              {{4.6, 39, 3.7}, 3.2}, {{4, 33, 4.3}, 2.9}, {{5, 26, 3.4}, 2.2}, {{2, 23, -2}, 0.5}}, 0.87);
        limb({{{11, 48, 4}, 3.2}, {{6, 51, 4.4}, 3.4}, {{3.5, 61, 3.9}, 1.9}, {{2, 64, -1}, 0.4}}, 0.56);
        limb({{{26, 54, 5}, 5.4}, {{35, 45, 4.4}, 4.1}, {{41, 41, 4}, 4}, {{43, 32, 4.3}, 3.6}, {{43, 25, 3.8}, 3.1}, {{43, 19, 3.4}, 2.4}, {{38, 13, -1}, 0.6}}, 0.86);
        limb({{{41, 39, 3.7}, 3.1}, {{44, 46, 3.5}, 2.5}, {{42.5, 55, 3.9}, 2.8}, {{45, 61, 3.8}, 1.7}, {{42, 64, -1}, 0.4}}, 0.62);
        limb({{{44, 46, 4}, 1.6}, {{37, 41, 6}, 1.1}, {{32, 34, 1}, 0.4}}, 0.64);
        limb({{{23, 55, 6}, 5.1}, {{17, 59, 4}, 3.7}, {{9, 60, 3.7}, 2.7}, {{3, 61, -1}, 0.8}}, 0.65);
        limb({{{24, 54, 5}, 5.1}, {{31, 59, 4}, 4.3}, {{39, 60, 3.6}, 2.8}, {{44, 59, -1}, 1.1}}, 0.65);
        limb({{{20, 53, 5}, 3.6}, {{24, 59, 4}, 3.1}, {{26, 64, -1}, 0.6}}, 0.42);

        // A fork caught in the brambles between the roots.
        limb({{{32, 48, 4}, 2.6}, {{31, 39, 5}, 2.3}, {{24, 33, 3}, 1.8}, {{21, 21, 1}, 0.5}}, 0.65);
        bramble({5, 47, 1}, {6, 42, 9}, {13, 37, 8});
        bramble({16, 23, 1}, {12, 20, 10}, {19, 16, 8});
        bramble({38, 48, 1}, {41, 43, 9}, {37, 36, 7});
        bramble({40, 35, 1}, {41, 29, 9}, {36, 25, 4});
        bramble({8, 38, 1}, {15, 33, 11}, {26, 28, 7});
        bramble({13, 34, 7}, {24, 41, 10}, {31, 39, 4});
        bramble({37, 32, 1}, {32, 27, 9}, {26, 17, 6});
    }

    void put(PropBuilder& builder, const Vector& origin, bool leaves);

private:
    using Face = std::array<WoodCorner, 4>;
    void limb(std::initializer_list<Limb::Bend> bends, double moss, bool broken = false);
    void shelf(Vector base, Vector out, double wide);
    void bramble(Vector root, Vector joint, Vector tip);
    Leaves green_;
    bool fine_, simple_;
    std::vector<Face> faces_;
    std::vector<Corner> shadow_;
};

void FallenBough::limb(std::initializer_list<Limb::Bend> bends, double moss, bool broken) {
    // Seen through the crown in the small views, the fine twigs are thinner than a pixel.
    if (simple_ && !broken && bends.begin()->thick < 2) return;
    Limb log;
    log.bends = bends;
    log.bark = BarkSort::kBare;
    log.sides = broken ? (fine_ ? 10 : 8) : fine_ ? 6 : 4;
    log.steps = fine_ && (broken || bends.begin()->thick >= 3) ? 2 : 1;
    log.around = 2 + bends.begin()->at.y * 0.33;
    log.moss = moss;
    log.is_on_ground = true;
    auto sides = grow_limb(log);
    if (broken) {
        // The fibres tore at different lengths. Keep the two faces on either side of each split together.
        constexpr double torn[] = {2, -1, 2.5, -0.5, 0.3, -1.5, 1.1, 0, 1.4, -0.6};
        const size_t start = sides.size() - static_cast<size_t>(log.sides);
        for (size_t i = start; i < sides.size(); i++) {
            WoodCorner& edge = sides[i].corners[3];
            edge.at = edge.at + edge.along * torn[i - start];
            sides[i == start ? sides.size() - 1 : i - 1].corners[2].at = edge.at;
        }
    }
    for (const LimbQuad& face : sides) faces_.push_back({face.corners[0], face.corners[1], face.corners[2], face.corners[3]});
    if (broken) {
        const Vector end = log.bends.back().at, along = unit(end - log.bends[log.bends.size() - 2].at);
        const auto cut = [&](int i) {
            WoodCorner c;
            c.at = i < 0 ? end - along * 1.8 : sides[sides.size() - static_cast<size_t>(log.sides - i % log.sides)].corners[3].at;
            c.normal = along;
            c.kind = WoodKind::kCut;
            c.around = WoodCorner::kHeart + dot(c.at - end, Vector{-along.y, along.x, 0});
            c.way = WoodCorner::kHeart + c.at.z - end.z;
            c.high = WoodCorner::kHighest;
            c.fold = i < 0 ? 6 : 0;
            c.moss = 0.85;
            return c;
        };
        for (int i = 0; i < log.sides; i += 2) faces_.push_back({cut(-1), cut(i), cut(i + 1), cut(i + 2)});
    }
    if (simple_ || (log.bends.front().thick < 2 && !broken)) return;
    log.kind = WoodKind::kPlain;
    log.sides = 4;
    log.steps = 1;
    add_limb(log, shadow_);
}

void FallenBough::bramble(Vector root, Vector joint, Vector tip) {
    if (simple_) return;
    limb({{root, 0.8}, {joint, 0.52}, {tip, 0.16}}, 0);
    for (int i = 0; i < 12; i++) {
        const double turn = i * 2.5 + joint.x;
        const Vector out{std::cos(turn), std::sin(turn), 0};
        Leaves::Leaf leaf;
        leaf.root = joint + ((i < 5 ? root : tip) - joint) * (std::abs(i - 5) * 0.16);
        leaf.like.colours = kVineColours;
        leaf.like.form = LeafForm::kLobed;
        leaf.like.light = 0.58;
        leaf.like.own = 0.5 + 0.32 * out.y;
        const double slope = 1.4 + 0.65 * std::cos(i * 1.4);
        leaf.normal = unit(out + Vector{0, 0, slope});
        leaf.down = unit(out * slope - Vector{0, 0, 1});
        leaf.long_by = 5.6 - 0.32 * std::abs(i - 5);
        leaf.wide = 0.94;
        green_.add(leaf);
    }
}

// Half discs growing from the side of damp wood, with a pale rim.
void FallenBough::shelf(Vector base, Vector out, double wide) {
    if (simple_ && wide < 2.5) return;
    const Vector side{-out.y, out.x, 0};
    const int count = fine_ ? 6 : 4;
    const auto at = [&](int i, int row) {
        const double turn = kPi * (static_cast<double>(i) / count - 0.5);
        const Vector way = out * std::cos(turn) + side * std::sin(turn);
        const Vector offset = way * (row == 0 ? 0 : wide);
        WoodCorner c;
        c.at = base + offset + Vector{0, 0, wide * (0.18 - row * 0.23)};
        c.normal = row == 0 ? Vector{0, 0, 1} : unit(way + Vector{0, 0, row == 1 ? 1.2 : -0.5});
        c.kind = WoodKind::kFungus;
        c.around = WoodCorner::kHeart + dot(offset, side) * 1.45;
        c.way = WoodCorner::kHeart + dot(offset, out) * 1.45;
        c.moss = row == 0 ? 0 : 1;
        c.high = WoodCorner::kHighest;
        return c;
    };
    for (int i = 0; i < count; i++) faces_.push_back({at(i, 2), at(i + 1, 2), at(i + 1, 1), at(i, 1)});
    for (int i = 0; i < count; i += 2) {
        faces_.push_back({at(i, 0), at(i, 1), at(i + 1, 1), at(i + 2, 1)});
        faces_.push_back({at(i, 0), at(i + 2, 2), at(i + 1, 2), at(i, 2)});
    }
}

void FallenBough::put(PropBuilder& builder, const Vector& origin, bool leaves) {
    const bool around = AllAround::is_on();
    const double y = origin.y + 46;
    PropBuilder::Order order{origin.z < 0 ? Props::kOnLower : Props::kOnUpper, builder.row_of(y), PropBuilder::kBodyTurn, y, origin.x + 24};
    order.stays = true;  // A low obstacle never needs to disappear to show the player.
    if (!around) {
        // Long faces of the coarse roots cross near their ends. Draw the higher root last even if
        // the centre of its face lies farther north than the one underneath.
        const Vector order_by = simple_ ? Vector{0, 1, 4} : kPlantEye;
        const auto depth = [&](const Face& face) { return dot(face[0].at + face[1].at + face[2].at + face[3].at, order_by); };
        std::stable_sort(faces_.begin(), faces_.end(), [&](const Face& a, const Face& b) { return depth(a) < depth(b); });
    }
    std::vector<Corner> wood;
    Modeller plain(space_on_floor(origin.x, origin.y, origin.z, 0, 0), false, wood);
    for (const Face& face : faces_) {
        if (!around && dot(cross(face[2].at - face[0].at, face[3].at - face[1].at), kPlantEye) <= 0) continue;
        if (leaves) {
            for (WoodCorner c : face) {
                c.at = c.at + origin;
                wood.push_back(c.packed());
            }
        } else {
            // In the small views crowns are pictures. Keep the fallen wood round there too.
            Modeller::Skin skin[4];
            for (int i = 0; i < 4; i++) {
                const WoodCorner& c = face[static_cast<size_t>(i)];
                skin[i] = {c.at, c.normal, c.light, {}};
            }
            const auto colour = face[0].kind == WoodKind::kFungus ? PaintBox::kTan : face[0].kind == WoodKind::kCut ? PaintBox::kBrown :
                                face[0].moss > 0.48 ? PaintBox::kForest : PaintBox::kGreyWood;
            plain.face(skin, painted(colour, Matter::kWood, 0.95));
        }
    }
    if (leaves) {
        auto plants = green_.take();
        plants.insert(plants.end(), shadow_.begin(), shadow_.end());
        for (Corner& c : plants) {
            c.x += static_cast<float>(origin.x);
            c.y += static_cast<float>(origin.y);
            c.z += static_cast<float>(origin.z);
        }
        builder.add_whole(order, plants, wood);
    } else builder.add_body(order, wood);
    builder.add_foot(order.row, origin.x + 24, origin.y + 9, origin.z, 24, 8, 175, true);
}

}  // namespace

void add_fallen_bough(PropBuilder& builder, const Props::Trunk& trunk, bool leaves) {
    FallenBough bough(builder.is_fine(), leaves);
    bough.grow();
    bough.put(builder, {trunk.x - 24, trunk.y - 55, trunk.lower ? kLowerFloor : 0}, leaves);
}

}  // namespace beyond
