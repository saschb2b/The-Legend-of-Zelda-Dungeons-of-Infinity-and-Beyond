#include "view/thrown_shadow.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/fire_shade.h"

namespace beyond {

namespace {

constexpr float kLeast = 0.008f, kEnough = 0.03f;  // so little light throws none, and from so much on it is there
constexpr float kOwn = 0.5f, kFree = 5;            // so close to a lamp a body belongs to it, or it is around it,
constexpr float kCarries = 5;                      // and so much further away if that lamp goes about: somebody carries it, or burns
constexpr float kFades = 0.9f, kEnds = 2.5f;       // a shadow is so many times as long as its owner is high,
constexpr float kGoesOn = 1.5f;                    // and starts to end so late if it has to climb something
constexpr float kShape = 0.1f, kClimbs = 0.3f;     // after the point of a shape
constexpr float kSteepest = 5.7f;                  // of its edges
constexpr float kWeak = 0.4f;                      // so strong it is in a light that comes from nowhere: about half of that is gone on the floor (until_there)
constexpr float kNarrow = 0.62f;                   // so wide somebody is from his side
constexpr float kDeepest = FireShade::kHighest;
constexpr float kHalf = 1.8f;                      // so long a shadow would take as much light as it does if it ended there at once,
constexpr float kFull = 0.55f;                      // and so much of a figure is no gap
constexpr float kBefore = 6;                       // pixels before a wall in which a shadow that leaves the floor gets from there to the wall

float part_of(float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); }

float smooth(float value, float from, float to) {
    const float part = part_of(value, from, to);
    return part * part * (3 - 2 * part);
}

float brightness(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

// What a lamp sees of a body: the way through its middle, how steeply the edges of its shadow part from that, and how far off these leave the body. And where on that way it begins and ends.
struct Sight {
    float across, down, steep = 0, first, last, from = 0, till;
};

Sight see_box(const LitBody& body, float x, float y, float far) {
    Sight sight{x / far, y / far, 0, far, far, kDeepest * 8, 0};
    float least = 0, most = 0, corners[4][2];
    for (int i = 0; i < 4; i++) {
        corners[i][0] = x + (i % 2 ? body.wide : -body.wide);
        corners[i][1] = y + (i / 2 ? body.deep : -body.deep);
        const float turned = std::atan2(sight.across * corners[i][1] - sight.down * corners[i][0], sight.across * corners[i][0] + sight.down * corners[i][1]);
        least = std::min(least, turned);
        most = std::max(most, turned);
    }
    const float middle = (least + most) / 2, sine = std::sin(middle), cosine = std::cos(middle), across = sight.across;
    sight.across = across * cosine - sight.down * sine;
    sight.down = sight.down * cosine + across * sine;
    sight.steep = std::min(std::tan(std::min((most - least) / 2, 1.5f)), kSteepest);
    float edges[2] = {0, 0};
    for (const auto& corner : corners) {
        const float along = sight.across * corner[0] + sight.down * corner[1], beside = sight.across * corner[1] - sight.down * corner[0];
        sight.from = std::min(sight.from, along);
        sight.till = std::max(sight.till, along);
        const float turned = beside / std::max(along, 0.5f);
        if (turned < edges[0]) edges[0] = turned, sight.first = std::max(along, 0.5f);
        if (turned > edges[1]) edges[1] = turned, sight.last = std::max(along, 0.5f);
    }
    return sight;
}

Sight see_round(const LitBody& body, float x, float y, float far) {
    const float across = x / far, down = y / far;
    const float along = std::hypot(body.wide * across, body.deep * down), beside = std::hypot(body.wide * down, body.deep * across);
    const float inside = std::max(far * far - along * along, 1.0f);
    return {across, down, std::min(beside / std::sqrt(inside), kSteepest), inside / far, inside / far, far - along, far + along};
}

}  // namespace

bool ThrownShadow::fall(const Lamp& light, float reach, const LitBody& body) {
    if (light.worn >= 0 && light.worn == body.whom) return false;
    const float x = body.x - light.x, y = body.y - light.y, high = light.z - body.floor, far = std::hypot(x, y);
    const float lifted = std::min(body.lift, high - 1), top = lifted + body.tall;  // Whoever is above a lamp has none on the floor, but a wall keeps its own until that is gone.
    const bool is_figure = body.shape == LitBody::kFigure;
    if (high < 2 || far < 0.01f || far > reach + std::max(is_figure ? body.wide * kNarrow : body.wide, body.deep) * 1.5f) return false;
    // From the lamp to the closest place of the body
    float apart = std::max(far - 4, 0.0f);
    if (body.shape == LitBody::kBox) apart = std::hypot(std::max(std::fabs(x) - body.wide, 0.0f), std::max(std::fabs(y) - body.deep, 0.0f));
    if (body.shape == LitBody::kRound) apart = far * std::max(1 - 1 / std::max(std::hypot(x / body.wide, y / body.deep), 0.01f), 0.0f);
    const float over = std::max(high - top, 0.0f), arrives = std::max(1 - (apart * apart + over * over) / (reach * reach), 0.0f);
    const float strong = body.there * left_of(body.parted, 0) * (light.unseen ? kWeak : 1) * part_of(apart - (light.fixed || light.worn >= 0 ? 0 : kCarries), kOwn, kFree) * part_of(arrives * arrives * brightness(light.colour), kLeast, kEnough);
    if (strong <= 0) return false;

    const Sight sight = body.shape == LitBody::kBox ? see_box(body, x, y, far) : body.shape == LitBody::kRound ? see_round(body, x, y, far) : Sight{x / far, y / far, body.wide / far, far, far, far - 1.5f, far};
    const float from = std::max(sight.from, 0.5f), begins = sight.till * high / (high - lifted);
    float end = std::min(std::sqrt(std::max(reach * reach - high * high, 1.0f)), begins + kEnds * body.tall);
    if (high > top) end = std::min(end, sight.till * high / (high - top) + 2);
    if (end <= from) return false;

    whose = body.whose;
    lift = lifted;
    parted = body.parted;
    // A part of a circle around the lamp. Its light on all that lies further off than this:
    const auto further = [reach](float at) { return std::pow(std::max(1 - at * at / (reach * reach), 0.0f), 3.0f) * reach * reach / 3; };
    takes = strong * (is_figure ? kFull : 1) * std::atan(sight.steep) * std::max(further(begins) - further(std::min(end, begins + kHalf * body.tall)), 0.0f);
    const float known[kNumbers] = {light.x, light.y, high, body.tall, x, y, body.wide, body.deep, sight.steep, sight.first, sight.last, static_cast<float>(body.shape) + kShape, sight.across, sight.down, 0, strong};
    std::copy(std::begin(known), std::end(known), numbers);
    if (is_figure) {
        // Seen from the side somebody is narrower, and has no left and right.
        const float faces = std::fabs(sight.down), narrow = kNarrow + (1 - kNarrow) * faces;
        numbers[4] = body.row;
        numbers[5] = (sight.down > 0 ? -1.0f : 1.0f) / (2 * body.reach * narrow);
        numbers[6] = 0.5f + 0.5f * smooth(faces, 0, 0.35f);
        numbers[7] = std::min(body.deep + 2, body.wide) * narrow;  // half of it for who cannot see its outline
    }
    const auto put = [&](int corner, float along, float side) {
        const float near = std::min(sight.first, sight.last) / along, soft = std::max(kFlame * (1 / near - 1), 1.5f), beside = side * (sight.steep * along + soft + 1);
        corners[corner][0] = light.x + sight.across * along - sight.down * beside;
        corners[corner][1] = light.y + sight.down * along + sight.across * beside;
    };
    put(0, from, -1);
    put(1, end, -1);
    put(2, end, 1);
    put(3, from, 1);
    return true;
}

void ThrownShadow::climb(float part, float from) {
    numbers[11] = std::floor(numbers[11]) + kShape + kClimbs * part;
    numbers[14] = from;
    if (parted < kGone) numbers[15] *= left_of(parted, part) / left_of(parted, 0);
}

float ThrownShadow::left_of(float parted, float climbs) {
    constexpr float kOnWalls = 0.71f, kForThem = 0.7f;
    const float gone = part_of(parted, kLeaves, kGone), left = 1 - gone;
    return left + climbs * ((gone < kForThem ? 1 - (1 - kOnWalls) * gone / kForThem : kOnWalls * left / (1 - kForThem)) - left);
}

float ThrownShadow::until(float at_x, float at_y) const {
    const float *const light = numbers, *const body = numbers + 4, *const edges = numbers + 8, *const way = numbers + 12;
    const float x = at_x - light[0], y = at_y - light[1], high = light[2], tall = light[3], far = x * way[0] + y * way[1];
    const float climbs = std::clamp((edges[3] - std::floor(edges[3]) - kShape) / kClimbs, 0.0f, 1.0f);
    const float top = tall + lift, foot = lift * (1 - climbs * smooth(far - way[2], -kBefore, 0)), away = high / (high - foot);
    if (far <= 0.5f) return 0;
    const float turned = (y * way[0] - x * way[1]) / far;
    const auto reaches = [&](float highest, float further) { return std::clamp(high + (highest - high) * further, 0.0f, kDeepest); };
    const auto soft_at = [&](float near) { return std::max(kFlame * (1 - near), 1.5f * near); };
    const auto stops = [&](float further) { return std::clamp(1.5f - 0.5f * (high + (foot - high) * further), 0.0f, 1.0f); };
    float covered = 0, until = 0, gone = 0;
    if (edges[3] < 1.5f) {
        const float left = std::clamp((edges[0] + turned) * edges[1] / (2 * soft_at(edges[1] / far)) + 0.5f, 0.0f, 1.0f);
        const float right = std::clamp((edges[0] - turned) * edges[2] / (2 * soft_at(edges[2] / far)) + 0.5f, 0.0f, 1.0f);
        covered = std::max(left + right - 1, 0.0f);
        const float held = std::clamp(turned, -0.97f * edges[0], 0.97f * edges[0]);
        float ray[2] = {way[0] - held * way[1], way[1] + held * way[0]}, enters = 0, leaves = 0;
        if (edges[3] < 0.5f) {
            enters = -1e6f;
            leaves = 1e6f;
            for (int i = 0; i < 2; i++) {
                if (std::fabs(ray[i]) <= 0.001f) ray[i] = 0.001f;
                const float one = (body[i] - body[i + 2]) / ray[i], other = (body[i] + body[i + 2]) / ray[i];
                enters = std::max(enters, std::min(one, other));
                leaves = std::min(leaves, std::max(one, other));
            }
        } else {
            const float middle[2] = {body[0] / body[2], body[1] / body[3]}, through[2] = {ray[0] / body[2], ray[1] / body[3]};
            const float steep = through[0] * through[0] + through[1] * through[1], along = middle[0] * through[0] + middle[1] * through[1];
            const float root = std::sqrt(std::max(along * along - steep * (middle[0] * middle[0] + middle[1] * middle[1] - 1), 0.0f));
            enters = (along - root) / steep;
            leaves = (along + root) / steep;
        }
        until = reaches(top, far / (high > top ? std::min(far, leaves) : std::max(enters, 1.0f)));
        covered *= smooth(far - enters, 1, 3) * stops(far / std::max(enters, 1.0f));
        gone = far - leaves * away;
    } else {
        const float distance = edges[1], beside = std::fabs(turned * distance), soft = soft_at(distance / far);
        covered = std::clamp((body[3] - beside) / (2 * soft) + 0.5f, 0.0f, 1.0f) * smooth(far - distance, -1.5f, 1) * (lift > 0 ? stops(far / distance) : 1);
        const float side = std::min(beside / body[3], 1.0f);
        until = reaches(lift + tall * std::sqrt(1 - 0.75f * side * side), far / distance);
        gone = far - distance * away;
    }
    const float fades = 1 - part_of(gone / tall, kFades + (kGoesOn - kFades) * climbs, kEnds);
    covered *= way[3] * fades * (1 - 0.3f * (1 - fades) * (1 - climbs));
    return ShadeOfLamps::until_there(until, covered);
}

}  // namespace beyond
