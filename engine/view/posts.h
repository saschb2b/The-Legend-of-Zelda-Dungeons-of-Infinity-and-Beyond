// Short posts of stone or wood as bodies: at the outer ends of doors in low walls, and in the rails of upper floors.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/modeller.h"

namespace beyond {

enum class PostForm : uint8_t { kSocket, kPile, kStakes, kSquared, kBoulder, kStub };

struct PostTones {
    Modeller::Paint shade, mid, light;
};

PostForm post_form(int kind);  // at the doors of a kind of dungeon
PostForm rail_post(int kind);  // and in its rails, where the game knows just two: a hollow one and one with a point
// Its foot is as wide as 8 pixels all around this place, and its top 10 to 13 above it. `seed` tells rocks from each other.
void add_post(Modeller& to, PostForm form, const Vector& foot, const PostTones& tones, int seed);

}  // namespace beyond
