#include "view/flames.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

struct Look {
    float wide, fine, torn, apart;
    float large, small;  // how far it bends
    float pace;          // of what streams up through it. A small flame is quicker than a large one, but a candle is calm
};
constexpr Look kLooks[Burning::kKinds] = {
    {0.22f, 1.0f, 0.36f, 0.0f, 0.40f, 0.12f, 1.0f},   // a candle
    {0.32f, 1.0f, 1.20f, 0.0f, 0.80f, 0.36f, 1.15f},  // a lamp on the wall
    {0.42f, 1.6f, 1.20f, 1.0f, 0.50f, 0.22f, 1.0f},   // a bowl on the floor
    {1.10f, 1.2f, 1.20f, 1.8f, 0.60f, 0.30f, 1.2f},   // a hearth: low flames along its wood
    {1.00f, 1.2f, 1.10f, 1.6f, 0.50f, 0.25f, 1.3f},   // a stove
    {0.60f, 1.2f, 1.00f, 1.0f, 0.50f, 0.25f, 1.3f},   // a hot plate
    {0.60f, 1.2f, 1.20f, 1.0f, 0.60f, 0.30f, 1.3f},   // a forge: tongues that run over its coals
    {0.60f, 1.2f, 1.00f, 1.0f, 0.50f, 0.25f, 0.6f},   // lava
    {0.26f, 1.0f, 0.20f, 0.0f, 0.22f, 0.08f, 0.9f},   // behind glass
    {0.36f, 1.3f, 1.50f, 0.6f, 0.70f, 0.34f, 1.5f},   // in the storm
    {0.24f, 1.0f, 0.50f, 0.0f, 0.40f, 0.15f, 1.1f},   // in his hand
};

float part_of(double turns) { return static_cast<float>(turns - std::floor(turns)); }

}  // namespace

Flame Flame::of(Burning::Kind kind, int own, const Burning::Moment& now, float tall, float time, float leans) {
    const Look& look = kLooks[kind];
    // The clock begins anew after 100000 steps, and each of these goes a whole number of times through the noise in them.
    const double clock = static_cast<double>(time) / 100000, pace = static_cast<double>(look.pace);
    const auto of_own = [own](int which) { return chance(own, which, 831); };
    Flame flame;
    flame.tall = tall * now.high;
    flame.shape[0] = look.wide * std::min(tall / flame.tall, 1.35f);  // one that ducks does not get narrow
    flame.shape[1] = look.fine;
    flame.shape[2] = look.torn * (0.4f + 0.6f * now.restless);
    flame.shape[3] = look.apart;
    flame.bent[0] = look.large * now.restless;
    flame.bent[1] = look.small * now.restless;
    flame.bent[2] = leans + now.leans + now.across * 1.4f / tall;
    flame.flow[0] = part_of(of_own(1));
    flame.flow[1] = part_of(of_own(2) - clock * std::round(400 * pace));
    flame.flow[2] = part_of(of_own(3));
    flame.flow[3] = part_of(of_own(4) - clock * std::round(950 * pace));
    return flame;
}

}  // namespace beyond
