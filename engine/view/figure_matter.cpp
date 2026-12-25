#include "view/figure_matter.h"

#include <algorithm>
#include <iterator>

#include "view/matter.h"
#include "view/things.h"

namespace beyond {

FigureMatter matter_of(const Stand& stand) {
    const ThingType& type = *stand.type;
    const bool is_petrified = stand.condition == Stand::kPetrified;
    const float stone = is_petrified ? 1 : stand.asleep;
    const Surface &own = kSurfaces[type.matter], &rock = kSurfaces[Matter::kStone];
    const auto mixed = [&](float usual, float asleep) { return usual + (asleep - usual) * stone; };
    FigureMatter matter{mixed(own.gloss, rock.gloss), mixed(own.sharp, rock.sharp), mixed(own.metal, rock.metal)};
    for (size_t i = 0; i < std::size(matter.grain); i++) matter.grain[i] = mixed(own.grain[i], rock.grain[i]);
    if (is_petrified) {
        // The game itself has taken its colours. By that one knows what has happened to it, also beside a torch.
        matter.whitens = 0.85f;
        return matter;
    }
    matter.grey = 0.15f * stand.asleep;  // most of its colours are what one knows it by
    matter.clear = type.clear;
    matter.glow = type.glow;
    matter.in_ice = stand.condition == Stand::kFrozen;
    // The game gives him other colours then, by which one sees what happens to him.
    matter.shines = stand.condition == Stand::kStruck || stand.condition == Stand::kBurning || stand.condition == Stand::kShocked;
    return matter;
}

FigureGhost ghost_of(const Stand& stand, bool is_held_up) {
    const float seen = std::max(stand.figure.seen, 0.02f), most = stand.type->spirit;
    // How much of what is behind it has gone in the flat picture
    const auto hidden = [](float part) { return 1 - (part * part + 1 - part) * (1 - part); };
    if (most > 0) {
        // The ground here may be as light as snow, and what of that shone through somebody dead would make him pale. So one sees less of it, and
        // he has the green by himself that the ground lends him there. He comes and goes as he does there.
        constexpr float kHides = 0.90f, kDarker = 0.41f, kFades = 7;
        return {kHides * hidden(seen) / (hidden(most) * seen), kDarker, {0, 0.045f, 0.022f}, kFades};
    }
    if (!is_held_up || seen >= 1) return {};
    return {hidden(seen) / seen, (seen * seen + 1 - seen) * seen / hidden(seen), {}, 0};
}

}  // namespace beyond
