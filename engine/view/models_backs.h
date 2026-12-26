// What the figures of the dungeons look like from behind. Nobody drew that, and only an eye that goes around the player sees it (AllAround), so none of this is
// built for another one. Each goes on with what its front has: the shell of a beast, the folds of a robe, the feathers of an owl.
#pragma once

#include "view/modeller.h"

namespace beyond {

// `on` is where the front was built (as_statue).
struct BackTones {
    Modeller::Paint light, main, dark;
};
void add_beast_back(const Modeller& on, const BackTones& tones);       // a shell with plates
void add_skull_slab_back(const Modeller& on, const BackTones& tones);  // a spine with its ribs, carved out of the block
void add_ram_back(const Modeller& on, const BackTones& tones);         // fleece
void add_owl_back(const Modeller& on, const BackTones& tones);         // folded wings over a tail
void add_idol_back(const Modeller& on, const BackTones& tones);        // a head with folds and two pointed ears
void add_one_eyed_back(const Modeller& on, const BackTones& tones);    // a bent spine
void add_wizard_back(const Modeller& on, const BackTones& tones, const Modeller::Paint& hair, const Modeller::Paint& hem);
void add_knight_back(const Modeller& on, const BackTones& tones, const Modeller::Paint& gold);
void add_demon_back(const Modeller& on, const BackTones& tones, const Modeller::Paint& skin, const Modeller::Paint& horn);  // the tones are those of its cape
void add_fairy_back(const Modeller& on, const BackTones& tones);       // a hood and a cloak
// The back of a chair or of a niche, which has this outline, and which its front leaves open at this z
void add_panel_back(const Modeller& on, const Outline& outline, const Dot& middle, double z, const BackTones& tones);

}  // namespace beyond
