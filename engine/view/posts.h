// Short posts of stone, bone or wood as bodies: at the outer ends of doors in low walls, and in the rails of upper floors. Every kind of
// dungeon has one form for both.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

enum class PostForm : uint8_t { kSocket, kPile, kBones, kStakes, kSquared, kBoulder, kStub };

struct PostTones {
    Modeller::Paint shade, mid, light;
};

PostForm post_form(int kind);  // of dungeon
// Its foot is as wide as 8 pixels all around this place, and its top 10 to 13 above it. `seed` tells rocks from each other.
void add_post(Modeller& to, PostForm form, const Vector& foot, const PostTones& tones, int seed);

}  // namespace beyond
