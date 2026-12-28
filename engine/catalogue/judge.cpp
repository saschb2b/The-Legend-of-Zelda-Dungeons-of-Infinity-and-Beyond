#include "catalogue/judge.h"

#include <algorithm>
#include <cmath>

#include "catalogue/lean.h"
#include "view/matter.h"
#include "view/modeller.h"

namespace beyond {

namespace {

constexpr int kSide = 72;  // of a picture that nobody looks at
constexpr double kDrawnUp = 0.6745;  // The game's camera sees each pixel of height so far up: the tangent of its tilt (view/camera.h).

bool is_shade(const Corner& corner) { return (corner.colour >> 24 & 31) == Matter::kShade; }
bool is_card(const Corner& corner) { return corner.colour >> 24 & kIsCard; }

// How far it is from its ground at least, and how far one sees it reach out over its drawing there. What hangs has both on its wall.
Judgement place_of(const Body& body, const Built& built) {
    const Built::Ground& ground = built.ground;
    const Vector way = unit(cross(ground.across, ground.along));
    const double drawn_up = body.place == Body::kHangs ? 0 : kDrawnUp;
    double near = 1e6, beside = 0;
    const auto look = [&](const std::vector<Corner>& corners, bool grows) {
        for (size_t at = 0; at < corners.size(); at++) {
            if (!grows && is_shade(corners[at / 4 * 4])) continue;
            const Vector from = spot_of(corners[at], grows) - ground.at;
            const double away = dot(from, way);
            near = std::min(near, away);
            const double across = dot(from, ground.across) / dot(ground.across, ground.across), along = dot(from, ground.along) / dot(ground.along, ground.along) - std::max(away, 0.0) * drawn_up;
            beside = std::max({beside, body.drawing.x - across, across - body.drawing.x - body.drawing.wide, along - body.drawing.y - body.drawing.tall});
        }
    };
    look(built.seen, false);
    look(built.behind, false);
    look(built.plants, true);
    Judgement found;
    found.hovers = body.place == Body::kRests ? 0 : std::max(near, 0.0);
    found.beside = body.drawing.wide > 0 && body.drawing.tall > 0 ? beside : 0;
    return found;
}

// A pattern has as many pixels along a face as across it. Where it has none the face has one colour, and nobody sees stripes on a narrow edge.
double smeared(const Built& built) {
    double all = 0, wrong = 0;
    for (const std::vector<Corner>* const corners : {&built.seen, &built.behind}) {
        for (size_t first = 0; first + 4 <= corners->size(); first += 4) {
            const Corner* const face = &(*corners)[first];
            if (is_shade(face[0]) || is_card(face[0])) continue;
            Vector places[3];
            double columns[3], rows[3];
            bool painted = false;
            for (int i = 0; i < 3; i++) {
                places[i] = spot_of(face[i], false);
                painted = Paints::place(face[i].u, face[i].v, columns[i], rows[i]) || painted;
            }
            if (painted || face[0].v >= Modeller::kPlain / 2) continue;  // with colours of the view's own, or in the one of a pixel for each corner: neither has a pattern
            const Vector ways[] = {places[1] - places[0], places[2] - places[0]};
            double pixels[2];
            for (int i = 0; i < 2; i++) pixels[i] = std::hypot(columns[i + 1] - columns[0], rows[i + 1] - rows[0]) / std::max(length(ways[i]), 0.01);
            constexpr double kPattern = 0.2, kDrawnOut = 0.25, kLong = 4, kStripes = 2;
            const int along = pixels[0] < pixels[1] ? 0 : 1;  // the way of the stripes
            if (pixels[1 - along] < kPattern) continue;
            const double area = length(cross(ways[0], ways[1]));
            all += area;
            if (pixels[along] < pixels[1 - along] * kDrawnOut && length(ways[along]) > kLong && pixels[1 - along] * length(ways[1 - along]) > kStripes) wrong += area;
        }
    }
    return all > 1 ? wrong * 100 / all : 0;
}

}  // namespace

const Rule kRuleTable[kRules] = {
    {&Judgement::shows, 2, "the game shows its inner side"},
    {&Judgement::open, 1.5, "one sees into it from another side"},
    {&Judgement::hovers, 1.5, "it hovers over its ground"},
    {&Judgement::beside, 3.5, "it reaches out over its drawing"},
    {&Judgement::smeared, 25, "its pattern is drawn out to stripes"},
    {&Judgement::crowded, 4, "it has more faces than one can see"},
};

void Extent::add(const Vector& at) {
    least = {std::min(least.x, at.x), std::min(least.y, at.y), std::min(least.z, at.z)};
    most = {std::max(most.x, at.x), std::max(most.y, at.y), std::max(most.z, at.z)};
}

Extent extent_of(const Built& built) {
    Extent all;
    for (const std::vector<Corner>* const corners : {&built.seen, &built.behind}) {
        for (const Corner& corner : *corners) {
            if (!is_shade(corner)) all.add(spot_of(corner, false));
        }
    }
    for (const Corner& corner : built.plants) all.add(spot_of(corner, true));
    return all;
}

double side_of_front(const Body& body, const Built& built) {
    const Vector front = front_of(body, built);
    return std::atan2(-front.x, front.y) * 180 / 3.14159265358979;
}

Sight sight_of(int number, const Body& body, const Built& built) {
    constexpr double kGame = 56, kLower = 30, kAbove = 88, kBelow = -35, kAcross = 78, kLevel = 15, kHalfTurn = 180, kHisEye = 14, kPast = 25;
    if (number == kAround) return {0, kGame};
    const bool hangs = body.place == Body::kHangs;
    const double before = side_of_front(body, built);
    if (number == kBeside) return {before + kHalfTurn / 2, 0};
    if (number == kBehindHim) return {before + kPast, kHisEye};  // a little past it, so that one sees how deep it is
    if (number > kAround) return hangs ? Sight{before, kBelow} : Sight{0, kAbove};
    if (hangs || body.place == Body::kLeans) return {before - kAcross + number * 2 * kAcross / (kAround - 1), hangs ? kLevel : kLower};
    return {number * 2 * kHalfTurn / kAround, kLower};
}

Judgement judge(const Body& body, const Built& built, const Built& plain) {
    Judgement found;
    if (!built.faces()) return found;
    const Built& shown = plain.faces() ? plain : built;  // by the game
    found.hovers = place_of(body, built).hovers;
    found.beside = place_of(body, shown).beside;
    found.smeared = smeared(built);
    const Extent size = extent_of(built);
    Portrait how;
    how.side = kSide;
    how.middle = size.middle();
    how.scale = kSide * 0.86 / std::max(length(size.size()), 6.0);
    for (int i = body.place == Body::kEncloses ? kAround : 0; i < kSights; i++) {  // Nobody gets out of a room to look at it from there.
        const Seen seen = look_at(built, how, sight_of(i, body, built));
        found.open = std::max(found.open, seen.inside * 100);
    }
    if (!plain.faces()) return found;
    const Extent height = extent_of(plain);
    how.middle = height.middle();
    how.scale = kSide * 0.86 / std::max(length(height.size()), 6.0);
    const Seen seen = look_at(plain, how, sight_of(kAround, body, plain));
    found.shows = seen.inside * 100;
    found.crowded = static_cast<double>(plain.faces()) / std::max(seen.share * kSide * kSide / (how.scale * how.scale), 1.0);
    return found;
}

}  // namespace beyond
