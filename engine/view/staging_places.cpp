// Places where he finds rest, gets a wish, plays or is gone: the tent between two floors, the pond into which the wishing stone belongs,
// machines with a game, and warps.
#include <algorithm>
#include <cmath>
#include <iterator>

#include "script/instance.h"
#include "view/burning.h"
#include "view/lighting.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

enum { kCampfire = 70, kTentLight = 72, kQueenLight, kStoneLight, kGifts, kWarpLight = 78, kShockLight, kScreenLight = 99 };  // see Stage::add. There are two gifts
constexpr float kRound = 6.2832f;
constexpr Colour kWhite{1, 1, 1}, kFire{1.00f, 0.55f, 0.22f}, kMoon{0.62f, 0.72f, 0.96f}, kStoneGold{1.00f, 0.82f, 0.36f}, kBasin{0.46f, 0.96f, 0.72f}, kHers{1.00f, 0.80f, 0.86f};
constexpr Colour kOfWarps{1.00f, 0.70f, 0.60f}, kElectric{0.80f, 0.92f, 1.15f};

}  // namespace

// He is asked whether he wants to rest, and evening comes. Then he lies in the tent, and it is night: the fires in the room are out, a cold
// light falls in through the way on, and all that is warm is his small fire and the tent in which he sleeps. This is the picture that is kept
// with the saved game. Whoever goes on at once finds it is morning: behind the page that goes away the torches burn again, the nearest ones
// first, and only his fire is left of the night.
void Staging::rest() {
    Instance* const tent = find(kTent);
    Instance* const fire = tent ? find(kTentFire) : nullptr;
    if (!fire) {
        dusk_ = night_ = camp_ = asleep_ = {};
        return;
    }
    // He lies there from the moment in which he lights his fire until he leaves the page that comes when the game is saved. That page is made after 25
    // steps, and the night has only just fallen then. So the view lingers there, and the page waits for that (NovaPicture.gml).
    constexpr int kNight = 120, kLingers = kNight - 25;  // sixtieths of a second
    Instance* const page = find(kSavedPage);
    if (page && asleep_.part <= 0) linger.ask(kLingers);
    asleep_.go(page != nullptr, kLingers, 70);
    const bool burns = read(fire, "FireLit") > 0.5, sleeps = burns && (tent->alarm[0] > 0 || (page && read(page, "Close") < 0.5));
    dusk_.go(sleeps || read(tent, "DB_Started") > 0.5, 46, 80);
    night_.go(sleeps, 22, 70);
    camp_.go(burns, 22, 22);

    const float night = night_.soft(), late = mix(0.45f * dusk_.soft(), 1, night), time = static_cast<float>(time_ % 100000);
    // Both hang from their upper left corners in the flat picture.
    const Place corner = place_of(*fire), camp{corner.x + 8, corner.y + 7, corner.z}, door{static_cast<float>(tent->x) + 16, static_cast<float>(tent->y) + 31, corner.z};
    if (burns) {
        // It burns as its flames do (Effects::watch_fire).
        stage_.add(kCampfire, {camp.x, camp.y + 3, camp.z}, 10, mix(84, 132, night), Colour{1.95f, 1.02f, 0.42f} * (camp_.soft() * mix(0.32f, 1, night)), 0.26f * night,
                   Stage::kAllShades, Burning::own_at(fire->x, fire->y));
    }
    if (dusk_.part <= 0) return;
    stage_.light = both(stage_.light, mix(kWhite, {0.42f, 0.49f, 0.70f}, late));
    stage_.corners += 0.35f * late;
    Spotlight spot;
    spot.at = {mix(hero_.x, camp.x, night), mix(hero_.y, camp.y - 10, night), camp.z + 6};
    spot.reach = mix(430, 176, late);
    spot.edge = 0.9f;
    spot.outside = mix(kWhite, {0.50f, 0.55f, 0.72f}, late);
    spot.blur = 0.55f * late;
    stage_.show(spot);
    stage_.fires = mix(430, 22, late);  // only his own
    stage_.near = std::max(stage_.near, 1 + 0.06f * dusk_.soft() + 0.22f * night + 0.05f * asleep_.soft());
    dissolve(0.6f * night, kFire * 0.6f);

    let_in(camp, kMoon * (1.5f * late), 118);
    if (night <= 0) return;
    // A lamp burns inside, and the cloth lets it through.
    stage_.add(kTentLight, {door.x, door.y - 4, door.z}, 9, 40, kFire * (1.2f * night), 0.10f);
    Glow lamp{Glow::kSpark, door, 25, 1, kFire * (0.46f * night * (lighting_.burning().steady() ? 1 : Burning::course(Burning::kBehindGlass, 1, time).light))};
    lamp.over = 12;
    lamp.on = tent->id;
    stage_.glows.push_back(lamp);
}

