// What becomes of the hero, and how the picture shows it.
#include "script/instance.h"
#include "view/staging.h"

namespace beyond {

// The room stays, goes dark and soft and loses its colours. The last light is on him: he turns in it while everything else is red, and
// when he lies there, it gets cold. If a pendant brings him back, light comes out of him and spreads until nothing else is to be seen, and
// behind it the room has its colours again.
void Staging::die() {
    Instance* const death = find(kDeath);
    const auto is = [&](std::string_view name) { return read(death, name) > 0.5; };
    const bool returns = is("FadeToGame"), rises = is("FadeToWhite");
    hurt_.go(death && !returns, 40, 1);
    lives_.go(find(kRevival) || rises || returns || (death && lives_.part > 0), 90, 1);
    if (!death) {
        dying_ = {};
        lives_ = {};
        return;
    }
    const bool falls = is("StartFade"), turns = is("ShowRed"), is_early = death->alarm[0] >= 0;
    const bool lies = is("FadeToGameOver") || death->alarm[2] >= 0 || !(falls || turns || is_early);
    const float white = static_cast<float>(read(death, "FadeToWhite_Alpha")), out = rises ? white : 0;

    Spotlight wanted;
    wanted.edge = 0.9f;
    wanted.warm = 0.5f;
    if (turns) {
        wanted.reach = lies ? 62 : 78;
        wanted.outside = lies ? Colour{0.30f, 0.22f, 0.32f} : Colour{0.62f, 0.13f, 0.13f};
        wanted.blur = 0.8f;
        wanted.grey = lies ? 0.6f : 0.25f;
    } else if (falls) {
        wanted.reach = 100;
        wanted.outside = {0.42f, 0.26f, 0.28f};
        wanted.blur = 0.55f;
        wanted.grey = 0.3f;
    } else if (is_early) {
        wanted.reach = 180;
        wanted.outside = {0.74f, 0.64f, 0.66f};
        wanted.blur = 0.2f;
    } else {
        // What the player decides is written over this picture.
        wanted.reach = 50 + 16 * lives_.soft();
        wanted.outside = {0.26f, 0.38f, 0.50f};
        wanted.blur = 1;
        wanted.grey = 0.65f;
    }
    dying_ = mix(dying_, wanted, 0.07f);
    if (returns) dying_ = {};
    dying_.at = {hero_.x, hero_.y - 4, hero_.z + 6};
    Spotlight shown = dying_;
    shown.reach += 480 * out * out;
    stage_.show(shown);
    const float back = hurt_.soft() * (1 - softly(out));
    stage_.step_back(0.8f * back);
    stage_.near = 1 + 0.10f * back;
    const float last = back * (lies ? 0.75f : 1);
    stage_.add(10, {hero_.x, hero_.y + 6, hero_.z}, 62, 118, Colour{1.45f, 1.22f, 0.90f} * last, 0, Stage::kAllShades);
    stage_.glows.push_back({Glow::kShaft, {hero_.x, hero_.y + 4, hero_.z}, 26, 118, Colour{0.40f, 0.34f, 0.23f} * (last * 0.8f)});
    if (Instance* const pendant = is("PendantAni") ? death : nullptr) {
        const Place at{hero_.x + 4, hero_.y, hero_.z + hero_.y - static_cast<float>(read(pendant, "PendantAni_Y")) + 6};
        stage_.add(12, at, 0, 46, Colour{0.75f, 0.95f, 0.70f}, 0.5f);
    }
    if (lives_.part <= 0) return;

    const Colour gold{1.0f, 0.86f, 0.52f};
    const float strong = lives_.soft() * (returns ? white : 1);
    stage_.add(11, {hero_.x, hero_.y + 4, hero_.z}, 16, 84 + 120 * out, gold * (2.2f * strong), 0.6f);
    if (!returns) stage_.glows.push_back({Glow::kRays, {hero_.x, hero_.y - 6, hero_.z}, 60 + 200 * out, 0, gold * (0.55f * strong)});
    stage_.veil.colour = {1.0f, 0.97f, 0.86f};
    stage_.veil.much = returns ? white : softly(out);
    stage_.veil.from = returns ? 1000 : 700 * out * out;
    stage_.veil.to = returns ? 2000 : 60 + 1400 * out;
}

}  // namespace beyond
