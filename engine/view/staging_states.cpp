// What becomes of the hero, and how the picture shows it.
#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

// The room stays, goes dark and soft and loses its colours. The last light is on him: he turns in it while everything else is red and one
// fire after the other goes out, and when he lies there, it gets cold. If a pendant brings him back, light comes out of him and spreads
// until nothing else is to be seen, and behind it the room has its colours again.
void Staging::die() {
    Instance* const death = find(kDeath);
    const auto is = [&](std::string_view name) { return read(death, name) > 0.5; };
    const bool returns = is("FadeToGame"), rises = is("FadeToWhite"), is_new = hurt_.part <= 0;
    hurt_.go(death && !returns, 40, 1);
    lives_.go(find(kRevival) || rises || returns || (death && lives_.part > 0), 90, 1);
    if (!death) {
        dying_ = {};
        goes_dark_ = lives_ = {};
        return;
    }
    const bool falls = is("StartFade"), turns = is("ShowRed"), is_early = death->alarm[0] >= 0;
    const bool lies = is("FadeToGameOver") || death->alarm[2] >= 0 || !(falls || turns || is_early);
    const float white = static_cast<float>(read(death, "FadeToWhite_Alpha")), out = rises ? white : 0;

    // Nobody has seen it happen if this view was switched on later. Then it is dark at once.
    const bool is_late = is_new && !is_early && !returns;
    if (is_late) hurt_.part = 1;
    constexpr float kFurthest = 300;
    const float burnt = goes_dark_.part;
    if (lies && burnt <= 0) goes_dark_.part = 1;
    goes_dark_.go(turns || lies, 96, 1);
    if (burnt > 0 && !returns) put_out(kFurthest * (1 - burnt), kFurthest * (1 - goes_dark_.part));
    if (!returns) stage_.fires = kFurthest * (1 - goes_dark_.part) + 1300 * out * out;

    constexpr double kHangs = 16;  // so high over the place where it comes out of him
    const float hangs = static_cast<float>(std::clamp(read(death, "PendantAni_YEnd") + kHangs - read(death, "PendantAni_Y"), 0.0, kHangs));
    Spotlight wanted;
    wanted.edge = 0.9f;
    wanted.warm = 0.5f;
    if (turns) {
        wanted.reach = lies ? 62 : 78;
        wanted.outside = lies ? Colour{0.30f, 0.22f, 0.32f} : Colour{0.54f, 0.13f, 0.14f};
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
        // What the player decides is written over this picture. A pendant that brings him back hangs over him.
        wanted.reach = 50 + 16 * lives_.soft() + 2 * hangs;
        wanted.outside = {0.26f, 0.38f, 0.50f};
        wanted.blur = 1;
        wanted.grey = 0.65f;
    }
    dying_ = mix(dying_, wanted, is_late ? 1 : 0.07f);
    if (returns) dying_ = {};
    dying_.at = {hero_.x, hero_.y - 4, hero_.z + 6 + hangs};
    Spotlight shown = dying_;
    shown.reach += 480 * out * out;
    stage_.show(shown);
    const float back = hurt_.soft() * (1 - softly(out));
    stage_.step_back(0.8f * back);
    stage_.near = 1 + 0.10f * back;
    const float last = back * (lies ? 0.75f : 1);
    stage_.add(10, {hero_.x, hero_.y + 6, hero_.z}, 62, 118, Colour{1.45f, 1.22f, 0.90f} * last, 0, Stage::kAllShades);
    if (Instance* const pendant = is("PendantAni") ? death : nullptr) {
        const Place at{hero_.x + 4, hero_.y, hero_.z + hero_.y - static_cast<float>(read(pendant, "PendantAni_Y")) + 6};
        stage_.add(12, at, 0, 46, Colour{0.75f, 0.95f, 0.70f}, 0.08f);
    }
    if (is("PendantAni") || lives_.part > 0) {
        // Both are one picture, and what brings him back has to be known at once.
        stage_.found = death->id;
        stage_.brought_out = 1;
    }
    if (lives_.part <= 0) return;

    const Colour gold{1.0f, 0.86f, 0.52f};
    const float strong = lives_.soft() * (returns ? white : 1);
    stage_.add(11, {hero_.x, hero_.y + 4, hero_.z}, 16, 84 + 120 * out, gold * (1.6f * strong), 0.10f);
    if (!returns) {
        Glow rays{Glow::kRays, {hero_.x, hero_.y - 6, hero_.z}, 60 + 200 * out, 0, gold * (0.55f * strong)};
        rays.on = death->id;
        rays.behind = true;
        stage_.glows.push_back(rays);
    }
    stage_.veil.colour = {1.0f, 0.97f, 0.86f};
    stage_.veil.much = returns ? white : softly(out);
    stage_.veil.from = returns ? 1000 : 700 * out * out;
    stage_.veil.to = returns ? 2000 : 60 + 1400 * out;
}

