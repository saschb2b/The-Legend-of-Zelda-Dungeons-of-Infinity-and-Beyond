#include "view/ground_boards.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/chance.h"
#include "view/grit.h"
#include "view/ground.h"
#include "view/ground_slabs.h"

namespace beyond {

namespace {

constexpr float kYears = 0.86f;  // for a pixel: so far do the lines lie apart that a tree has grown
constexpr Paint kBranch = 0x4a2a14, kIron = 0x39332f, kBareIron = 0x857d74, kOldWax = 0x5d4a38, kRubbed = 0xb48e5e;

// Around a branch the years of the tree make way for it.
struct Knot {
    float bends = 0, in = 0;  // how far they do, and how far inside of the branch it is, from 0 to 1
};
Knot knot_at(const Board& board, float across, float down) {
    const float x = across - board.knot_x, y = down - board.knot_y;
    if (board.knot <= 0 || std::fabs(x) > 8) return {};
    const float far = square(x * (1 / 3.4f)) + square(y * (1 / 1.35f));
    if (far > 6) return {};
    const float own = std::sqrt(square(x * (1 / 1.35f)) + square(y)) / board.knot;
    return {1.9f * board.knot / (1 + 1.4f * far * far), 1 - std::min(own, 1.0f)};
}

}  // namespace

void work_board(const GroundPlace& here, const Grit& grit, bool is_fine, const Slab& slab, float edge, Paint& colour, float& bright, GroundTexel& texel) {
    const Board& board = slab.board;
    const float across = here.at_x - slab.x, down = here.at_y - slab.y, worn = here.walked;
    // Numbers that change slowly along the board, and quickly across it
    const int x = here.x + slab.grit_x, y = here.y + slab.grit_y;
    const float wave = *grit.row(Grit::kWide, x / 3, y), pore = *grit.row(Grit::kRough, x / 5, y * 2);
    const Knot knot = knot_at(board, across, down);

    // The years: a saw has cut through the shells of a tree that was thicker at its foot.
    const float beside = down - board.heart, below = board.deep + board.tapers * across, years = kYears * std::sqrt(1.6f * beside * beside + below * below) + knot.bends + 0.34f * wave;
    const float part = years - std::floor(years), late = part < 0.82f ? square(part * (1 / 0.82f)) * part : 0.82f * (1 - part) * (1 / 0.18f);
    const float much = is_fine ? 1.0f : 0.55f;
    bright *= 1 + much * (0.075f - 0.33f * late * (1 - 0.35f * worn)) + 0.045f * pore + 0.035f * wave;
    // What grows late in a year is hard, so brooms have left it standing a little, and where most feet go it is all smooth. One that has come up ends in rounder edges.
    texel.high += (0.15f * late - 0.03f + 0.03f * pore) * (1 - 0.75f * worn) + board.cups * (1 - square(down * slab.per_tall)) + board.proud * soft_step(0, 1.7f, edge);

    if (knot.in > 0) {
        const float ring = std::fabs(std::sin(knot.in * 7.0f)), much_of_it = soft_step(0, 0.35f, knot.in);
        colour = mixed(colour, kBranch, 0.62f * much_of_it);
        bright *= 1 + much_of_it * (0.16f * ring - 0.12f);
        texel.high += 0.20f * soft_step(0, 0.75f, knot.in) + 0.05f * much_of_it * ring;  // the hardest of all
        texel.gloss += 0.10f * much_of_it;
    } else if (knot.bends > 0) {
        bright *= 1 - 0.05f * std::min(knot.bends, 1.6f);
    }

    const float from_left = here.at_x - slab.left, from_right = slab.right - here.at_x, from_end = std::min(from_left, from_right);
    constexpr float kCurled = 7;
    if (from_end < kCurled) texel.high += board.curls[from_left < from_right ? 0 : 1] * square(1 - std::max(from_end, 0.0f) * (1 / kCurled));
    for (int i = 0; i < 2 && from_end < Board::kLongestSplit; i++) {
        const float along = i == 0 ? from_left : from_right;
        if (board.splits[i] <= 0 || along > board.splits[i]) continue;
        // It gets thinner on its way, and follows the years.
        const float left = 1 - along / board.splits[i], off = std::fabs(down - board.split_y[i] - 0.45f * wave), open = (1 - soft_step(0.10f + 0.16f * left, 0.28f + 0.20f * left, off)) * std::min(4 * left, 1.0f);
        bright *= 1 - 0.55f * open;
        texel.high -= 0.40f * open;
        texel.gloss *= 1 - open;
    }

    constexpr float kNailed = 4.6f;
    if (from_end < kNailed) {
        for (int i = 0; i < 4; i++) {
            const float along = (i % 2 == 0 ? from_left : from_right) - board.nails[i][0], aside = (i < 2 ? here.at_y - slab.top : slab.bottom - here.at_y) - board.nails[i][1], far = std::sqrt(along * along + aside * aside);
            // Rust has run into the wood along its fibres.
            if (std::fabs(aside) < 0.5f && std::fabs(along) < 2.4f) bright *= 1 - 0.13f * (1 - std::fabs(along) * (1 / 2.4f)) * (1 - 2 * std::fabs(aside));
            if (far > 1.05f) continue;
            // The hammer has pressed the wood in around it. Its head is round, so one side of it has the light, and feet have rubbed it bare. The lighter qualities have too few
            // texels for that: there it is only dark.
            const float head = 1 - soft_step(0.40f, 0.62f, far), dent = 1 - soft_step(0.55f, 1.05f, far);
            texel.high += is_fine ? 0.21f * head * (1 - square(far * (1 / 0.62f))) - 0.08f * dent : -0.16f * dent;
            bright *= 1 - 0.30f * dent * (1 - head);
            texel.metal = std::max(texel.metal, 0.60f * head);
            texel.gloss += (0.50f + 0.20f * worn - texel.gloss) * head;
            colour = mixed(colour, is_fine ? mixed(kIron, kBareIron, 0.65f * worn) : kIron, 0.85f * head);
        }
    }

    // Dirt stays along its edges where nobody walks, and there its colour is that of old wax. Between the door, the hearth and the bed feet have rubbed that off, so
    // the wood is pale there and shines a little.
    const float dirt = here.dirt(), beside_edge = 1 - soft_step(0.2f, 1.9f, edge + 0.5f * pore), rubbed = soft_step(0.12f, 0.80f, worn + 0.10f * wave) * (0.86f + 0.14f * pore);
    bright *= (1 - 0.20f * beside_edge * (1 - 0.7f * worn)) * (1 - 0.14f * dirt) * (1 + 0.09f * rubbed);
    colour = mixed(mixed(colour, kOldWax, 0.42f * dirt), kRubbed, 0.34f * rubbed);
    texel.gloss += 0.09f * rubbed;
    texel.gloss *= 1 - 0.35f * late;
}

namespace {

constexpr float kBorderLong = 46;  // of a board of the border
constexpr int kBorderBoards = 13;  // so many different ones there are

}  // namespace

BorderBoards::BorderBoards(const GroundPlan& ground) : ground_(ground), boards_(kBorderBoards) {
    for (int i = 0; i < kBorderBoards; i++) {
        Slab& slab = boards_[static_cast<size_t>(i)];
        slab.wide = kBorderLong / 2;
        slab.tall = kTile / 2.0f;
        slab.left = -slab.wide, slab.right = slab.wide, slab.top = -slab.tall, slab.bottom = slab.tall;
        slab.per_wide = 1 / slab.wide, slab.per_tall = 1 / slab.tall;
        slab.grit_x = 37 * i, slab.grit_y = 91 * i;
        slab.lift = static_cast<float>(chance(i, 3, 61)) - 0.5f;
        slab.board = saw_board(slab.wide, slab.tall, [&](int which) { return static_cast<float>(chance(i, ground.number, 100 + which)); });
    }
}
BorderBoards::~BorderBoards() = default;

void BorderBoards::work(const GroundPlace& here, const Grit& grit, bool is_fine, GroundTexel& texel) const {
    constexpr float kFar = 100, kSize = static_cast<float>(kTile);
    const int column = here.column / kTile, row = here.row / kTile;
    const auto to_wall = [&](int across, int down, float far) { return ground_.walls[ground_.around(column + across, row + down)] ? far : kFar; };
    const float x = here.at_x - static_cast<float>(column) * kSize, y = here.at_y - static_cast<float>(row) * kSize;
    const float beside = std::min(to_wall(-1, 0, x), to_wall(1, 0, kSize - x)), above = std::min(to_wall(0, -1, y), to_wall(0, 1, kSize - y));
    GroundPlace on = here;
    const bool runs_down = beside < above;
    if (runs_down) std::swap(on.at_x, on.at_y), std::swap(on.x, on.y);
    const int line = runs_down ? column : row;
    const float along = on.at_x + static_cast<float>(line * 29 % 46), number = std::floor(along / kBorderLong);
    const Slab& slab = boards_[static_cast<size_t>((static_cast<int>(number) * 5 + line * 3) % kBorderBoards)];
    on.at_x = along - (number + 0.5f) * kBorderLong;
    on.at_y -= (static_cast<float>(line) + 0.5f) * kSize;
    const float from_end = std::min(on.at_x - slab.left, slab.right - on.at_x);
    Paint colour{1.0f, 1.0f, 1.0f};
    float bright = 1 + 0.16f * slab.lift;
    work_board(on, grit, is_fine, slab, from_end, colour, bright, texel);
    const float joint = 1 - soft_step(0.12f, 0.42f, std::min(from_end, 0.7f * std::fabs(beside - above)));
    bright *= 1 - 0.62f * joint;
    texel.high -= 0.35f * joint;
    texel.red *= colour.red * bright, texel.green *= colour.green * bright, texel.blue *= colour.blue * bright;
}

}  // namespace beyond
