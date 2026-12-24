#include "view/ground_litter.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

using Style = GroundStyle;

// What a kind of it is like. Lengths and widths are halves, in pixels.
struct Sort {
    float half, wide, bend;
    float apart;                         // how far those lie from each other that lie together
    float high, gloss, metal;
    Paint dark, light;
};
const Sort& sort_of(Style::What what) {
    static constexpr Sort kSorts[] = {
        {1, 1, 0, 0, 0, 0, 0, 0, 0},
        {3.8f, 0.34f, 0.9f, 4.6f, 0.16f, 0.16f, 0, 0x7d6b47, 0xa8946a},   // straw
        {2.3f, 1.15f, 0.5f, 5.5f, 0.22f, 0.12f, 0, 0x5b4c34, 0x7c6a48},   // leaves
        {1.3f, 1.0f, 0, 5.0f, 0.46f, 0.12f, 0, 0, 0},                     // chips, of the same stone
        {2.6f, 0.62f, 0.3f, 4.5f, 0.42f, 0.20f, 0, 0x7f7560, 0xa0967e},   // bones
        {1.3f, 1.15f, 0, 6.0f, 0.34f, 0.40f, 0, 0x7d736c, 0x9b8f87},      // shells
        {0.9f, 0.7f, 0, 4.0f, 0.40f, 0.85f, 0.8f, 0x7a6748, 0xb79a68},    // ore
        {14, 1.9f, 6.5f, 0, 0.85f, 0.10f, 0, 0x463a30, 0x655546},          // roots
    };
    return kSorts[what];
}

GroundPiece make_piece(Style::What what, float x, float y, float way, float half, float wide, float bend, const Paint& colour) {
    GroundPiece piece;
    piece.what = what, piece.x = x, piece.y = y, piece.across = std::cos(way), piece.down = std::sin(way), piece.half = half, piece.wide = wide, piece.bend = bend, piece.colour = colour;
    const float reach = half + 1.5f;
    piece.left = x - reach, piece.right = x + reach, piece.top = y - reach, piece.bottom = y + reach;
    return piece;
}

// Roots come out below a wall, run into the room and get thin, with one or two smaller ones that leave them.
void grow_roots(const GroundPlan& ground, const GroundUse& use, std::vector<GroundPiece>& pieces) {
    constexpr int kCell = 22;
    const auto near = [&](float x, float y) {
        const int column = std::clamp(static_cast<int>(x) / GroundUse::kStep, 0, use.across() - 1), row = std::clamp(static_cast<int>(y) / GroundUse::kStep, 0, use.down() - 1);
        return use.near()[static_cast<size_t>(row * use.across() + column)];
    };
    const auto on = [](const GroundPiece& piece, float along) {
        const float aside = piece.bend * (1 - along * along);
        return std::pair(piece.x + piece.half * along * piece.across - aside * piece.down, piece.y + piece.half * along * piece.down + aside * piece.across);
    };
    for (int at = 0; at < (ground.width() / kCell) * (ground.height() / kCell); at++) {
        const int column = at % (ground.width() / kCell), row = at / (ground.width() / kCell), which = 660 + ground.number * 31;
        const auto roll = [&](int number) { return static_cast<float>(chance(column * 40 + number, row, which)); };
        float x = (static_cast<float>(column) + roll(0)) * kCell, y = (static_cast<float>(row) + roll(1)) * kCell;
        const uint8_t kind = ground.ground(static_cast<int>(x), static_cast<int>(y));
        const Style& style = style_of(kind);
        if (roll(2) >= style.roots || near(x, y) > 18) continue;
        // Away from the wall
        constexpr float kAround = 8;
        const float right = near(x + kAround, y) - near(x - kAround, y), below = near(x, y + kAround) - near(x, y - kAround), far = std::hypot(right, below);
        if (far < kAround) continue;
        const float back = near(x, y) - 1;
        x -= back * right / far, y -= back * below / far;
        const float way = std::atan2(below, right) + 1.3f * (roll(3) - 0.5f), size = 0.75f + 0.5f * roll(4), half = sort_of(Style::kRoot).half * size;
        const Paint colour = mixed(sort_of(Style::kRoot).dark, sort_of(Style::kRoot).light, roll(5));
        std::vector<GroundPiece> grown{make_piece(Style::kRoot, x + half * std::cos(way), y + half * std::sin(way), way, half, sort_of(Style::kRoot).wide * size, sort_of(Style::kRoot).bend * (2 * roll(6) - 1), colour)};
        for (int i = 0; i < 2; i++) {
            const auto [from_x, from_y] = on(grown[0], -0.5f + 0.7f * roll(7 + i * 4));
            const float aside = way + (i ? -1.0f : 1.0f) * (0.45f + 0.5f * roll(8 + i * 4)), small = half * (0.35f + 0.25f * roll(9 + i * 4));
            grown.push_back(make_piece(Style::kRoot, from_x + small * std::cos(aside), from_y + small * std::sin(aside), aside, small, 1.15f * size, 2.8f * (2 * roll(10 + i * 4) - 1), colour));
        }
        const auto lies = [&](const GroundPiece& piece) {
            for (int i = 0; i < 6; i++) {
                const auto [there_x, there_y] = on(piece, static_cast<float>(i) * 0.4f - 1);
                if (i > 0 && (ground.ground(static_cast<int>(std::floor(there_x)), static_cast<int>(std::floor(there_y))) != kind || use.walked()[use.node(there_x, there_y)] > 0.6f)) return false;
            }
            return true;
        };
        if (!lies(grown[0])) continue;
        for (size_t i = grown.size(); i-- > 0;) {
            if (lies(grown[i])) pieces.push_back(grown[i]);
        }
    }
}

}  // namespace