// Smoke goes up from every torch between these two distances.
void Staging::put_out(float last, float now) {
    if (now >= last || objects_[kTorch] < 0) return;
    world_.lists.each(objects_[kTorch], [&](Instance& torch) {
        const Place at = place_of(torch);
        const float x = at.x + 8, y = at.y + 8, far = std::hypot(x - hero_.x, y - hero_.y);
        if (read(&torch, "Lit") < 0.5 || far >= last || far < now) return;
        constexpr int kPuffs = 9;
        for (int i = 0; i < kPuffs; i++) {
            Particle puff;
            puff.shape = Particle::kPuff;
            puff.seed = static_cast<uint8_t>(sparks_.chance() * 63);
            puff.depth.low = at.z < -10;
            puff.depth.row = 8;
            puff.x = sparks_.around(x, 1.5f);
            puff.y = y;
            puff.z = at.z + 15;
            puff.up = sparks_.between(0.26f, 0.40f);
            puff.drag = 0.006f;
            puff.sways = 0.13f;
            puff.age = -5 * i;
            puff.life = static_cast<int>(sparks_.between(70, 110));
            puff.size = sparks_.between(1.1f, 1.8f);
            puff.grows = 0.034f;
            puff.opens = 8;
            puff.fades = 0.9f;
            puff.strength = 0.40f * (1 - 0.07f * static_cast<float>(i));
            puff.colour = puff.last = {0.62f, 0.60f, 0.64f};
            sparks_.add(puff, 0.8f);
        }
    });
}