// The stone sinks, and the water begins to shine like it. Everything else goes dark, light goes up from the water, and in it she appears.
// What she leaves behind shines the same way.
void Staging::wish() {
    Instance* const queen = find(kQueen);
    if (queen && wishes_.part <= 0) pond_ = place_of(*queen);
    Instance* const gifts[] = {world_.find(static_cast<int>(read(queen, "ItemInst1", kNoone))), world_.find(static_cast<int>(read(queen, "ItemInst2", kNoone)))};
    if (gifts[0] && gifts[1]) {
        const Place left = place_of(*gifts[0]), right = place_of(*gifts[1]);
        gifts_ = {(left.x + right.x) / 2, (left.y + right.y) / 2, left.z};
    }
    gives_.go(gifts[0] && gifts[1] && read(queen, "MoveCamera3") < 0.5, 40, 80);
    wishes_.go(queen, 70, 90);
    if (wishes_.part <= 0) return;
    const float there = wishes_.soft(), shows = queen ? softly(std::clamp(static_cast<float>(queen->image_alpha), 0.0f, 1.0f)) : 0;
    const float time = static_cast<float>(time_ % 100000), breath = 1 + 0.06f * std::sin(time * 0.045f);

    stage_.step_back(0.45f * there);
    stage_.light = both(stage_.light, mix(kWhite, {0.80f, 0.81f, 0.86f}, there));
    stage_.lamps *= 1 - 0.35f * there;
    // The light goes from her to what she has left.
    const float gives = gives_.soft();
    Spotlight spot;
    spot.at = {mix(pond_.x, gifts_.x, gives), mix(pond_.y - 4 - 14 * shows, gifts_.y - 6, gives), mix(pond_.z, gifts_.z, gives) + 8};
    spot.reach = mix(430, 172, there);
    spot.high = 1;  // he stands at the edge of her water
    spot.edge = 0.85f;
    spot.outside = mix(kWhite, {0.66f, 0.65f, 0.69f}, there);
    spot.blur = 0.6f * there;
    stage_.show(spot);
    dissolve(0.9f * there, mix(kStoneGold, kHers, shows) * 0.7f);

    const Colour light = mix(kStoneGold, kHers, shows);
    stage_.add(kStoneLight, {pond_.x, pond_.y + 2, pond_.z}, 5, 100, mix(kBasin, kWhite, 0.35f) * (1.1f * there * breath * (1 - 0.5f * shows)), 0.10f, Stage::kShadesOfThings);
    stage_.glows.push_back({Glow::kPool, {pond_.x, pond_.y, pond_.z}, mix(12, 62, there), 1, kBasin * (0.20f * there * breath)});
    shine_behind(shows > 0 ? queen : nullptr, {Glow::kRise, {pond_.x, pond_.y + 5, pond_.z}, mix(16, 40, there), mix(30, 96, there), light * (0.24f * there * breath)});
    if (queen && shows > 0) {
        stage_.add(kQueenLight, {pond_.x, pond_.y + 8, pond_.z}, 40, 124, mix(kHers, kWhite, 0.5f) * (1.2f * shows), 0.05f, Stage::kAllShades);
        shine_behind(queen, {Glow::kRise, {pond_.x, pond_.y + 6, pond_.z}, 58, 128, mix(kHers, kWhite, 0.4f) * (0.20f * shows)});
        Glow rays{Glow::kRays, pond_, 92, 1, kHers * (0.34f * shows)};
        rays.over = 14;
        rays.on = queen->id;
        rays.behind = true;
        stage_.glows.push_back(rays);
    }
    if (queen && time_ % (shows > 0 ? 3 : 5) == 0) {
        const float turn = sparks_.between(0, kRound), far = sparks_.between(8, 48);
        Particle mote;
        mote.shape = Particle::kSoftLight;
        mote.light = Particle::kShines;
        mote.x = pond_.x + std::cos(turn) * far;
        mote.y = pond_.y + std::sin(turn) * far * 0.4f;
        mote.z = pond_.z + 1;
        mote.across = (pond_.x - mote.x) * 0.004f;
        mote.up = sparks_.between(0.25f, 0.75f);
        mote.sways = 0.13f;
        mote.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        mote.life = static_cast<int>(sparks_.between(70, 130));
        mote.size = sparks_.between(0.9f, 2.0f);
        mote.opens = 12;
        mote.blinks = 0.5f;
        mote.colour = mix(kStoneGold, kWhite, sparks_.chance() * 0.5f);
        mote.last = light;
        sparks_.add(mote);
    }
    int number = 0;
    for (Instance* const gift : gifts) {
        number++;
        if (!gift) continue;
        const Place at = place_of(*gift);
        stage_.add(kGifts + number, {at.x, at.y + 5, at.z}, 26, 84, mix(kStoneGold, kWhite, 0.4f) * (1.7f * there), 0.04f, Stage::kShadesOfThings);
        shine_behind(gift, {Glow::kRise, {at.x, at.y + 4, at.z}, 20, 58, kStoneGold * (0.52f * there)});
        if (time_ % 6 == 0) add_mote(sparks_.around(at.x, 12), sparks_.around(at.y, 6), at.z + sparks_.between(2, 40), kStoneGold);
    }
}

