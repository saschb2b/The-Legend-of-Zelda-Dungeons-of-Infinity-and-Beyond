#include "view/posts.h"

#include <algorithm>

#include "view/carvings.h"
#include "view/chance.h"

namespace beyond {

PostForm post_form(int kind) {
    // Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
    constexpr PostForm kForms[kFloorKinds] = {PostForm::kSocket, PostForm::kSocket, PostForm::kSocket, PostForm::kBoulder, PostForm::kPile, PostForm::kStakes,
                                              PostForm::kPile, PostForm::kPile, PostForm::kPile, PostForm::kSquared, PostForm::kBoulder, PostForm::kPile};
    return kForms[std::clamp(kind, 0, kFloorKinds - 1)];
}

PostForm rail_post(int kind) {
    constexpr PostForm kForms[kFloorKinds] = {PostForm::kSocket, PostForm::kSocket, PostForm::kSocket, PostForm::kPile, PostForm::kSocket, PostForm::kStakes,
                                              PostForm::kSocket, PostForm::kPile, PostForm::kPile, PostForm::kSocket, PostForm::kPile, PostForm::kPile};
    return kForms[std::clamp(kind, 0, kFloorKinds - 1)];
}

void add_post(Modeller& to, PostForm form, const Vector& foot, const PostTones& tones, int seed) {
    const double x = foot.x, y = foot.y, z = foot.z;
    const auto block = [&](double half, double low, double high, const Modeller::Paint& paint) {
        to.block({x - half, y - half, z + low}, {x + half, y + half, z + high}, 0.8, paint);
    };
    switch (form) {
        case PostForm::kSocket: {
            Modeller::Paint hollow = tones.shade;
            hollow.light *= 0.35;
            block(3.7, 0, 9.2, tones.mid);
            block(4.2, 8.4, 11.2, tones.light);
            to.block({x - 2.7, y - 2.7, z + 11}, {x + 2.7, y + 2.7, z + 11.3}, 0.1, hollow);
            to.block({x - 1.7, y - 1.7, z + 11.1}, {x + 1.7, y + 1.7, z + 12.6}, 0.8, tones.light);
            break;
        }
        case PostForm::kPile:
            block(3.9, 0, 9.4, tones.mid);
            block(4.3, 9.2, 10.8, tones.light);
            to.tapered({x - 3.2, y - 3.2, x + 3.2, y + 3.2, z + 10.7}, {x - 0.8, y - 0.8, x + 0.8, y + 0.8, z + 12.8}, 0.5, tones.light);
            break;
        case PostForm::kStakes:
            for (const double along : {-1.95, 1.95}) {
                to.turned(x + along, y, {{2, z}, {2, z + 10.6}, {1.7, z + 11.1}, {0.2, z + 11.15}}, tones.mid);
                to.turned(x + along, y, {{1.3, z + 11.1}, {1.2, z + 11.4}, {0.1, z + 11.45}}, tones.light);
            }
            break;
        case PostForm::kSquared:
            block(3.6, 0, 11.6, tones.mid);
            block(4, 6.8, 9.2, tones.shade);
            break;
        case PostForm::kBoulder:
        case PostForm::kStub: {
            const auto by = [&](int which) { return chance(seed, which, 5) - 0.5; };
            constexpr double kHalf = 4.2;
            const bool stub = form == PostForm::kStub;
            const double high = stub ? 9.6 : 11.6;
            to.rock({{x - kHalf + 1.6, y - kHalf + by(1)}, {x + kHalf - 1.4, y - kHalf + 0.4}, {x + kHalf, y - 1 + by(2)}, {x + kHalf - 0.8, y + kHalf - 1}, {x + by(3), y + kHalf},
                     {x - kHalf + 0.6, y + kHalf - 1.6}, {x - kHalf, y - 0.6}}, {x + by(4) * 3, y + by(5) * 2, z + high + by(6)}, z, z + high - 3.4, stub ? tones.mid : tones.light);
            break;
        }
    }
}

}  // namespace beyond