// A fairy waits over her water. While she talks to him, everything sinks into the light of that water, and drops of light go up from it.
// Then her own light wanders over to him and warms him, until she is gone.
void Staging::heal() {
    constexpr Colour kWater{0.70f, 0.82f, 1.00f}, kHers{1.0f, 0.80f, 0.74f};
    Instance* const fairy = find(kFairy);
    const bool talks = read(fairy, "DB_Started") > 0.5, gives = read(fairy, "AddStart") > 0.5, ends = read(fairy, "WaitForSoundEnd") > 0.5;
    if (heals_.part <= 0 && !talks && !gives) return;
    heals_.go((talks || gives) && !ends, 54, 120);
    warms_.go(read(fairy, "Add") > 0.5 && !ends, 70, 130);
    const float there = heals_.soft(), warm = warms_.soft(), time = static_cast<float>(time_ % 100000);
    if (fairy) {
        const Place at = place_of(*fairy);
        healer_ = {at.x, at.y + 16, at.z};
    }

    stage_.step_back(0.50f * there);
    stage_.light = both(stage_.light, mix(Colour{1, 1, 1}, {0.86f, 0.88f, 0.94f}, there));
    Spotlight spot;
    spot.at = {(hero_.x + healer_.x) / 2, (hero_.y + healer_.y) / 2, hero_.z + 6};
    spot.reach = mix(430, 164, there);
    spot.high = 0.86f;
    spot.edge = 0.80f;
    spot.outside = mix(Colour{1, 1, 1}, {0.60f, 0.61f, 0.66f}, there);
    spot.blur = 0.75f * there;
    stage_.show(spot);
    stage_.near = std::max(stage_.near, 1 + 0.09f * there);
    dissolve(there, kWater * 0.8f);

    if (fairy && !ends) {
        stage_.add(16, {healer_.x, healer_.y, healer_.z}, 26, 96, kHers * (0.45f * there), 0.02f);
        shine_behind(fairy, {Glow::kRise, {healer_.x, healer_.y + 12, healer_.z}, 44, 96, kWater * (0.14f * there)});
        stage_.glows.push_back({Glow::kPool, {healer_.x, healer_.y + 10, healer_.z}, 58, 1, kWater * (0.04f * there)});
        if (time_ % 4 == 0) {
            Particle drop;
            drop.shape = Particle::kSoftLight;
            drop.light = Particle::kShines;
            drop.x = sparks_.around(healer_.x, 46);
            drop.y = sparks_.around(healer_.y + 10, 13);
            drop.z = healer_.z;
            drop.up = sparks_.between(0.16f, 0.46f);
            drop.sways = 0.14f;
            drop.seed = static_cast<uint8_t>(sparks_.chance() * 63);
            drop.life = static_cast<int>(sparks_.between(70, 130));
            drop.size = sparks_.between(0.8f, 1.9f);
            drop.opens = 14;
            drop.blinks = 0.4f;
            drop.strength = 0.9f * there;
            drop.colour = drop.last = mix(kWater, {1, 1, 1}, sparks_.chance() * 0.6f);
            sparks_.add(drop);
        }
    }
    // What wanders over to him is a place in the flat picture, as high over the floor as she is.
    if (gives && !ends) {
        const float x = static_cast<float>(read(fairy, "SparkleX")), y = static_cast<float>(read(fairy, "SparkleY"));
        const float whole = std::max(hero_.y - healer_.y, 1.0f), over = 12 + 10 * std::clamp((hero_.y - 12 - y) / whole, 0.0f, 1.0f);
        const Place at{x, y + over, hero_.z};
        stage_.add(17, at, over, 62, kHers * 1.3f, 0.08f);
        Glow light{Glow::kSpark, at, 26 + 3 * std::sin(time * 0.09f), 1, mix(kHers, {1, 1, 1}, 0.3f) * (0.42f * there)};
        light.over = over;
        stage_.glows.push_back(light);
    }
    if (warm <= 0) return;
    stage_.add(18, {hero_.x, hero_.y + 6, hero_.z}, 34, 76, Colour{1.0f, 0.84f, 0.74f} * (1.0f * warm), 0.06f, Stage::kAllShades);
    shine_behind(find(kLink), {Glow::kRise, {hero_.x, hero_.y + 2, hero_.z}, 26, 44, Colour{1.0f, 0.70f, 0.60f} * (0.24f * warm)});
    if (ends || time_ % 3 != 0) return;
    const float turn = sparks_.between(0, 6.2832f);
    Particle mote;
    mote.shape = Particle::kSoftLight;
    mote.light = Particle::kShines;
    mote.x = hero_.x + std::cos(turn) * 13;
    mote.y = hero_.y - 2 + std::sin(turn) * 7;
    mote.z = hero_.z + 1;
    mote.up = sparks_.between(0.3f, 0.7f);
    mote.sways = 0.10f;
    mote.seed = static_cast<uint8_t>(sparks_.chance() * 63);
    mote.life = static_cast<int>(sparks_.between(36, 70));
    mote.size = sparks_.between(0.8f, 1.7f);
    mote.opens = 6;
    mote.blinks = 0.4f;
    mote.strength = warm;
    mote.colour = {1.0f, 0.84f, 0.74f};
    mote.last = {1.0f, 0.50f, 0.50f};
    sparks_.add(mote);
}

// A chest can hold a curse. It comes out as a small cloud, bursts, and what was in it laughs at him. The room goes dark and cold until he
// has read what it does to him, and only the curse itself has a light of its own colour. When he is rid of it, it leaves him as smoke, and it gets warm around him.
void Staging::curse() {
    constexpr float kBursts = 6, kLaughs = 12;  // the pictures of its drawing
    constexpr Colour kViolet{0.62f, 0.30f, 1.00f}, kPink{1.00f, 0.16f, 0.46f};
    Instance* const curse = find(kCurse);
    const bool is_cursed = global("Cursed") > 0.5;
    if (was_cursed_ && !is_cursed && !curse) freed_ = 0;
    was_cursed_ = is_cursed;
    if (freed_ < kFreed) set_free();
    if (curse && cursed_.part <= 0) laughs_ = {};
    cursed_.go(curse, 30, 80);
    if (cursed_.part <= 0) return;

    const float there = cursed_.soft(), time = static_cast<float>(time_ % 100000);
    stage_.step_back(0.45f * there);
    stage_.light = both(stage_.light, mix(Colour{1, 1, 1}, {0.88f, 0.89f, 0.95f}, there));
    stage_.lamps *= 1 - 0.35f * there;
    Spotlight spot;
    spot.at = {hero_.x, hero_.y - 14, hero_.z + 14};
    spot.reach = mix(420, 180, there);
    spot.edge = 0.76f;
    spot.outside = mix(Colour{1, 1, 1}, {0.58f, 0.58f, 0.64f}, there);
    spot.blur = 0.6f * there;
    stage_.show(spot);
    stage_.near = std::max(stage_.near, 1 + 0.08f * there);
    dissolve(0.8f * there, {0.40f, 0.42f, 0.52f});
    // What is left of its light stays with him.
    stage_.add(13, {hero_.x, hero_.y + 7, hero_.z}, 40, 60, mix(kViolet, {1, 1, 1}, 0.55f) * (0.50f * there * (1 + 0.08f * std::sin(time * 0.05f))));
    if (!curse || !curse->visible) {
        if (curse && !laughs_.is_in_him) sink_in();
        laughs_.is_in_him = curse;
        return;
    }
    const float at = curse->image_index, bursts = softly(part_of(at, kBursts - 1, kBursts + 1)) * (1 - softly(part_of(at, kBursts + 2, kLaughs + 2)));
    laughs_.at = {static_cast<float>(curse->x), static_cast<float>(curse->y) + 14, hero_.z};
    laughs_.over = 14 + 16 * softly(part_of(at, kBursts + 1, kLaughs));
    stage_.found = curse->id;
    stage_.add(14, {laughs_.at.x, laughs_.at.y + 6, laughs_.at.z}, laughs_.over, 70, mix(kViolet, kPink, bursts) * (0.5f + 1.1f * bursts), 0.08f);
    Glow haze{Glow::kSpark, laughs_.at, 40 + 14 * bursts, 1, mix(kViolet * 0.34f, kPink * 0.62f, bursts)};
    haze.over = laughs_.over;
    haze.on = curse->id;
    stage_.glows.push_back(haze);
    if (time_ % 4 == 0) add_wisp(laughs_.at, laughs_.over, 1);
}