// The game's picture of a warp and of a shock: the room falls into squares that grow, and he alone stays whole.
void Staging::vanish() {
    // How wide they are in pixels of the game, by its number of their size. Here they grow evenly from one to the next.
    constexpr float kSizes[] = {1.6f, 1.9f, 2.4f, 3.3f, 4.8f, 6.6f, 7.2f, 8.0f, 10.3f};
    constexpr int kLast = static_cast<int>(std::size(kSizes)) - 1, kIsWarp = 0, kIsShock = 1;
    if (global("MosaicDo") < 0.5) return;
    Instance* const screen = find(kScreen);
    const float number = std::max(static_cast<float>(read(screen, "Mosaic_SizeIndex")), 0.0f), part = std::min(number / kLast, 1.0f);
    const int kind = static_cast<int>(read(screen, "Mosaic_Type")), size = std::min(static_cast<int>(number), kLast - 1);
    stage_.squares.much = softly(part_of(number, 0, 1));
    stage_.squares.wide = mix(kSizes[size], kSizes[size + 1], std::min(number - static_cast<float>(size), 1.0f));
    stage_.edges.much *= 1 - stage_.squares.much;  // no mist is in them
    if (kind == kIsShock) shock(part);
    if (kind != kIsWarp) return;

    // In the flat picture one room is there at once instead of the other. Here the squares go out just before that, from the edges on, until there is
    // nothing but him in a column of light, and in the other place they light up again around him. The largest ones stay for a while when he leaves.
    const bool leaves = read(screen, "Mosaic_SizeDir", 1) > 0;
    const float there = softly(part_of(part, 0, 0.5f)), time = static_cast<float>(time_ % 100000);
    stage_.squares.gone = leaves ? part_of(number, 7.2f, 8.8f) : part_of(number, 6.2f, 7.8f);
    const float dark = softly(part_of(stage_.squares.gone, 0.5f, 1));
    stage_.light = stage_.light * (1 - dark);
    stage_.lamps *= 1 - dark;
    stage_.near = std::max(stage_.near, 1 + 0.12f * there);
    stage_.spot.at = {hero_.x, hero_.y - 4, hero_.z + 6};
    if (Instance* const link = find(kLink)) {
        stage_.found = link->id;
        stage_.brought_out = there;
    }

    stage_.add(kWarpLight, {hero_.x, hero_.y + 3, hero_.z}, 12, 84, kOfWarps * (0.7f * there * (1 - dark)), 0.12f, Stage::kAllShades);
    shine_behind(find(kLink), {Glow::kRise, {hero_.x, hero_.y + 3, hero_.z}, 15, 40 + 70 * there, kOfWarps * (0.40f * there)});
    // Rings run together under him, and drops of light go around him, up and away.
    constexpr int kRings = 3;
    for (int i = 0; i < kRings; i++) {
        const float at = std::fmod(time * 0.022f + static_cast<float>(i) / kRings, 1.0f), runs = leaves ? 1 - at : at;
        stage_.glows.push_back({Glow::kRing, {hero_.x, hero_.y + 1, hero_.z}, 9 + 50 * runs, 0.78f, kOfWarps * (0.20f * there * (1 - dark) * 4 * at * (1 - at))});
    }
    for (int i = 0; i < 2; i++) {
        const float turn = time * 0.21f + kRound * 0.5f * static_cast<float>(i);
        Particle mote;
        mote.shape = Particle::kSoftLight;
        mote.light = Particle::kShines;
        mote.depth.level = kLevelHighest;
        mote.x = hero_.x + std::cos(turn) * 12;
        mote.y = hero_.y + 1 + std::sin(turn) * 6;
        mote.z = hero_.z + 1;
        mote.across = -std::sin(turn) * 0.16f;
        mote.down = std::cos(turn) * 0.08f;
        mote.up = 0.95f;
        mote.life = 46;
        mote.size = 1.6f;
        mote.opens = 5;
        mote.fades = 0.6f;
        mote.strength = 0.85f * there;
        mote.colour = mix(kOfWarps, kWhite, 0.5f);
        mote.last = kOfWarps;
        sparks_.add(mote, 0.7f);
    }
}

