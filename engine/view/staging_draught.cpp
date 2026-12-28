// What comes through a wall beside which the hero stands still (game/scripts/NovaDraught.gml): the air makes flames lean, somebody who sleeps shakes crumbs
// out of the wall, and under a door that is shut there is some of the light of the next room.
#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/staging.h"

namespace beyond {

void Staging::feel_draught() {
    enum { kBreath = 2, kGap = 3 };  // NovaComes
    Instance* const draught = find(kDraught);
    if (!draught) {
        crumbs_ = 0;
        return;
    }
    const int comes = static_cast<int>(read(draught, "Comes")), number = static_cast<int>(read(draught, "Door", kNoone));
    if (comes != kGap) stage_.draught = {static_cast<float>(draught->x), static_cast<float>(draught->y), static_cast<float>(read(draught, "Air"))};
    stage_.in_draught = draught->bearer;
    if (comes != kGap && comes != kBreath) return;
    const auto door = std::find_if(rooms_.doors().begin(), rooms_.doors().end(), [&](const Door& one) { return one.id == number; });
    WallFrame frame;
    if (door == rooms_.doors().end() || !rooms_.find_frame(*door, frame)) return;
    if (comes == kGap) return shine_under(*door, frame, *draught);
    const int crumbs = static_cast<int>(read(draught, "Crumbs"));
    if (crumbs > crumbs_) add_crumbs(frame, crumbs - crumbs_);
    crumbs_ = crumbs;
}

// A bright line in the gap, and what of it lies on the floor before that. Somebody's feet take some of both, and what glitters in there gives a little more.
void Staging::shine_under(const Door& door, const WallFrame& frame, Instance& gap) {
    constexpr int kSpots = 13;
    constexpr double kMiddle = 16;
    constexpr float kApart = 1.28f, kThin = 1.75f, kSoft = 1.9f;  // so sharp that two feet are two
    constexpr float kTeeth = 2.4f;
    constexpr Colour kFire{1.00f, 0.66f, 0.34f}, kGold{1.00f, 0.88f, 0.55f};
    const auto number = [&](const char* name) { return static_cast<float>(read(&gap, name)); };
    const float shine = number("Shine"), much = number("There") * shine, feet[] = {number("FootA"), number("FootB")}, wide = number("FootWide") + 0.2f, glint = number("Glint");
    const auto place = [&](double aside, double out) {
        const WallFrame::Place at = frame.at(kMiddle, Door::kDeep, 0);
        return Place{static_cast<float>(at.x + (door.across ? 0 : aside) - door.across * out), static_cast<float>(at.y + (door.across ? aside : 0) - door.down * out), static_cast<float>(at.z)};
    };
    if (much <= 0) return;
    float left = 0;
    for (int i = 0; i < kSpots; i++) {
        const float aside = (static_cast<float>(i) - (kSpots - 1) / 2.0f) * kApart;
        float light = 1;
        for (const float foot : feet) light = std::min(light, 0.06f + 0.94f * softly(part_of(std::fabs(aside - foot), wide, wide + kSoft)));
        left += light / kSpots;
        stage_.glows.push_back({Glow::kPool, place(aside, 0.4), kThin, 1, kFire * (0.82f * much * light)});
        // A carpet makes a floor brighter, and in a dark room there is nothing that could get brighter.
        if (shine >= 1 && i % 4 == 2) stage_.glows.push_back({Glow::kPool, place(aside, 5), 9, 1, kFire * (0.12f * much * light)});
    }
    const float way = static_cast<float>(door.across ? door.across : door.down);
    Glow carpet{Glow::kCarpet, place(0, 0), 13, -18 * way, kFire * (1.4f * much * left)};
    carpet.aside = door.across != 0;
    stage_.glows.push_back(carpet);
    // What glitters is seen between the teeth of the door's edge.
    float aside = glint - kTeeth;
    for (const char* piece : {"GlintA", "GlintB", "GlintC"}) {
        const float bright = number(piece);
        if (bright > 0) stage_.glows.push_back({Glow::kPool, place(aside, 0.5), 0.9f + 0.3f * bright, 1, kGold * (1.2f * bright)});
        aside += kTeeth;
    }
}

}  // namespace beyond