// Smoke of a curse, `goes` away from its place or, below 0, into it.
void Staging::add_wisp(const Place& from, float over, float goes) {
    const float turn = sparks_.between(0, 6.2832f), far = sparks_.between(10, 20), aside = std::cos(turn) * far, up = std::sin(turn) * far * 0.8f;
    Particle wisp;
    wisp.shape = Particle::kPuff;
    wisp.light = Particle::kBurns;
    wisp.seed = static_cast<uint8_t>(sparks_.chance() * 63);
    wisp.depth.level = kLevelHighest;
    wisp.life = static_cast<int>(sparks_.between(34, 58));
    const float begins = goes > 0 ? 0.25f : 1, speed = goes * (goes > 0 ? 0.75f : 1) / static_cast<float>(wisp.life);
    // Upright: a row up in the flat picture is a step to the north and up.
    wisp.x = from.x + aside * begins;
    wisp.y = from.y - 0.829f * (over + up * begins);
    wisp.z = from.z + 0.559f * (over + up * begins);
    wisp.across = aside * speed;
    wisp.down = -0.829f * up * speed;
    wisp.up = 0.559f * up * speed;
    wisp.sways = 0.10f;
    wisp.size = sparks_.between(1.3f, 2.8f);
    wisp.grows = goes > 0 ? 0.02f : -0.02f;
    wisp.opens = 10;
    wisp.fades = 0.6f;
    wisp.strength = 0.5f;
    wisp.colour = {0.34f, 0.18f, 0.50f};
    wisp.last = {0.16f, 0.08f, 0.28f};
    sparks_.add(wisp);
}

void Staging::sink_in() {
    for (int i = 0; i < 22; i++) add_wisp(hero_, 9, -1);
}

void Staging::set_free() {
    const float age = static_cast<float>(++freed_), warm = softly(part_of(age, 0, 26)) * (1 - softly(part_of(age, 60, kFreed)));
    if (freed_ < 40 && freed_ % 3 == 0) add_wisp(hero_, 12, 1.6f);
    stage_.add(15, {hero_.x, hero_.y + 5, hero_.z}, 34, 104, Colour{1.0f, 0.86f, 0.60f} * (1.1f * warm), 0.05f);
    shine_behind(find(kLink), {Glow::kRise, {hero_.x, hero_.y + 3, hero_.z}, 26, 62, Colour{0.52f, 0.44f, 0.28f} * warm});
}