std::vector<GroundPiece> scatter(const GroundPlan& ground, const GroundUse& use) {
    constexpr int kCell = 11;            // pixels in which some of it may lie together
    std::vector<GroundPiece> pieces;
    grow_roots(ground, use, pieces);
    const auto field = [&](const std::vector<float>& numbers, float x, float y) {
        return numbers[static_cast<size_t>(static_cast<int>(y) / GroundUse::kStep * use.across() + static_cast<int>(x) / GroundUse::kStep)];
    };
    for (int at = 0; at < (ground.width() / kCell) * (ground.height() / kCell); at++) {
        const int column = at % (ground.width() / kCell), row = at / (ground.width() / kCell), which = 640 + ground.number * 31;
        const auto roll = [&](int number) { return static_cast<float>(chance(column * 40 + number, row, which)); };
        const float x = (static_cast<float>(column) + roll(0)) * kCell, y = (static_cast<float>(row) + roll(1)) * kCell;
        const uint8_t kind = ground.ground(static_cast<int>(x), static_cast<int>(y));
        const Style& style = style_of(kind);
        const Style::Litter& litter = style.litter[roll(2) < 0.5f ? 0 : 1];
        if (litter.what == Style::kBare) continue;
        // Most of it lies in corners.
        const float dirt = std::clamp(1 - field(use.near(), x, y) / 22, 0.0f, 1.0f) * (1 - field(use.walked(), x, y));
        if (roll(3) >= litter.often * dirt * (0.35f + 2.6f * std::clamp(field(use.shut(), x, y) - 0.35f, 0.0f, 0.5f))) continue;
        const Sort& sort = sort_of(litter.what);
        const int many = 1 + static_cast<int>(roll(4) * static_cast<float>(litter.many));
        for (int i = 0; i < many; i++) {
            const auto next = [&](int number) { return roll(5 + i * 6 + number); };
            const float turn = 6.2832f * next(0), far = sort.apart * std::sqrt(next(1)) * (many > 1 ? 1.0f : 0.0f), size = 0.7f + 0.6f * next(3);
            const Paint colour = litter.what == Style::kChip ? mixed(0, style.tint.colour, 0.75f + 0.40f * next(5)) : mixed(sort.dark, sort.light, next(5));
            const GroundPiece piece = make_piece(litter.what, x + far * std::cos(turn), y + far * std::sin(turn), 6.2832f * next(2), sort.half * size, sort.wide * (litter.what == Style::kStraw ? 1.0f : size), sort.bend * (2 * next(4) - 1), colour);
            const float end_x = piece.half * piece.across, end_y = piece.half * piece.down;
            const auto is_there = [&](float place_x, float place_y) { return ground.ground(static_cast<int>(std::floor(place_x)), static_cast<int>(std::floor(place_y))) == kind; };
            if (is_there(piece.x, piece.y) && is_there(piece.x - end_x, piece.y - end_y) && is_there(piece.x + end_x, piece.y + end_y)) pieces.push_back(piece);
        }
    }
    return pieces;
}

