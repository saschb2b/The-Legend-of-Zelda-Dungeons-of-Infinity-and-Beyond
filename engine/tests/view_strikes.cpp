// Who strikes at the player from where the eye behind him does not look (view/strikes.h): the shadow comes from the side where he is, and goes when one sees him.
#include <cmath>

#include "system_checks.h"
#include "view/strikes.h"

using namespace beyond;

namespace {

// Behind somebody at (100, 100), who looks to the north
TiltedCamera::Follow behind_him(double turn = 0) {
    TiltedCamera::Follow eye;
    eye.x = 100, eye.y = 100, eye.z = 30, eye.away = 90, eye.down = 12, eye.turn = turn;
    return eye;
}

void test_places() {
    double across = 0, up = 0;
    const TiltedCamera::Follow eye = behind_him();
    check(!Strikes::place_on_edge(eye, 100, 100, 10, across, up), "he himself is in the picture");
    check(!Strikes::place_on_edge(eye, 100, 20, 10, across, up), "and so is who stands before him");
    check(Strikes::place_on_edge(eye, 100, 220, 10, across, up) && up == -1 && std::fabs(across) < 0.01, "who is behind the eye comes from below");
    check(Strikes::place_on_edge(eye, 10, 100, 10, across, up) && across == -1, "who is to the left of him from the left");
    check(Strikes::place_on_edge(eye, 190, 100, 10, across, up) && across == 1, "and who is to the right from the right");
    check(Strikes::place_on_edge(behind_him(90), 100, 190, 10, across, up) && across == 1, "an eye that looks to the east has the south on its right");
    check(Strikes::place_on_edge(behind_him(90), -20, 100, 10, across, up) && up == -1, "and the west behind it");
}

void test_shadow() {
    Strikes strikes;
    Strikes::Edge edges[Strikes::kMost];
    const TiltedCamera::Follow eye = behind_him();
    check(!strikes.edges(edges), "nobody strikes");
    float last = 0;
    for (int step = 0; step < 40; step++) {
        strikes.tell({7, 10, 110, 10, 1, false});
        strikes.update(eye, 1, 1);
        check(strikes.edges(edges) && edges[0].shade >= last, "it grows as long as he comes");
        check(edges[0].shade - last < 0.12f, "and softly");
        last = edges[0].shade;
    }
    check(last > 0.5f && edges[0].x < 0.01f && edges[0].light == 0, "a shadow falls into the picture from the left");
    strikes.tell({7, 100, 60, 10, 1, false});
    strikes.update(eye, 1, 1);
    check(strikes.edges(edges) && edges[0].shade < last, "it goes as soon as one sees him");
    for (int step = 0; step < 80; step++) strikes.tell({7, 100, 60, 10, 1, false}), strikes.update(eye, 1, 1);
    check(!strikes.edges(edges), "and nothing is left of it");
    strikes.tell({8, 100, 220, 10, 0.5f, true});
    strikes.update(eye, 1, 4);
    check(strikes.edges(edges) && edges[0].light > 0 && edges[0].shade == 0 && edges[0].y > 0.99f, "what burns throws light from below");
    for (int step = 0; step < 80; step++) strikes.update(eye, 1, 1);
    check(!strikes.edges(edges), "which goes when nobody says any more that it is there");
    for (int who = 0; who < 100; who++) strikes.tell({who, 100, 220, 10, 0.01f * static_cast<float>(who), false});
    strikes.update(eye, 1, 8);
    check(strikes.edges(edges) && edges[0].shade >= edges[1].shade && edges[1].shade >= edges[2].shade, "of many the nearest count");
    strikes.clear();
    check(!strikes.edges(edges), "in another place there is none");
}

void test_cast() {
    const Strikes::Edge none[Strikes::kMost] = {}, shadow[Strikes::kMost] = {{0, 0.5f, 0.6f, 0}}, both[Strikes::kMost] = {{0, 0.5f, 0.6f, 0}, {1, 0.5f, 0, 0.5f}};
    const Strikes::Cast nothing = Strikes::cast(none, 0, 0, 1.5f), there = Strikes::cast(shadow, 0, 0.5f, 1.5f), beside = Strikes::cast(shadow, 0.1f, 0.5f, 1.5f), beyond = Strikes::cast(shadow, 1, 0.5f, 1.5f);
    check(nothing.times[0] == 1 && nothing.plus[0] == 0, "without anybody the picture stays as it is");
    check(there.times[0] < 0.51f && there.times[2] > there.times[0] && there.plus[0] == 0, "a shadow makes its edge darker, and cool");
    check(beside.times[0] > there.times[0] + 0.01f && beside.times[0] < 1, "less so away from that");
    check(beyond.times[0] > 0.999f, "and not at all on the other side");
    const Strikes::Cast light = Strikes::cast(both, 1, 0.5f, 1.5f);
    check(light.plus[0] > 0.49f && light.plus[2] < 0.1f && light.times[0] > 0.999f, "what burns throws warm light");
}

}  // namespace

int main() {
    test_places();
    test_shadow();
    test_cast();
    return result();
}
