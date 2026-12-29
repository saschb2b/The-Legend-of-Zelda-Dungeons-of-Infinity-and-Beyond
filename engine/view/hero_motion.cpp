#include "view/hero_motion.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/read.h"
#include "world/party.h"

namespace beyond {

namespace {
constexpr double kSteps = 60;  // in a second

// What the game says how far a movement is: its picture, or nothing but the time or the way that he goes
enum class Runs : uint8_t { kByPicture, kByTime, kByWay };
struct Plan {
    const char* sprite;    // the game's drawings, LinkSpr_NAME_WAY,
    bool has_way;
    const char* movement;  // and ours
    Runs runs;
    double quick;          // He is in it after so many steps,
    bool exact;            // and turns to where he looks as quickly.
    const char* shield = nullptr;  // how he holds one meanwhile, if the game shows it in his hand
    bool blade = false;            // His blade is out of its sheath.
};
constexpr Plan kPlans[HeroMoment::kActs] = {
    {"Stand", true, "stand", Runs::kByTime, 9, false, "guard"},
    {"Walk", true, "walk", Runs::kByWay, 6, false, "guard"},
    {"Sword", true, "blow", Runs::kByPicture, 2, true, "guard_side", true},
    {"SwordSpin", true, "spin", Runs::kByPicture, 2, true, nullptr, true},
    {"SwordPoke", true, "poke", Runs::kByPicture, 3, true, "guard_side", true},
    {"Stand_SwordCharge", true, "held", Runs::kByTime, 5, true, "guard_side", true},
    {"Walk_SwordCharge", true, "held_walk", Runs::kByWay, 5, true, "guard_side", true},
    {"Push", true, "push", Runs::kByPicture, 6, true},
    {"Carrying", true, "carry_walk", Runs::kByWay, 6, false},
    {"PickUp", true, "lift", Runs::kByPicture, 3, true},
    {"Throwing", true, "throw", Runs::kByPicture, 2, true},
    {"Boomerang", true, "fling", Runs::kByPicture, 3, true, "guard_side"},
    {"Bow", true, "bow", Runs::kByPicture, 3, true},
    {"Hookshot", true, "hook", Runs::kByTime, 3, true, "guard_side"},
    {"Rod", true, "rod", Runs::kByPicture, 3, true, "guard_side"},
    {"Powder", true, "powder", Runs::kByPicture, 3, true},
    {"Hurt", true, "hurt", Runs::kByTime, 2, false},
    {"Dead", false, "dead", Runs::kByPicture, 3, false},
    {"Falling", false, "fall", Runs::kByPicture, 3, false},
    {"Shock", false, "shock", Runs::kByPicture, 2, false},
    {"Star", false, "star", Runs::kByPicture, 3, false},
    {"HoldingItem", false, "find", Runs::kByTime, 5, true},
    {"HoldingItem2", false, "find_both", Runs::kByTime, 5, true},
    {"Descending_Top1", false, "down_1", Runs::kByPicture, 5, true},
    {"Descending_Top2", false, "down_2", Runs::kByPicture, 5, true},
    {"Descending_Bottom1", false, "down_3", Runs::kByPicture, 5, true},
    {"Descending_Bottom2", false, "down_4", Runs::kByPicture, 5, true},
};
// Who sets something in motion does it from the middle of the body, and the rest comes after it, joint by joint (.claude/skills/characters/references/skeleton.md): so much longer each takes, and so many degrees it may swing on.
constexpr struct {
    const char* bones;
    float late, swings;
} kTrails[] = {{"chest", 0.1F, 0}, {"head", 0.4F, 5}, {"collar_", 0.3F, 5}, {"cap_", 0.8F, 13}, {"arm_", 0.8F, 8}, {"fore_", 1.3F, 20}, {"hand_", 1.8F, 22}, {"finger_", 2.4F, 12}, {"tip_", 3.0F, 14}, {"thumb_", 2.0F, 8}, {"plait1", 1.2F, 10}, {"plait2", 1.6F, 12},
               {"plait3", 2.0F, 14}, {"plait4", 2.4F, 14}, {"plait5", 2.8F, 14}, {"coat_", 1.2F, 12}, {"hem_", 2.0F, 14}, {"wick", 2.2F, 25}};
constexpr double kDegree = 3.14159265358979323846 / 180;
// And what stays behind when he turns round: a bone, the one at its end, and how much of it (1: as if nothing but its joint carried it along). His other hand is at the grip of his blade.
constexpr struct {
    const char *bone, *end;
    float much;
    bool is_arm, is_light;
} kHangs[] = {{"cap_l", "hand_l", 1.6F, true, false}, {"plait1", "plait5", 0.8F, false, false}, {"plait2", "plait5", 0.7F, false, false}, {"plait3", "plait5", 0.5F, false, true}, {"plait4", "plait5", 0.25F, false, true},
              {"coat_l", "hem_l", 0.7F, false, false}, {"coat_r", "hem_r", 0.7F, false, false}, {"hem_l", "hem_l", 0.6F, false, true}, {"hem_r", "hem_r", 0.6F, false, true}, {"wick", "flame", 0.4F, false, true}};
constexpr int kLoaded = 1;  // the picture of standing in which he carries something
constexpr int kSoonest = 270, kLatest = 520;  // so many steps from one habit to the next
constexpr double kSettles = 40;  // steps for the rest of a fall, when the game has its last picture of it

// A turn as its axis times its angle, the short way round
void axis_of(const Quaternion& turn, float (&axis)[3]) {
    const float side = turn.w < 0 ? -1.0F : 1.0F, sine = std::hypot(turn.x, turn.y, turn.z);
    const float much = side * (sine > 1e-6F ? 2 * std::atan2(sine, side * turn.w) / sine : 2);
    axis[0] = turn.x * much, axis[1] = turn.y * much, axis[2] = turn.z * much;
}

Quaternion turn_of(const float (&axis)[3]) {
    const float angle = std::hypot(axis[0], axis[1], axis[2]), much = angle > 1e-6F ? std::sin(angle / 2) / angle : 0.5F;
    return {axis[0] * much, axis[1] * much, axis[2] * much, std::cos(angle / 2)};
}

double nearest(double angle) { return angle - 360 * std::round(angle / 360); }

double angle_of(HeroMoment::Way way) { return way == HeroMoment::kUp ? 180 : way == HeroMoment::kRight ? 90 : way == HeroMoment::kLeft ? -90 : 0; }

bool is_loaded(const HeroMoment& moment) { return moment.act == HeroMoment::kStand && static_cast<int>(moment.picture) == kLoaded; }

// The game mirrors him to the right, so what his right does elsewhere his left does there, and it holds things elsewhere for each way.
const HeroBody::Movement* find_for(const HeroBody& body, const std::string& name, HeroMoment::Way way) {
    constexpr const char* kWays[] = {"_up", "_down", "_left", "_right"};
    const auto* const own = body.movement(name + kWays[way - HeroMoment::kUp]);
    return own ? own : body.movement(name);
}

const HeroBody::Movement* movement_of(const HeroBody& body, const HeroMoment& moment, bool is_wary) {
    const bool stands = moment.act == HeroMoment::kStand && !moment.sits;
    // Of his last blow the game shows nothing but that it hurts, and then he stands and turns.
    const char* const other = is_loaded(moment) ? "carry" : moment.dies ? (moment.act == HeroMoment::kHurt ? "doomed" : stands ? "swoon" : nullptr) : !stands ? nullptr : is_wary ? "wary" : moment.is_weak ? "weary" : nullptr;
    if (const auto* const found = other ? body.movement(other) : nullptr) return found;
    const auto* const found = find_for(body, kPlans[moment.act].movement, moment.way);
    return found ? found : body.movement("stand");
}
}  // namespace

double HeroMoment::ahead() const { return turned < kAsWay ? turned : angle_of(way); }

HeroSprites::HeroSprites(Names& names) : inventory_(names.number("Inventory")), items_(names.number("ItemData")), index_(names.number("Index")), amount_(names.number("Amount")) {
    constexpr std::pair<const char*, HeroMoment::Way> kWays[] = {{"_Up", HeroMoment::kUp}, {"_Down", HeroMoment::kDown}, {"_Left", HeroMoment::kLeft}, {"_Right", HeroMoment::kRight}};
    for (int act = 0; act < HeroMoment::kActs; act++) {
        const std::string name = std::string("LinkSpr_") + kPlans[act].sprite;
        const auto what = static_cast<HeroMoment::Act>(act);
        if (!kPlans[act].has_way) all_.push_back({names.number(name), what, HeroMoment::kDown, false, -1});
        else for (const auto& way : kWays) all_.push_back({names.number(name + way.first), what, way.second, true, -1});
    }
}

const HeroSprites::One* HeroSprites::one_of(int sprite) const {
    const auto found = std::find_if(all_.begin(), all_.end(), [&](const One& one) { return one.sprite == sprite; });
    return found == all_.end() ? nullptr : &*found;
}

bool HeroSprites::find(Struct& globals, int sprite, HeroMoment& moment) {
    if (sprite < 0) return false;
    const One* one = one_of(sprite);
    if (!one || read_whole(globals.find(one->name), -1) != sprite) {  // The game has made others.
        for (One& other : all_) other.sprite = read_whole(globals.find(other.name), -1);
        one = one_of(sprite);
    }
    if (!one) return false;
    moment.act = one->act;
    if (one->has_way) moment.way = one->way;
    constexpr int kHeart = 17;       // ItemClass in __Items.gml
    constexpr double kWarned = 2;    // HealthCheckSound
    moment.is_weak = read_number(read_member(read_item(read_member(globals.find(inventory_), items_), kHeart), amount_), kWarned) < kWarned;
    return true;
}

HeroGear HeroSprites::gear(Struct& globals, const Party& party) const {
    enum { kGloves = 16, kLamp = 24, kShield = 41, kSword = 44, kTunic = 46 };  // ItemClass in __Items.gml
    const Value* const items = read_member(globals.find(inventory_), items_);
    const auto level = [&](int kind, int otherwise) { return read_whole(read_member(read_item(items, kind), index_), otherwise); };
    return {level(kSword, 0), level(kShield, -1), level(kTunic, 0), level(kGloves, -1), level(kLamp, 0), false, party.on() ? party.now() + 1 : 0};
}

InDoorway InDoorway::of(const HeroMoment& moment, bool from_behind) {
    struct Step {
        int8_t across, down;
        int16_t turned;
    };
    static constexpr Step kDownAbove[] = {{0, 0, 180}, {0, -1, 180}, {0, -1, 180}, {0, -2, 180}, {0, -2, 180}, {0, -3, 200}, {-2, -4, 225}, {-2, -5, 240}, {-3, -5, 250}, {-4, -4, 260}, {-4, -5, 265},
                                          {-5, -5, 270}, {-6, -5, 270}, {-6, -4, 270}, {-7, -4, 270}, {-8, -3, 270}, {-9, -4, 270}, {-9, -3, 270}, {-10, -3, 270}, {-12, -2, 270}};
    static constexpr Step kUpAbove[] = {{7, -12, -60}, {8, -10, -60}, {5, -10, -55}, {4, -10, -50}, {3, -8, -45}, {2, -7, -35}, {1, -6, -25}, {0, -3, -10}, {0, -2, 0}};
    static constexpr Step kDownBelow[] = {{0, 0, 0}, {0, 1, 0}, {0, 2, 0}, {0, 4, 0}, {0, 5, 0}, {0, 6, 15}, {0, 7, 30}, {1, 9, 45}, {1, 10, 55}, {2, 12, 65}, {3, 13, 75}, {4, 15, 80}, {6, 15, 85},
                                          {6, 17, 90}, {7, 18, 90}, {8, 19, 90}, {9, 19, 90}, {10, 20, 90}, {11, 21, 90}, {13, 21, 90}};
    static constexpr Step kUpBelow[] = {{-12, 5, 120}, {-11, 5, 120}, {-10, 4, 125}, {-8, 4, 130}, {-8, 4, 135}, {-5, 3, 145}, {-3, 3, 155}, {-1, 4, 165}, {0, 1, 175}, {0, 0, 180}};
    static constexpr struct {
        const Step* steps;
        int count, first;  // of the game's drawings, the one in which he is seen first
        Area window;
        bool goes;         // down, or else he comes up
        double way;
    } kStairs[] = {{kDownAbove, 20, 0, {-8, -15, 16, 16}, true, 180}, {kUpAbove, 9, 2, {-8, -15, 16, 16}, false, 0}, {kDownBelow, 20, 0, {-8, -19, 16, 32}, true, 0}, {kUpBelow, 10, 2, {-8, -20, 16, 21}, false, 180}};
    const auto& stair = kStairs[moment.act - HeroMoment::kDescendingTop1];
    if (from_behind) {
        constexpr double kDeep = 18;  // NovaThird_Sinks
        const double part = std::clamp(static_cast<double>(moment.picture) / std::max(moment.pictures - 1, 1), 0.0, 1.0);
        return {true, 0, stair.goes ? static_cast<int>(std::lround(kDeep * part)) : 0, stair.way, {}};
    }
    const int step = static_cast<int>(moment.picture) - stair.first;
    if (step < 0 || step >= stair.count) return {false, 0, 0, stair.way, stair.window};
    const Step& now = stair.steps[step];
    return {true, now.across, now.down, static_cast<double>(now.turned), stair.window};
}

bool HeroMotion::has_way(HeroMoment::Act act) { return act >= 0 && kPlans[act].has_way; }

const char* HeroMotion::name_of(HeroMoment::Act act) { return kPlans[act].movement; }

void HeroMotion::begin(const HeroBody& body) {
    *this = {};
    pose_ = here_ = shown_ = guard_ = before_ = body.at_rest();
    apart_.resize(body.bones.size());
    for (const HeroBody::Bone& bone : body.bones) {
        const auto* const trail = std::find_if(std::begin(kTrails), std::end(kTrails), [&](const auto& one) { return bone.name.rfind(one.bones, 0) == 0; });
        trails_.push_back(trail == std::end(kTrails) ? Trails{} : Trails{trail->late, trail->swings * static_cast<float>(kDegree)});
    }
    for (const auto& one : kHangs) {
        const int bone = body.bone(one.bone), end = body.bone(one.end);
        if (bone < 0 || end < 0) continue;
        // Its end stays behind on its way round him (`goes`, for each degree; y is up), so it turns round what is square to that and to itself.
        const float* const at = body.bones[static_cast<size_t>(bone)].at;
        const float* const to = body.bones[static_cast<size_t>(end)].at;
        const float* const from = bone == end ? body.bones[static_cast<size_t>(body.bones[static_cast<size_t>(bone)].parent)].at : at;
        const float x = to[0] - from[0], y = to[1] - from[1], z = to[2] - from[2], long_ = std::hypot(x, y, z);
        const float down[3] = {one.is_arm ? 0 : x, one.is_arm ? -long_ : y, one.is_arm ? 0 : z};
        const float goes[2] = {at[2], -at[0]}, much = one.much * static_cast<float>(kDegree) / (long_ * long_);
        hangs_.push_back({bone, {down[1] * goes[1] * much, (down[2] * goes[0] - down[0] * goes[1]) * much, -down[1] * goes[0] * much}, one.is_arm, one.is_light});
    }
    constexpr const char* kNames[kArm] = {"collar_r", "cap_r", "arm_r", "fore_r", "hand_r", "finger_r", "tip_r", "thumb_r", "shield"};
    for (int i = 0; i < kArm; i++) arm_[i] = body.bone(kNames[i]);
    constexpr const char* kStrikes[kBladeArm] = {"collar_l", "cap_l", "arm_l", "fore_l", "hand_l", "finger_l", "tip_l", "thumb_l"};
    for (int i = 0; i < kBladeArm; i++) blade_arm_[i] = body.bone(kStrikes[i]);
    knife_ = body.bone("knife"), flame_ = body.bone("flame"), root_ = body.bone("root"), chest_ = body.bone("chest"), head_ = body.bone("head");
    collars_[0] = body.bone("collar_l"), collars_[1] = body.bone("collar_r");
    for (const HeroBody::Movement& movement : body.movements) {
        if (movement.name.rfind("habit_", 0) == 0) habits_.push_back(&movement);
    }
    waits_ = by_chance(kSoonest, kLatest);
}

int HeroMotion::by_chance(int least, int most) {
    chance_ = chance_ * 1103515245u + 12345u;
    return least + static_cast<int>((chance_ >> 16) % static_cast<uint32_t>(most - least + 1));
}

// Never the same one twice, and whatever happens breaks it off.
const HeroBody::Movement* HeroMotion::habit_of(const HeroMoment& moment, bool rests, int passed) {
    constexpr double kFresh = 0.3;
    const bool has_time = rests && fears_ == 0 && tired_ < kFresh && !moment.is_weak && !moment.listens && !moment.sits && moment.way == last_.way;
    if (once_) {
        rests_ = 0;
        return has_time || std::find(habits_.begin(), habits_.end(), once_) == habits_.end() ? once_ : nullptr;
    }
    rests_ = has_time ? rests_ + passed : 0;
    if (rests_ < waits_ || habits_.empty()) return nullptr;
    const int count = static_cast<int>(habits_.size());
    habit_ = (habit_ + 1 + (count > 1 ? by_chance(0, count - 2) : 0)) % count;
    waits_ = by_chance(kSoonest, kLatest);
    return habits_[static_cast<size_t>(habit_)];
}

// The game goes from a blow to standing in no time, and nobody waits for him: he comes out of it in a movement of its own (NAME_after), and whatever the player does next breaks that off.
// In the same way he gets into something that lasts (NAME_first).
const HeroBody::Movement* HeroMotion::next_of(const HeroBody& body, const HeroMoment& moment, int passed) {
    constexpr int kMinds = 50;
    const bool is_other = has_begun_ && moment.act != last_.act, rests = moment.act == HeroMoment::kStand && !is_loaded(moment);
    fears_ = moment.sight.kind == HeroMoment::Sight::kDanger ? kMinds : std::max(fears_ - passed, 0);
    if (moment.dies) {
        once_ = nullptr;
    } else if (is_other) {
        const bool lifted = is_loaded(moment) && last_.act == HeroMoment::kPickUp;  // He sets it down on his hat, and lets go.
        const char* const name = lifted ? "carry" : kPlans[rests ? last_.act : moment.act].movement;
        once_ = find_for(body, std::string(name) + (rests ? "_after" : "_first"), moment.way);
    } else if (once_ && now_ == once_ && part_ >= 1) {
        once_ = nullptr;
    }
    once_ = habit_of(moment, rests && !moment.dies, passed);
    return once_ ? once_ : movement_of(body, moment, fears_ > 0);
}

void HeroMotion::step(const HeroBody& body, const HeroMoment& moment, int passed) {
    if (moment.act == HeroMoment::kNone || (passed == 0 && has_begun_)) return;
    const Plan& plan = kPlans[moment.act];
    const HeroBody::Movement* const next = next_of(body, moment, passed);
    if (!next) return;
    constexpr double kFar = 24;  // Nobody goes so far in a picture: he is somewhere else now.
    const double gone = std::hypot(moment.x - last_.x, moment.y - last_.y);
    const bool is_new = !has_begun_ || gone > kFar;
    const bool again = plan.runs == Runs::kByPicture && moment.act == last_.act && moment.picture < last_.picture - 1;  // the next blow
    double wanted = moment.ahead();
    // The game has four drawings, even on a diagonal. Let the plait and the lamp show the way she walks with her face under the pot.
    if (!is_new && moment.act == HeroMoment::kCarrying && moment.turned >= HeroMoment::kAsWay && gone > 0.1) {
        wanted = std::atan2(moment.x - last_.x, moment.y - last_.y) * (180 / 3.14159265358979);
    }
    bool changes = false;

    if (is_new || next != now_ || again) {
        // Two that he goes in have their feet at the same places.
        const bool walks_on = now_ && now_->ahead > 0 && next->ahead > 0;
        if (!walks_on) part_ = next->ahead > 0 && !is_new ? step_like(body, *next) : 0;
        now_ = next;
        changes = !is_new;
        if (is_new) longest_ = 0;
    }
    if (plan.runs == Runs::kByPicture && !once_) {
        const double shown = next->moments > 1 ? std::clamp(static_cast<double>(moment.picture) / std::max(moment.pictures, 1), 0.0, 1.0) : 0;
        const bool falls_on = moment.act == HeroMoment::kDead && moment.picture + 1 >= static_cast<float>(moment.pictures);
        part_ = falls_on ? std::min(std::max(part_, shown) + passed * (1 - shown) / kSettles, 1.0) : shown;
    } else if (next->ahead > 0) {
        constexpr double kLeast = 0.8;  // in a step, for who runs against a wall
        part_ += std::max(is_new ? 0 : gone, kLeast * passed) / next->ahead;
    } else if (next->seconds > 0) {
        part_ += passed / (kSteps * static_cast<double>(next->seconds));
    }
    if (next->loops) part_ -= std::floor(part_);
    body.pose(*next, static_cast<float>(part_), here_);

    // Whatever has to be at a place of the game's is there sooner, and the blade stays in his hand.
    constexpr double kOnce = 5, kHalf = 0.5;
    if (changes) leave(once_ ? std::min(plan.quick, kOnce) : plan.quick, plan.exact ? kHalf : 1, plan.blade || has_blade_);
    before_ = pose_, gap_ = std::max(passed, 1);
    settle(std::max(passed, 1));

    constexpr double kTurning = 0.26, kAtOnce = 0.62;  // of what is left, in a step
    const double apart = nearest(wanted - turned_), before = turned_;
    turned_ = is_new ? wanted : nearest(turned_ + apart * (1 - std::pow(1 - (plan.exact ? kAtOnce : kTurning), std::max(passed, 1))));
    const double turning = is_new ? 0 : nearest(turned_ - before);
    if (is_new) near_ = light_ = {};
    near_.go(turning, 0.05, 0.17, std::max(passed, 1)), light_.go(turning, 0.026, 0.11, std::max(passed, 1));
    // Who turns looks there first: his head is there before his shoulders, and those are before his hips.
    constexpr double kAhead = 0.6, kMostAhead = 44, kLeads = 0.55;
    const bool is_free = (moment.act == HeroMoment::kStand || moment.act == HeroMoment::kWalk) && !is_loaded(moment) && !moment.dies && !moment.sits;
    const double leading = is_free && !is_new ? std::clamp(nearest(wanted - turned_) * kAhead, -kMostAhead, kMostAhead) : 0;
    leads_ = is_new ? 0 : leads_ + (leading - leads_) * (1 - std::pow(1 - kLeads, std::max(passed, 1)));
    if (is_new) goes_ = used_ = leans_ = swings_ = {};
    else lean((moment.x - last_.x) / std::max(passed, 1), (moment.y - last_.y) / std::max(passed, 1), is_free, std::max(passed, 1));
    breathe(moment, has_begun_ && moment.act != last_.act, std::max(passed, 1));
    const auto comes_to = [&](double& now, float wish) { now = is_new ? static_cast<double>(wish) : now + std::clamp(static_cast<double>(wish) - now, -0.12 * passed, 0.12 * passed); };
    comes_to(looks_, next->looks), comes_to(holds_, next->holds);
    const double going = next->ahead > 0 ? 1 : 0;
    going_ = is_new ? going : going_ + std::clamp(going - going_, -0.16 * passed, 0.16 * passed);
    wear(body, moment, is_new ? 100 : passed);
    last_ = moment;
    has_begun_ = true;
}

// He starts to walk with the foot that is nearer to where he has it, instead of with the same one each time.
double HeroMotion::step_like(const HeroBody& body, const HeroBody::Movement& walk) {
    constexpr int kTried = 12;
    constexpr const char* kFeet[] = {"foot_l", "foot_r"};
    std::vector<float> was, is;
    body.bend(pose_, was, {});
    double best = 0, least = 1e9;
    for (int i = 0; i < kTried; i++) {
        const double part = static_cast<double>(i) / kTried;
        body.pose(walk, static_cast<float>(part), here_);
        body.bend(here_, is, {});
        double far = 0;
        for (const char* const name : kFeet) {
            const auto foot = static_cast<size_t>(body.bone(name));
            for (size_t row = 0; row < 3; row++) {
                double apart = 0;
                for (size_t k = 0; k < 4; k++) apart += static_cast<double>((was[12 * foot + 4 * row + k] - is[12 * foot + 4 * row + k]) * (k < 3 ? body.bones[foot].at[k] : 1));
                far += apart * apart;
            }
        }
        if (far < least) least = far, best = part;
    }
    return best;
}

void HeroMotion::leave(double quick, double loose, bool holds_blade) {
    constexpr double kOn = 0.19;  // So far a speed of 1 goes on (settle).
    longest_ = quick, since_ = 0;
    for (size_t i = 0; i < apart_.size(); i++) {
        const HeroPose::Bone &old = pose_.bones[i], &now = here_.bones[i];
        const bool strikes = holds_blade && std::find(blade_arm_, blade_arm_ + kBladeArm, static_cast<int>(i)) != blade_arm_ + kBladeArm;
        Apart& apart = apart_[i];
        apart.steps = quick * (1 + (strikes ? 0 : trails_[i].late * loose));
        longest_ = std::max(longest_, apart.steps);
        axis_of(old.turn * back(now.turn), apart.turn);
        axis_of(old.turn * back(before_.bones[i].turn), apart.speed);
        const double far = std::hypot(apart.speed[0], apart.speed[1], apart.speed[2]) / gap_ * apart.steps * kOn, most = strikes ? 0 : static_cast<double>(trails_[i].swings) * loose;
        const auto much = static_cast<float>((far > most ? most / far : 1) / gap_);
        for (float& speed : apart.speed) speed *= much;
        for (int k = 0; k < 3; k++) apart.at[k] = old.at[k] - now.at[k];
        apart.size = old.size - now.size;
        apart.swings = most > 0;
    }
}

// The usual way in games (Bollo, SIGGRAPH 2017: a difference that dies away along a curve of the fifth degree and starts with the speed that was there), but each bone has its own time, and what hangs loose may go past its place once.
void HeroMotion::settle(int passed) {
    since_ += passed;
    pose_ = here_;
    if (since_ >= longest_) return;
    constexpr double kBack = 3;
    for (size_t i = 0; i < apart_.size(); i++) {
        const Apart& apart = apart_[i];
        const double part = since_ / apart.steps;
        if (part >= 1) continue;
        HeroPose::Bone& bone = pose_.bones[i];
        const double rest = std::pow(1 - part, 3), swing = apart.swings ? std::cos(kBack * part) : 1;
        const auto holds = static_cast<float>(rest * (1 + 3 * part + 6 * part * part)), stays = static_cast<float>(swing) * holds, goes_on = static_cast<float>(swing * rest * part * (1 + 3 * part) * apart.steps);
        float axis[3];
        for (int k = 0; k < 3; k++) axis[k] = apart.turn[k] * stays + apart.speed[k] * goes_on, bone.at[k] += apart.at[k] * holds;
        bone.turn = turn_of(axis) * bone.turn;
        bone.size += apart.size * holds;
    }
}

// `turned`: how far he turned in so many steps. A pendulum that he pulls along
void HeroMotion::Behind::go(double turned, double stiff, double damped, int passed) {
    const double each = turned / passed;
    for (int i = 0; i < passed; i++) {
        speed += each_ - each - stiff * far - damped * speed;
        each_ = each;
        far += speed;
    }
}

// `x`, `y`: so far he goes in a step. A body leans to where it gets faster: forward when it starts, back when it stops, into a curve.
void HeroMotion::lean(double x, double y, bool can, int passed) {
    constexpr double kGoes = 0.35, kUsed = 0.08, kEach = 13, kMost = 11, kStiff = 0.045, kDamped = 0.27, kLets = 5;
    can_lean_ = std::clamp(can_lean_ + (can ? passed : -passed) / kLets, 0.0, 1.0);
    for (int i = 0; i < passed; i++) {
        goes_.x += (x - goes_.x) * kGoes, goes_.y += (y - goes_.y) * kGoes;
        used_.x += (goes_.x - used_.x) * kUsed, used_.y += (goes_.y - used_.y) * kUsed;
        const Flat faster{(goes_.x - used_.x) * kEach, (goes_.y - used_.y) * kEach};
        const double far = std::hypot(faster.x, faster.y), much = far > 0 ? kMost * std::tanh(far / kMost) / far : 0;
        swings_.x += (faster.x * much - leans_.x) * kStiff - swings_.x * kDamped, swings_.y += (faster.y * much - leans_.y) * kStiff - swings_.y * kDamped;
        leans_.x += swings_.x, leans_.y += swings_.y;
    }
}

// A long way and every blow cost him breath, and he gets it back while he stands.
void HeroMotion::breathe(const HeroMoment& moment, bool begins, int passed) {
    constexpr double kRound = 2 * 3.14159265358979323846, kWay = 700, kBlow = 0.09, kRests = 330, kCalm = 96, kQuick = 46, kSeen = 14;
    const bool stands = moment.act == HeroMoment::kStand && !is_loaded(moment) && !moment.dies && !moment.sits;
    tired_ += stands ? -passed / kRests : std::hypot(goes_.x, goes_.y) * passed / kWay + (begins && kPlans[moment.act].blade ? kBlow : 0);
    tired_ = std::clamp(tired_, 0.0, 1.0);
    breath_ = std::fmod(breath_ + kRound * passed / (kCalm + (kQuick - kCalm) * tired_), kRound);
    pants_ = std::clamp(pants_ + (stands ? passed : -passed) / kSeen, 0.0, 1.0);
}

bool HeroMotion::gasps() const { return tired_ * pants_ > 0.4 && std::sin(breath_) < 0; }

void HeroMotion::sway() {
    constexpr double kMost = 55, kStill = 0.05;
    if (std::fabs(near_.far) + std::fabs(light_.far) < kStill) return;
    const auto near = static_cast<float>(kMost * std::tanh(near_.far / kMost)), light = static_cast<float>(kMost * std::tanh(light_.far / kMost));
    for (const Hangs& one : hangs_) {
        const float much = (one.is_light ? light : near) * (one.is_arm ? static_cast<float>(free_) : 1);
        const float axis[3] = {one.axis[0] * much, one.axis[1] * much, one.axis[2] * much};
        Quaternion& turn = shown_.bones[static_cast<size_t>(one.bone)].turn;
        turn = turn_of(axis) * turn;
    }
}

void HeroMotion::wear(const HeroBody& body, const HeroMoment& moment, int passed) {
    const Plan& plan = kPlans[moment.act];
    const auto nearer = [&](double from, bool on, double steps) { return std::clamp(from + (on ? passed : -passed) / steps, 0.0, 1.0); };
    const HeroBody::Movement* const guard = moment.gear.shield >= 0 && plan.shield && !is_loaded(moment) && !moment.dies ? body.movement(plan.shield) : nullptr;
    if (guard) {  // from one way of holding it to the other
        body.pose(*guard, 0, here_);
        const auto much = static_cast<float>(guards_ > 0 ? 1 - std::pow(0.72, passed) : 1);
        for (const int bone : arm_) {
            if (bone >= 0) guard_.bones[static_cast<size_t>(bone)].turn = between(guard_.bones[static_cast<size_t>(bone)].turn, here_.bones[static_cast<size_t>(bone)].turn, much);
        }
    }
    guards_ = nearer(guards_, guard != nullptr, 7);
    // After a blow he has it out for a while, until it goes into its sheath.
    constexpr double kSheathed = 0.45;
    has_blade_ = plan.blade || (has_blade_ && once_ && part_ < kSheathed);
    strikes_ = nearer(strikes_, has_blade_, 3);

    shown_ = pose_;
    constexpr double kLets = 4;
    free_ = nearer(free_, !plan.exact && !is_loaded(moment) && !moment.dies, kLets);
    sway();
    const auto turn = [&](int bone, double x, double y, double z) {
        const float axis[3] = {static_cast<float>(x * kDegree), static_cast<float>(y * kDegree), static_cast<float>(z * kDegree)};
        if (bone >= 0) shown_.bones[static_cast<size_t>(bone)].turn = turn_of(axis) * shown_.bones[static_cast<size_t>(bone)].turn;
    };
    // His shoulders have a part of what his head is ahead.
    constexpr double kShoulders = 0.4;
    turn(chest_, 0, leads_ * kShoulders, 0);
    // Breath fills the chest and lifts the shoulders, and the head stays where it was.
    const double in = std::sin(breath_) * tired_ * pants_, late = std::sin(breath_ - 0.8) * tired_ * pants_;
    turn(chest_, -6 * in, 0, 0), turn(head_, 4.4 * late, 0, 0), turn(collars_[0], 0, 0, 12 * in), turn(collars_[1], 0, 0, -12 * in);
    if (chest_ >= 0) shown_.bones[static_cast<size_t>(chest_)].at[1] += static_cast<float>(0.8 * in);
    // All of him leans, about where he stands: ahead of him, and to his left.
    const double way = turned_ * kDegree, ahead = (leans_.x * std::sin(way) + leans_.y * std::cos(way)) * can_lean_, aside = (leans_.x * std::cos(way) - leans_.y * std::sin(way)) * can_lean_;
    turn(root_, ahead, 0, -aside);
    const auto much = static_cast<float>(guards_ * guards_ * (3 - 2 * guards_));
    for (const int bone : arm_) {
        if (bone >= 0 && much > 0) shown_.bones[static_cast<size_t>(bone)].turn = between(shown_.bones[static_cast<size_t>(bone)].turn, guard_.bones[static_cast<size_t>(bone)].turn, much);
    }
    // The game's last three swords reach further than its first ones.
    constexpr int kLong = 3;
    constexpr double kLonger = 0.13;
    if (knife_ >= 0 && moment.gear.sword >= kLong) shown_.bones[static_cast<size_t>(knife_)].size *= static_cast<float>(1 + kLonger * strikes_);
    time_ += passed;
    if (flame_ >= 0) shown_.bones[static_cast<size_t>(flame_)].size *= static_cast<float>((moment.gear.lamp > 0 ? 1.35 : 1) + 0.13 * std::sin(time_ * 0.37) + 0.09 * std::sin(time_ * 0.83));
}

}  // namespace beyond