// A star keeps him from all harm for a while. The game gives him other colours ten times a second. The light that he throws into the room
// follows them slowly and is always as strong, so that nothing flickers. A little of it stays behind where he runs.
void Staging::shine() {
    constexpr int kStar = 21;
    constexpr float kFades = 90;     // steps before its end the music begins to fade
    constexpr float kDullest = 0.6f, kStrength = 1.9f;
    Instance* const link = find(kLink);
    const bool is_star = state() == kStar;
    const auto channel = [&](const char* name) { return std::max(static_cast<float>(read(link, name, 1)) - kDullest, 0.02f); };
    Colour wanted{channel("LampLightR"), channel("LampLightG"), channel("LampLightB")};
    wanted = wanted * (kStrength / (wanted.red + wanted.green + wanted.blue));
    const float ran = std::hypot(hero_.x - star_.at.x, hero_.y - star_.at.y);
    star_.at = hero_;
    if (is_star && star_.there.part <= 0) {
        star_.colour = wanted;
        add_rings(hero_, false, wanted);
    }
    star_.there.go(is_star, 26, 60);
    if (star_.there.part <= 0) return;
    if (is_star) star_.colour = mix(star_.colour, wanted, 0.07f);
    const float lasts = is_star ? part_of(static_cast<float>(link->alarm[8]), 0, kFades) : 0, there = star_.there.soft() * mix(0.45f, 1, lasts);
    stage_.step_back(0.34f * there);
    stage_.add(95, {hero_.x, hero_.y + 5, hero_.z}, 15, 136, star_.colour * (1.5f * there), 0.09f, Stage::kShadesOfThings);
    stage_.glows.push_back({Glow::kPool, {hero_.x, hero_.y + 2, hero_.z}, 46, 1, star_.colour * (0.26f * there)});
    constexpr float kFurthest = 12;  // in one step: further is another room
    if (!is_star || ran < 0.5f || ran > kFurthest || time_ % 2 != 0) return;
    Particle light;
    light.shape = Particle::kSoftLight;
    light.light = Particle::kShines;
    light.seed = static_cast<uint8_t>(sparks_.chance() * 63);
    light.x = sparks_.around(hero_.x, 5);
    light.y = sparks_.around(hero_.y, 3);
    light.z = hero_.z + sparks_.between(3, 17);
    light.life = static_cast<int>(sparks_.between(20, 38));
    light.size = sparks_.between(1.6f, 3.4f);
    light.grows = -0.03f;
    light.opens = 3;
    light.fades = 0.8f;
    light.strength = 0.62f * there;
    light.colour = star_.colour * 0.8f;
    light.last = star_.colour * 0.5f;
    sparks_.add(light, 0.7f);
}

// The edge breaks away under his feet, and the pieces go down into the dark with him. Where he finds himself again, dust goes up.
void Staging::fall() {
    constexpr int kFalls = 22, kOverTheEdge = 23;
    const int does = state();
    const bool falls = does == kFalls || does == kOverTheEdge;
    if (falls == falls_) return;
    falls_ = falls;
    if (!find(kLink)) return;
    if (!falls) {
        for (int i = 0; i < 6; i++) add_dust_of({hero_.x, hero_.y + 3, hero_.z}, 0.30f);
        return;
    }
    for (int i = 0; i < 16; i++) {
        const bool is_dust = i % 4 == 3;
        Particle piece;
        piece.shape = is_dust ? Particle::kPuff : Particle::kStone;
        piece.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        piece.x = sparks_.around(hero_.x, 7);
        piece.y = sparks_.around(hero_.y + 2, 4);
        piece.z = hero_.z + 1;
        piece.across = sparks_.between(-0.22f, 0.22f);
        piece.down = sparks_.between(-0.12f, 0.12f);
        piece.up = is_dust ? sparks_.between(0.05f, 0.2f) : sparks_.between(-0.2f, 0.55f);
        piece.weight = is_dust ? 0 : 0.085f;
        piece.age = -static_cast<int>(sparks_.between(0, 14));
        piece.life = static_cast<int>(is_dust ? sparks_.between(34, 56) : sparks_.between(24, 34));
        piece.size = is_dust ? sparks_.between(1.4f, 2.6f) : sparks_.between(0.5f, 1.5f);
        piece.grows = is_dust ? 0.03f : -0.012f;
        piece.spin = sparks_.between(-0.2f, 0.2f);
        piece.opens = is_dust ? 4.0f : 0.0f;
        piece.fades = is_dust ? 0.8f : 0.5f;
        piece.strength = is_dust ? 0.24f : 1.0f;
        piece.colour = is_dust ? Colour{0.62f, 0.59f, 0.58f} : Colour{0.40f, 0.38f, 0.40f} * sparks_.between(0.8f, 1.2f);
        piece.last = is_dust ? piece.colour : piece.colour * 0.15f;
        sparks_.add(piece, 0.7f);
    }
}

}  // namespace beyond