// Roots don't grow straight.
static float winding(const GroundPiece& piece, float along) { return 0.055f * piece.half * (1 - square(along)) * std::sin(0.42f * piece.half * along + piece.x); }

GroundTouch touch(const GroundPiece& piece, float x, float y) {
    const float right = x - piece.x, below = y - piece.y;
    GroundTouch at;
    at.along = (right * piece.across + below * piece.down) / piece.half;
    const float from_end = std::max(std::fabs(at.along) - 1, 0.0f) * piece.half, along = std::clamp(at.along, -1.0f, 1.0f);
    const float aside = below * piece.across - right * piece.down - piece.bend * (1 - along * along) - (piece.what == Style::kRoot ? winding(piece, along) : 0);
    float wide = piece.wide;
    switch (piece.what) {
        case Style::kLeaf: wide *= std::max(1 - along * along * (0.85f + 0.15f * along), 0.10f); break;
        case Style::kBone: wide *= 0.70f + 0.55f * square(square(along)); break;
        case Style::kChip: case Style::kOre: wide *= std::min(1.0f, 1.75f - 1.4f * std::fabs(along)); break;
        case Style::kRoot: wide *= 0.62f - 0.44f * along; break;
        case Style::kShell: wide *= 0.45f + 0.55f * std::sqrt(std::max(1 - square(at.along - 0.25f), 0.0f)); break;
        default: break;
    }
    at.aside = aside / wide;
    at.in = 1 - std::hypot(aside, from_end * 1.6f) / wide;
    return at;
}

void lay_piece(const GroundPiece& piece, const GroundTouch& at, const GroundPlace& here, GroundTexel& texel) {
    const Sort& sort = sort_of(piece.what);
    if (at.in <= 0) return texel.darken(1 - 0.22f * std::max(1 + at.in * piece.wide / 0.7f, 0.0f));
    const float much = soft_step(0, piece.what == Style::kStraw ? 0.7f : 0.35f, at.in);
    float bright = 1 + 0.06f * here.rough + 0.04f * here.fine, high = std::sqrt(std::min(at.in * 1.4f, 1.0f));
    // The rib of a leaf, whose sides bend up, the ribs of a shell, and the two sides of a chip
    if (piece.what == Style::kLeaf) bright *= 1 - 0.22f * bell(at.aside / 0.22f), high = 0.55f + 0.45f * std::fabs(at.aside);
    else if (piece.what == Style::kShell) bright *= 1 + 0.10f * std::sin(at.aside * 9);
    else if (piece.what == Style::kRoot) bright *= 1 + 0.12f * std::sin(at.aside * 5 + 6 * at.along) - 0.25f * square(at.aside);
    else if (piece.what == Style::kChip || piece.what == Style::kOre) high *= 1 - 0.35f * std::fabs(at.aside + 0.3f * at.along);
    // Dust lies over one end of a bone.
    const float shown = piece.what == Style::kBone ? much * soft_step(-1.0f, -0.35f, at.along + 0.25f * here.wide) : much;
    texel.cover({piece.colour.red * bright, piece.colour.green * bright, piece.colour.blue * bright}, 0.92f * shown);
    texel.high += sort.high * high * shown;
    texel.gloss += (sort.gloss - texel.gloss) * shown;
    texel.metal += (sort.metal - texel.metal) * shown;
}

}  // namespace beyond
