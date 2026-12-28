// Glowworms: they sit still, go out for whoever comes close and are back some time after he has gone.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "view/glowworms.h"

using namespace beyond;

namespace {
int checks = 0, wrong = 0;

void check(bool right, const char* what) {
    checks++;
    if (right) return;
    wrong++;
    std::printf("wrong: %s\n", what);
}

constexpr float kX = 100, kY = 80;

Particle leaf() {
    Particle at;
    at.x = kX;
    at.y = kY;
    at.z = 3;
    return at;
}

// Somebody at that place
std::vector<Stand> somebody(const ThingType& type, double x, double y) {
    Stand stand;
    stand.type = &type;
    stand.middle = x;
    stand.spot.y = y;
    stand.casts = true;
    return {stand};
}

// The light that is there after so many steps
float light_of(Glowworms& worms, const std::vector<Stand>& stands, int steps, std::vector<Particle>* last = nullptr) {
    std::vector<Particle> shown;
    worms.step(TiltedCamera(), stands, steps, shown);
    float sum = 0;
    for (const Particle& one : shown) sum += one.strength;
    if (last) *last = shown;
    return sum;
}

void test_nobody() {
    Glowworms worms;
    worms.sit(leaf(), 1, {});
    std::vector<Particle> first, later;
    const float light = light_of(worms, {}, 1, &first);
    bool same = light > 0;
    for (int step = 0; step < 600; step++) {
        same = same && light_of(worms, {}, 1, &later) == light && later.size() == first.size();
        for (size_t i = 0; same && i < later.size(); i++) same = later[i].x == first[i].x && later[i].y == first[i].y && later[i].z == first[i].z;
    }
    check(same, "as long as nobody comes it shines, and neither moves nor blinks");
    check(first.front().x == kX && first.front().y == kY, "where it sits");
    TiltedCamera away;
    away.x = kX + 400;
    std::vector<Particle> shown;
    worms.step(away, {}, 1, shown);
    check(shown.empty(), "what nobody sees is not drawn");
}

void test_somebody() {
    ThingType type;
    type.kind = ThingType::kStanding;
    const std::vector<Stand> far = somebody(type, kX + 70, kY), near = somebody(type, kX + 30, kY);
    Glowworms worms;
    worms.sit(leaf(), 1, far);
    const float whole = light_of(worms, far, 1);
    check(whole > 0 && light_of(worms, far, 100) == whole, "it does not mind who walks by far away");
    float light = whole;
    bool fades = true;
    for (int step = 0; step < 60; step++) {
        const float next = light_of(worms, near, 1);
        fades = fades && next <= light && light - next < 0.2f * whole;
        light = next;
    }
    check(fades && light == 0, "but goes out softly when he comes close");
    check(light_of(worms, near, 2000) == 0, "and stays dark as long as he is there");
    check(light_of(worms, near, 0) == 0, "also while the game stands still,");
    check(light_of(worms, far, 100) == 0, "and for some time after he has gone");
    bool comes = true;
    for (int step = 0; step < 400; step++) {
        const float next = light_of(worms, far, 1);
        comes = comes && next >= light && next - light < 0.05f * whole;
        light = next;
    }
    check(comes && std::fabs(light - whole) < 0.001f * whole, "then its light comes back slowly");

    Glowworms late;
    late.sit(leaf(), 1, near);
    check(light_of(late, near, 0) == 0, "where somebody stands already there is no light at first");
    worms.clear();
    check(light_of(worms, {}, 1) == 0, "and they stay in their room");
}

// Many steps at once, as after a picture that took long, are the same as one after the other.
void test_steps() {
    ThingType type;
    type.kind = ThingType::kStanding;
    const std::vector<Stand> near = somebody(type, kX, kY + 20);
    Glowworms one, many;
    one.sit(leaf(), 0.8f, {});
    many.sit(leaf(), 0.8f, {});
    float by_one = 0;
    for (int step = 0; step < 12; step++) by_one = light_of(one, near, 1);
    check(std::fabs(by_one - light_of(many, near, 12)) < 1e-5f, "a dozen steps at once end where a dozen of them do");
}
}  // namespace

int main() {
    test_nobody();
    test_somebody();
    test_steps();
    std::printf("%d checks, %d wrong\n", checks, wrong);
    return wrong ? 1 : 0;
}
