#include "view/ground_snow.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/ground_use.h"
#include "view/snow.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr float kNone = -1.7f;  // so low that nothing of it is to be seen
constexpr float kLowest = -0.62f;  // It lies in the joints of cobbles as if they were no deeper.

// Where people walk only joints and hollows are full of it. What one has laid into the earth to walk on is swept.
float level_on(uint8_t ground) {
    switch (ground) {
        case GroundStyle::kGarden: return 0.85f;
        case GroundStyle::kTrodden: return -0.16f;
        case GroundStyle::kSteps: case GroundStyle::kDoorstep: return -0.50f;
        case GroundStyle::kPotPlate: return -0.95f;  // Somebody comes for the pots.
        case GroundStyle::kDunes: return 0.40f;
        default: return ground >= GroundStyle::kKerbs ? 0.50f : -0.28f;  // Those run along the foot of walls.
    }
}

// Every number becomes the mean of those around it that say something, first along the rows and then down.
void soften(std::vector<float>& field, std::vector<float>& says, int width, int height, int reach) {
    for (const bool down : {false, true}) {
        const std::vector<float> last = field, said = says;
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                float sum = 0, all = 0;
                for (int i = -reach; i <= reach; i++) {
                    const int there_x = down ? x : x + i, there_y = down ? y + i : y;
                    if (there_x < 0 || there_y < 0 || there_x >= width || there_y >= height) continue;
                    const size_t at = static_cast<size_t>(there_y * width + there_x);
                    sum += last[at] * said[at], all += said[at];
                }
                const size_t here = static_cast<size_t>(y * width + x);
                field[here] = all > 0 ? sum / all : last[here];
                says[here] = all / static_cast<float>(2 * reach + 1);
            }
        }
    }
}

float far_from(const Rectangle& box, float x, float y) { return std::hypot(std::max({box.left - x, x - box.right, 0.0f}), std::max({box.top - y, y - box.bottom, 0.0f})); }

// From -1 to 1 and back, softly
float wave(float turn) {
    turn = std::fabs((turn - std::floor(turn)) * 2 - 1);
    return turn * turn * (6 - 4 * turn) - 1;
}

}  // namespace

std::vector<float> find_snow(const GroundPlan& ground, const std::vector<House>& houses, const std::vector<Rectangle>& stalls, double left, double top) {
    const int across = ground.width() / GroundUse::kStep + 2, down = ground.height() / GroundUse::kStep + 2;
    std::vector<float> snow(static_cast<size_t>(across * down)), says(snow.size());
    for (size_t i = 0; i < snow.size(); i++) {
        const int x = std::min(static_cast<int>(i) % across * GroundUse::kStep, ground.width() - 1), y = std::min(static_cast<int>(i) / across * GroundUse::kStep, ground.height() - 1);
        const uint8_t kind = ground.ground(x, y);
        if (kind != GroundStyle::kNothing) snow[i] = level_on(kind), says[i] = 1;
    }
    soften(snow, says, across, down, 3);
    const NoiseField uneven(16, 16, 645);
    for (size_t i = 0; i < snow.size(); i++) {
        const float x = static_cast<float>(static_cast<int>(i) % across * GroundUse::kStep), y = static_cast<float>(static_cast<int>(i) / across * GroundUse::kStep);
        // What somebody has cleared ends in no line.
        const float ragged = static_cast<float>(uneven.at(x / 13, y / 13)) - 0.5f;
        float& level = snow[i];
        for (const House& house : houses) {
            const float west = static_cast<float>(house.x - left), east = west + static_cast<float>(house.wide()), back = static_cast<float>(house.y - top), foot = back + static_cast<float>(house.deep());
            // The wind leaves it at the foot of walls, and most in the corners behind them. Before the front the eaves keep it away.
            const float far = far_from({west, back, east, foot}, x, y);
            const bool before = y > foot && x > west && x < east;
            level += before ? -0.75f * (1 - soft_step(3, 11, far)) : 0.70f * (1 - soft_step(2, 16, far));
            if (house.door < 0) continue;
            // People come and go.
            const float middle = west + static_cast<float>(house.door) + kTile, aside = std::fabs(x - middle) / 17, ahead = (y - foot) / 30;
            if (ahead > -0.3f) level += (kNone - level) * (1 - soft_step(0.45f, 1.35f, std::hypot(aside, ahead) + 0.6f * ragged));
        }
        for (const Rectangle& stall : stalls) {
            const float x_there = x + static_cast<float>(left), y_there = y + static_cast<float>(top);
            const float far = far_from(stall, x_there, y_there);
            level += (kNone - level) * (1 - soft_step(2, 20, far + 18 * ragged * std::min(far / 6, 1.0f)));
        }
    }
    return snow;
}

