// Short posts of stone or wood as bodies, in the rails of upper floors.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

enum class PostForm : uint8_t { kSocket, kPile, kStakes };

struct PostTones {
    Modeller::Paint shade, mid, light;
};

PostForm rail_post(int kind);  // of a kind of dungeon. The game knows just two: a hollow one and one with a point
// Its foot is as wide as 8 pixels all around this place, and its top 10 to 13 above it.
void add_post(Modeller& to, PostForm form, const Vector& foot, const PostTones& tones);

}  // namespace beyond