// He has touched somebody who is under current: the same squares, and he is the light in them.
void Staging::shock(float part) {
    const float there = softly(part_of(part, 0, 0.4f)), time = static_cast<float>(time_ % 100000);
    stage_.light = both(stage_.light, mix(kWhite, {0.86f, 0.87f, 0.92f}, there));
    stage_.lamps *= 1 - 0.3f * there;
    Spotlight spot;
    spot.at = {hero_.x, hero_.y - 5, hero_.z + 7};
    spot.reach = mix(420, 200, there);
    spot.edge = 0.85f;
    spot.outside = mix(kWhite, {0.86f, 0.86f, 0.89f}, there);
    spot.blur = 0.2f * there;
    stage_.show(spot);
    const float strong = there * (0.86f + 0.14f * std::sin(time * 0.9f));
    stage_.add(kShockLight, {hero_.x, hero_.y + 4, hero_.z}, 15, 84, kElectric * (1.1f * strong), 0.08f, Stage::kAllShades);
}

// He stands at a machine with a game, whose screen hangs large over the room (NovaArcade.gml). What is seen around it has gone soft and lies
// in the light of that screen.
void Staging::play() {
    struct Machine {
        Actor kind;
        Colour light;
    };
    constexpr Machine kMachines[] = {
        {kPitfall, {0.50f, 0.92f, 0.42f}}, {kZerberk, {0.42f, 0.54f, 1.10f}}, {kTurtles, {0.44f, 0.72f, 1.10f}},
        {kPoker, {0.46f, 0.66f, 1.10f}}, {kSlots, {1.10f, 0.70f, 0.42f}},
    };
    const bool plays = global("ArcadeVP_Show") > 0.5;
    if (plays) {
        for (const Machine& machine : kMachines) {
            if (objects_[machine.kind] < 0) continue;
            world_.lists.each(objects_[machine.kind], [&](Instance& one) {
                if (read(&one, "State") > 0.5) screen_ = {place_of(one), machine.light};
            });
        }
    }
    plays_.go(plays, 16, 20);
    if (plays_.part <= 0) return;
    const float there = plays_.soft();
    stage_.light = both(stage_.light, mix(kWhite, screen_.light * 0.6f, there));
    stage_.lamps *= 1 - 0.5f * there;
    Spotlight spot;
    spot.at = {hero_.x, hero_.y - 8, hero_.z + 8};
    spot.reach = mix(440, 210, there);
    spot.edge = 1;
    // The scripts make the game's picture darker below the machine. Where one sees more than that picture they leave it to this light (NovaArcade_DrawScreen).
    if (shows_around) spot.inside = 1 - 0.22f * there;
    spot.outside = mix(kWhite, {0.42f, 0.42f, 0.48f}, there) * spot.inside;
    spot.blur = 0.9f * there;
    stage_.show(spot);
    stage_.near = std::max(stage_.near, 1 + 0.12f * there);
    stage_.add(kScreenLight, {screen_.at.x, screen_.at.y + 4, screen_.at.z}, 24, 128, screen_.light * (1.7f * there), 0.2f);
}

// Behind the stage of the arcade stands a small box (arcade_furniture.cpp) that lets out a breath of haze now and then. It creeps over the carpet around the stage, and before the next one comes nothing of it is
// left. Whoever wants a calm picture (Options > Display > Smooth motion: Off) has none of it, and the lighter qualities do without.
void Staging::let_haze_out() {
    if (!lets_haze || !moves_smoothly()) return;
    constexpr int kEvery = 960, kGrows = 50, kStays = 230, kSinks = 120;
    const float age = static_cast<float>(time_ % kEvery);
    const float much = softly(part_of(age, 0, kGrows)) * (1 - softly(part_of(age, kStays, kStays + kSinks)));
    if (much <= 0) return;
    rooms_.each([&](const RoomModel& room) {
        if (!rooms_.level().is_arcade(room.index)) return;
        Pour haze;
        haze.x = static_cast<float>(room.left) + 274, haze.y = static_cast<float>(room.top) + 321;
        haze.across = -0.16f, haze.down = -0.40f;
        haze.wide = 4, haze.high = 4.6f;
        haze.much = 0.55f * much;
        haze.light = Colour{0.42f, 0.24f, 0.60f} * much;
        haze.reach = 70;
        stage_.pours.push_back(haze);
    });
}

}  // namespace beyond