GroundSnow::GroundSnow(const GroundPlan& ground, int fine) : ground_(ground), fine_(fine), levels_(static_cast<size_t>(ground.width() * fine)) {}

void GroundSnow::find_row(int y, int begin, int end) {
    const int part = GroundUse::kStep * fine_, across = ground_.width() / GroundUse::kStep + 2;
    const float down = (static_cast<float>(y) + 0.5f) / static_cast<float>(part), each = 1 / static_cast<float>(part);
    const int row = static_cast<int>(down);
    const float below = down - static_cast<float>(row);
    const float *const upper = &ground_.snow[static_cast<size_t>(row * across)], *const lower = upper + across;
    for (int column = begin * kTile / GroundUse::kStep; column < end * kTile / GroundUse::kStep; column++) {
        const float left = upper[column] + (lower[column] - upper[column]) * below, right = upper[column + 1] + (lower[column + 1] - upper[column + 1]) * below;
        float* const at = &levels_[static_cast<size_t>(column * part)];
        for (int i = 0; i < part; i++) at[i] = left + (right - left) * ((static_cast<float>(i) + 0.5f) * each);
    }
}

float GroundSnow::level_at(const GroundPlace& here, float found) {
    const float kerb = 0.42f * soft_step(-6, -1, here.paved) * (1 - soft_step(2, 10, here.paved));  // Along the edges of a street nobody walks.
    const float wall = 0.55f * (1 - soft_step(3, 13, here.near)) * soft_step(-0.45f, -0.15f, found);  // and against walls the wind blows it
    return found + 0.30f * here.blotch + 0.20f * here.warp + 0.10f * here.wide - 0.20f * here.walked + kerb + wall;
}

void GroundSnow::lay(const GroundPlace& here, GroundTexel& texel) const {
    constexpr Paint kFresh = kSnowColour, kTrodden = kTroddenSnowColour;
    const float level = level_at(here, levels_[static_cast<size_t>(here.x)]);
    // Only stones look out of it, and no crumbs of earth.
    const float over = level - std::clamp(texel.high, kLowest, 0.04f + 2 * soft_step(-1, 1, here.paved));
    // What has melted at its edge makes the ground there dark and wet.
    if (over < -0.45f) return;
    const float torn = over + 0.055f * here.rough + 0.035f * here.fine, much = soft_step(-0.03f, 0.04f, torn), wet = soft_step(-0.45f, -0.05f, over) * (1 - much);
    texel.darken(1 - 0.24f * wet);
    texel.gloss += (0.34f - texel.gloss) * 0.6f * wet;
    if (much <= 0) return;
    // Its edge is round. Further in it lies in soft waves, which nothing below it shows through.
    const float deep = soft_step(0.10f, 0.90f, over), turn = 0.055f * here.at_x + 0.080f * here.at_y + 0.9f * here.warp + 0.6f * here.blotch;
    const float waves = 0.14f * here.warp + (0.19f + 0.09f * here.blotch) * wave(turn) + 0.05f * here.wide + 0.022f * here.rough;
    const float edge = texel.high + 0.16f + 0.24f * std::sqrt(std::clamp(over + 0.05f, 0.0f, 1.0f)), inside = 0.10f + 0.16f * std::min(level, 1.2f) + waves;
    texel.cover(mixed(kTrodden, kFresh, 0.35f + 0.65f * deep), much);
    texel.darken(1 + much * (0.030f * here.fine + 0.020f * here.rough + 0.030f * here.wide));
    texel.high += (std::min(edge + (inside - edge) * deep, 0.62f) - texel.high) * much;
    // Here and there a flake lies so that it mirrors the sun.
    texel.gloss += ((here.fine > 1.30f ? 0.55f : 0.05f) - texel.gloss) * much;
    texel.metal *= 1 - much;
    texel.soft = much * soft_step(0.05f, 0.5f, over);
}

}  // namespace beyond
