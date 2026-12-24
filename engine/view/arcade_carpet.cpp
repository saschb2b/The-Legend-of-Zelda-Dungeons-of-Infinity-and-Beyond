#include "view/arcade_carpet.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/arcade_threads.h"

namespace beyond {
namespace {

constexpr float kBegins = 40, kSquare = 128;  // where the first square of its pattern begins in the room, in pixels, and how large each is
constexpr int kTiles = 16;                    // in each of its rows

float within(float way, float size) { return way - size * std::floor(way / size); }
// To the nearest of the places that come again after each `size`. `way` is less than one and a half of it.
float nearest(float way, float size) { return way > size / 2 ? way - size : way < -size / 2 ? way + size : way; }

}  // namespace

ArcadeCarpet::ArcadeCarpet(int fine) : fine_(fine), stitches_(static_cast<size_t>(static_cast<int>(kMotif) * fine)), threads_(static_cast<size_t>(static_cast<int>(kSquare) * fine)) {}

void ArcadeCarpet::begin_row(int y) {
    const auto middle_of = [&](size_t texel) { return (static_cast<float>(texel) + 0.5f) / static_cast<float>(fine_); };
    const float at_y = middle_of(static_cast<size_t>(y)) - kBegins;
    for (size_t x = 0; x < stitches_.size(); x++) stitches_[x] = stitch_at(middle_of(x), within(at_y, kMotif));
    for (size_t x = 0; x < threads_.size(); x++) threads_[x] = find_thread(middle_of(x), within(at_y, kSquare));
}

// There are no roots before it is clear which of them is the nearest.
ArcadeCarpet::Thread ArcadeCarpet::find_thread(float x, float y) {
    const auto cell = [](float at) { return static_cast<int>(at * (kTiles / kSquare)) & (kTiles - 1); };
    const int tile = cell(y) * kTiles + cell(x);
    const ThreadPiece* found = nullptr;
    float far = square(Thread{}.off), thick = 1, right = 0, below = 0, across = 0, down = 0, on = 0;  // the first two squared
    for (int i = kThreadStarts[tile]; i < kThreadStarts[tile + 1]; i++) {
        const ThreadPiece& piece = kThreadPieces[kThreadsNear[i]];
        const float aside = nearest(x - static_cast<float>(piece.x1) / 16, kSquare), under = nearest(y - static_cast<float>(piece.y1) / 16, kSquare);
        const float wide = static_cast<float>(piece.x2 - piece.x1) / 16, high = static_cast<float>(piece.y2 - piece.y1) / 16;
        const float part = std::clamp((aside * wide + under * high) / std::max(wide * wide + high * high, 0.0001f), 0.0f, 1.0f);  // a dot has no size
        const float its_far = square(aside - wide * part) + square(under - high * part), its_thick = square(static_cast<float>(piece.thick) / 100);
        if (its_far * thick >= far * its_thick) continue;
        found = &piece, far = its_far, thick = its_thick, right = aside, below = under, across = wide, down = high, on = part;
    }
    if (!found) return {};
    const float size = std::max(std::sqrt(across * across + down * down), 0.01f), away = std::sqrt(far), half = static_cast<float>(found->thick) / 100;
    const float strong = static_cast<float>(found->strong1) + static_cast<float>(found->strong2 - found->strong1) * on;
    return {away / half, away, std::clamp((right * down - below * across) / (size * half), -1.0f, 1.0f), static_cast<float>(found->begins) / 16 + on * size, strong / 255, found->colour};
}

ArcadeCarpet::Stitch ArcadeCarpet::stitch_at(float x, float y) {
    GroundTexel texel;    // which is black. So what is there afterwards has been added,
    float keeps = 1;      // and that much of any other colour would be left
    const auto darken = [&](float bright) { texel.darken(bright), keeps *= bright; };
    const auto cover = [&](const Paint& colour, float much) { texel.cover(colour, much), keeps *= 1 - much; };
    // The cord: which of its pieces is the nearest, how far away it is, and where on it, from one half before its middle to one behind it
    float far = 81, on = 0;                   // the first squared
    int nearest_piece = 0;
    for (int i = 0; i + 1 < static_cast<int>(std::size(kCord)); i++) {
        const float across = kCord[i + 1].x - kCord[i].x, down = kCord[i + 1].y - kCord[i].y;
        const float right = nearest(x - kCord[i].x - across / 2, kMotif), below = nearest(y - kCord[i].y - down / 2, kMotif);
        const float part = std::clamp((right * across + below * down) / (across * across + down * down), -0.5f, 0.5f), its = square(right - across * part) + square(below - down * part);
        if (its < far) far = its, on = part, nearest_piece = i;
    }
    constexpr float kThick = 0.62f;
    if (far < square(2.1f * kThick)) {
        const float away = std::sqrt(far);
        darken(1 - 0.22f * (1 - soft_step(kThick, 2.1f * kThick, away)));
        if (const float much = 1 - soft_step(0.8f * kThick, 1.2f * kThick, away); much > 0) {
            const auto length = [](int i) { return std::hypot(kCord[i + 1].x - kCord[i].x, kCord[i + 1].y - kCord[i].y); };
            float along = (on + 0.5f) * length(nearest_piece);  // how much of it comes before
            for (int i = 0; i < nearest_piece; i++) along += length(i);
            const bool is_mended = nearest_piece >= kMendedFrom && nearest_piece < kMendedTo;
            const float twist = std::sin(along * 4.2f), round = std::sqrt(std::max(1 - square(away / kThick), 0.0f));
            cover(kCordColours[is_mended ? 1 : 0], 0.85f * much);
            darken(1 + much * (0.10f * twist + 0.10f * round));
            texel.high += much * (0.14f * round + 0.05f * twist);
        }
    }
    // The chips are stitched, one stitch beside the other
    for (const Chip& chip : kChips) {
        constexpr float kEdge = 1.15f;
        const float right = nearest(x - chip.x, kMotif), below = nearest(y - chip.y, kMotif), off = square(right / chip.wide) + square(below / chip.high);
        if (off >= kEdge * kEdge) continue;
        const float much = 1 - soft_step(0.85f, kEdge, std::sqrt(off)), stitch = std::sin((right + 0.35f * below) * 5.2f);
        cover(chip.colour, 0.85f * much);
        darken(1 + 0.10f * much * stitch);
        texel.high += much * (0.09f + 0.04f * stitch);
    }
    return {keeps, {texel.red, texel.green, texel.blue}, texel.high};
}

void ArcadeCarpet::sew(const GroundPlace& here, GroundTexel& texel) const {
    const auto of = [&](const auto& row) -> const auto& {
        const int size = static_cast<int>(row.size()), at = (here.x - static_cast<int>(kBegins) * fine_) % size;
        return row[static_cast<size_t>(at < 0 ? at + size : at)];
    };
    const Stitch& stitch = of(stitches_);
    texel.darken(stitch.keeps);
    texel.red += stitch.adds.red, texel.green += stitch.adds.green, texel.blue += stitch.adds.blue;
    texel.high += stitch.high;
    const Thread& thread = of(threads_);
    if (thread.away >= 4) return;
    const Paint own = kThreadColours[thread.colour];
    const float strong = thread.strong * (1 - 0.35f * here.walked), much = 1 - soft_step(0.85f, 1.30f, thread.off);
    // Its light lies in the pile beside it,
    const float beside = 0.30f * strong * square(std::max(1 - thread.away / 3.2f, 0.0f));
    texel.red += own.red * beside, texel.green += own.green * beside, texel.blue += own.blue * beside;
    texel.glow = std::max(texel.glow, 0.5f * beside);
    // which it presses down
    texel.high -= 0.10f * (1 - soft_step(1.0f, 2.2f, thread.off));
    if (much <= 0) return;
    // Two strands that are twisted around each other
    const float twist = std::sin(thread.along * 3.6f + thread.side * 1.3f), round = std::sqrt(std::max(1 - thread.off * thread.off, 0.0f));
    texel.cover(mixed(own, 0xffffff, 0.22f * strong * round), much);
    texel.darken(1 - much * (0.16f - 0.16f * twist) * (1 - 0.4f * strong));
    texel.high += much * (0.26f * round + 0.08f * twist);
    texel.gloss += (0.55f - texel.gloss) * much;
    texel.glow = std::max(texel.glow, much * strong * (0.72f + 0.20f * round + 0.08f * twist));
}

void sew_beads(const GroundPlace& here, GroundTexel& texel) {
    const float column = std::floor(here.at_x / 8), row = std::floor(here.at_y / 8), across = here.at_x - 8 * column - 4, down = here.at_y - 8 * row - 4;
    const float off = (std::fabs(across) + std::fabs(down)) / 2.5f, much = 1 - soft_step(0.80f, 1.10f, off);
    texel.high -= 0.10f * (1 - soft_step(1.0f, 1.5f, off));
    if (much <= 0) return;
    // Four sides that meet in a point: the light comes from the upper left
    const float side = (across > 0 ? -0.5f : 0.5f) + (down > 0 ? -0.5f : 0.5f), glint = bell(std::hypot(across + 0.7f, down + 0.7f) / 0.8f);
    const Paint own = (static_cast<int>(column) + static_cast<int>(row)) & 1 ? 0x46e0d8 : 0xff58c8;
    texel.cover(own, much);
    texel.darken(1 + much * (0.22f * side - 0.12f));
    texel.cover(0xffffff, 0.6f * glint);
    texel.high += much * 0.5f * (1 - off);
    texel.gloss += (0.9f - texel.gloss) * much;
    texel.glow = std::max(texel.glow, much * (0.40f + 0.12f * side + 0.3f * glint) * (1 - 0.35f * here.walked));
}

namespace {

struct Mat {
    float left, top, right, bottom;           // in the room
    Paint own;                                // the tube along its edge
    bool has_tube;
};
constexpr Mat kMats[] = {
    {232, 454, 280, 472, 0xd99a1c, false},
    {340, 93, 372, 143, 0xff4a40, true}, {374, 93, 406, 143, 0x86e048, true}, {408, 93, 440, 143, 0x4c9cff, true}, {440, 93, 472, 143, 0xa868ff, true},
};

// Coarse bristles of the colour of old wine, a gold braid around the middle, and studs of brass
void shade_doormat(const GroundPlace& here, const Mat& mat, float edge, GroundTexel& texel) {
    const float bristle = std::sin(here.at_x * 5.1f + 1.8f * here.fine) * std::sin(here.at_y * 4.7f + 1.8f * here.rough), braid = std::fabs(edge - 3.6f) / 0.75f;
    texel.paint(mixed(0x4c0a14, 0x8a2028, soft_step(3.4f, 5.2f, edge)), 1 + 0.13f * bristle + 0.10f * here.wide);
    texel.high += 0.09f * bristle;
    texel.gloss = 0.05f;
    if (const float much = 1 - soft_step(0.8f, 1.15f, braid); much > 0) {
        const float twist = std::sin((here.at_x + here.at_y) * 3.0f + (edge - 3.6f) * 1.2f);
        texel.cover(mixed(0x8a5410, 0xf0b840, 0.5f + 0.5f * twist), much);
        texel.high += much * (0.20f * std::sqrt(std::max(1 - braid * braid, 0.0f)) + 0.07f * twist);
        texel.gloss += (0.5f - texel.gloss) * much, texel.metal += (0.7f - texel.metal) * much;
    }
    const float across = here.at_x - mat.left - 10, each = std::clamp(std::round(across / 5), 0.0f, 6.0f);
    const float off = std::hypot(across - 5 * each, here.at_y - mat.top - 9) / 1.15f, much = 1 - soft_step(0.85f, 1.10f, off);
    if (much <= 0) return;
    texel.cover(mixed(0xc07c18, 0xffd060, std::max(1 - off, 0.0f)), much);
    texel.high += much * 0.5f * std::sqrt(std::max(1 - off * off, 0.0f));
    texel.gloss += (0.8f - texel.gloss) * much, texel.metal += (0.8f - texel.metal) * much;
}

// Rubber with round knobs, in rows that stand between each other
void shade_rubber(const GroundPlace& here, const Mat& mat, float edge, GroundTexel& texel) {
    const float x = here.at_x - mat.left - 1.5f, y = here.at_y - mat.top - 1.5f;
    const float row = std::round(y / 3), aside = static_cast<int>(row) & 1 ? 3.0f : 0.0f, off = std::hypot(x - aside - 6 * std::round((x - aside) / 6), y - 3 * row) / 1.1f;
    const float knob = 1 - soft_step(0.80f, 1.10f, off), worn = soft_step(0.1f, 0.9f, 0.5f + 0.5f * here.warp + 0.3f * here.wide);
    texel.paint(mixed(0x26232f, 0x34303e, worn), 1 + 0.06f * here.fine + 0.05f * here.rough);
    texel.gloss = 0.24f;
    texel.high += 0.04f * here.fine;
    texel.cover(0x6c6688, 0.75f * knob);
    texel.high += knob * 0.42f * std::sqrt(std::max(1 - off * off, 0.0f));
    texel.gloss += (0.45f - texel.gloss) * knob;
    // A glass tube in a groove
    const float tube = std::fabs(edge - 1.5f) / 0.62f, light = 1 - soft_step(0.80f, 1.15f, tube), beside = 0.34f * square(std::max(1 - std::fabs(edge - 1.5f) / 4.5f, 0.0f));
    texel.red += mat.own.red * beside, texel.green += mat.own.green * beside, texel.blue += mat.own.blue * beside;
    texel.glow = std::max(texel.glow, 0.6f * beside);
    texel.cover(mixed(mat.own, 0xffffff, 0.15f * std::max(1 - tube * tube, 0.0f)), light);
    texel.glow = std::max(texel.glow, 0.52f * light);
    texel.gloss += (0.7f - texel.gloss) * light;
}

}  // namespace

void lay_mats(const GroundPlace& here, GroundTexel& texel) {
    for (const Mat& mat : kMats) {
        const float edge = std::min(std::min(here.at_x - mat.left, mat.right - here.at_x), std::min(here.at_y - mat.top, mat.bottom - here.at_y));
        if (edge <= -2.5f) continue;
        // Beside it there is its shadow. Two of them touch each other.
        const float shade = 1 - 0.50f * soft_step(-2.5f, 0, edge);
        if (edge <= 0) {
            texel.darken(shade);
            texel.glow *= shade;
            continue;
        }
        texel = {};
        // Its edge is round.
        const float round = std::clamp(edge / 0.9f, 0.0f, 1.0f);
        texel.high = 0.75f - 0.55f * square(1 - round);
        mat.has_tube ? shade_rubber(here, mat, edge, texel) : shade_doormat(here, mat, edge, texel);
        texel.darken(0.60f + 0.40f * round);
        return;
    }
}

}  // namespace beyond
