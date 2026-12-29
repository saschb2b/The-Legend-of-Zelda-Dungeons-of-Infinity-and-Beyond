#include "view/hero_face.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {
using Look = HeroFace::Look;

// Lids close quickly and open slowly: 14 steps in all, which looks most natural (Trutoiu and others 2011).
constexpr int kCloses = 3, kOpens = 8, kBlink = 14;
constexpr int kSoon = 130, kLate = 340;  // from one to the next
constexpr int kPatience = 80;            // So long he stands before he looks around,
constexpr int kBored = 1500;             // and so long before he yawns.
constexpr int kLater = 4;                // The second eye follows the first.
constexpr double kRuns = 1.7;            // pixels in a step
constexpr double kPast = 18;             // Somebody whose face is turned to us that far keeps his eyes on his way.
constexpr double kFar = 20;              // His head goes after his eyes, in degrees.

// What a face shows while he does something, for how many steps after that, and what comes then
struct Feeling {
    Look look;
    int after = 0;
    Look then = {};
    int lasts = 0;
    bool is_giddy = false;
};

// An action has phases, and so has the face: it winds up, does it, and has an opinion about it afterwards. `since`: steps since he began, `is_stuck`: he pushes and nothing moves
Feeling feeling_of(HeroMoment::Act act, int since, bool is_stuck) {
    using F = HeroFace;
    constexpr int kWindsUp = 3, kFlinches = 8, kSurprise = 16, kJoy = 110, kGiddy = 50;
    constexpr Look kStrains{F::kHurt, F::kFirm, F::kPressed}, kAims{F::kShut, F::kFirm, F::kTongue}, kCalls{F::kFirm, F::kFirm, F::kShout}, kScared{F::kTiny, F::kWide, F::kFright};
    constexpr Look kSore{F::kWorried, F::kWorried, F::kSmall};
    switch (act) {
        case HeroMoment::kSword: return {{since < kWindsUp ? F::kSquint : F::kFirm, F::kFirm, since < kWindsUp ? F::kPressed : F::kTeeth}, 13, {F::kOpen, F::kSquint, F::kSmirk}, 26};
        case HeroMoment::kSwordSpin: return {kCalls, 9, {}, kGiddy, true};
        case HeroMoment::kSwordPoke:
        case HeroMoment::kRod: return {kCalls, 9};
        case HeroMoment::kThrowing: return {since < kWindsUp ? Look{F::kHurt, F::kHurt, F::kPressed} : kCalls, 9, {F::kOpen, F::kRaised, F::kSmirk}, 30};
        case HeroMoment::kStandCharged:
        case HeroMoment::kWalkCharged: return {{F::kSquint, F::kFirm, F::kPressed}, 9};
        case HeroMoment::kPush:
            if (is_stuck) return {{F::kSquint, F::kRaised, F::kSmall}, 24};
            return {kStrains, 6};
        case HeroMoment::kPickUp: return {kStrains, 6};
        case HeroMoment::kBow:
        case HeroMoment::kHookshot: return {kAims, 9};
        case HeroMoment::kBoomerang: return {{F::kSquint, F::kFirm, F::kSmirk}, 18};
        case HeroMoment::kPowder: return {{F::kHalf, F::kRaised, F::kOh}, 8};
        // Both eyes go shut, and then one of them has a look.
        case HeroMoment::kHurt: return {{F::kHurt, since < kFlinches ? F::kHurt : F::kSquint, F::kPain}, 12, kSore, 36};
        case HeroMoment::kShock: return {kScared, 12, {}, kGiddy, true};
        case HeroMoment::kFalling: return {kScared, 10, kSore, 40};
        case HeroMoment::kStar: return {{F::kFirm, F::kFirm, F::kGrin}, 20};
        // First surprise, then joy, and at last a wink for who plays.
        case HeroMoment::kHoldingItem:
        case HeroMoment::kHoldingItem2:
            if (since < kSurprise) return {{F::kWide, F::kWide, F::kOh}, 12};
            return {since < kJoy ? Look{F::kGlad, F::kGlad, F::kGrin} : Look{F::kOpen, F::kOpen, F::kGrin}, 14, {F::kGlad, F::kOpen, F::kSmirk}, 34};
        default: return {};
    }
}

template <typename Kind> Kind named(const std::string& name, int count) {
    for (int i = 0; i < count; i++) {
        if (name == HeroFace::name_of(static_cast<Kind>(i))) return static_cast<Kind>(i);
    }
    return Kind{};
}
}  // namespace

const char* HeroFace::name_of(Eye eye) {
    static constexpr const char* kNames[kEyes] = {"open", "left", "right", "half", "shut", "glad", "wide", "tiny", "firm", "hurt", "worried", "squint", "raised"};
    return kNames[eye];
}

const char* HeroFace::name_of(Mouth mouth) {
    static constexpr const char* kNames[kMouths] = {"smile", "grin", "oh", "teeth", "shout", "pressed", "small", "pain", "smirk", "tongue", "fright"};
    return kNames[mouth];
}

void HeroFace::begin() {
    *this = {};
    waits_ = kSoon;
}

int HeroFace::between(int least, int most) {
    chance_ = chance_ * 1103515245u + 12345u;
    return least + static_cast<int>((chance_ >> 16) % static_cast<uint32_t>(most - least + 1));
}

void HeroFace::step(const HeroMoment& moment, double aside, int passed, const HeroMotion* motion) {
    if (moment.act == HeroMoment::kNone || (passed == 0 && has_begun_)) return;
    const bool is_blow = moment.act == HeroMoment::kSword || moment.act == HeroMoment::kSwordPoke;
    const bool is_other = !has_begun_ || moment.act != last_.act || (is_blow && moment.picture < last_.picture - 1);  // or the next one
    const double gone = std::hypot(moment.x - last_.x, moment.y - last_.y) / std::max(passed, 1);
    speed_ = has_begun_ && gone < 8 ? speed_ + (gone - speed_) * 0.3 : 0;
    // Who turns round blinks.
    if (has_begun_ && moment.way != last_.way && blinks_ < 0 && between(0, 2) == 0) blinks_ = 0;
    since_ = is_other ? 0 : since_ + passed;
    if (is_other) from_x_ = moment.x, from_y_ = moment.y;
    if (after_ > 0) after_ = std::max(after_ - passed, 0);
    else lasts_ = std::max(lasts_ - passed, 0);
    last_ = moment;
    has_begun_ = true;

    const Look before = look_;
    wants_turn_ = wants_tilt_ = 0;
    feel(moment, aside, passed, motion);
    const Eye was[kSides] = {before.right, before.left}, now[kSides] = {look_.right, look_.left};
    for (int i = 0; i < kSides; i++) {
        const bool flinches = now[i] == kHurt;
        halfway_[i] = is_shut(was[i]) != is_shut(now[i]) && blinks_ < 0 && !flinches ? 2 : std::max(halfway_[i] - passed, 0);
    }
    blink(passed);

    // The head goes after the eyes.
    constexpr double kFollows = 0.13;
    const double much = 1 - std::pow(1 - kFollows, std::max(passed, 1));
    turned_ += (wants_turn_ - turned_) * much;
    tilted_ += (wants_tilt_ - tilted_) * much;
}

// His eyes go round, each its own way.
void HeroFace::go_round() {
    constexpr int kRound = 9;
    const bool are_crossed = since_ / kRound % 2 == 0;
    look_ = {are_crossed ? kLeft : kRight, are_crossed ? kRight : kLeft, kSmall};
    wants_tilt_ = are_crossed ? 7 : -7;
}

// The blow that was too much, then the world turns round him, and at last his eyes close one after the other.
void HeroFace::die(const HeroMoment& moment, int passed) {
    after_ = lasts_ = 0;
    if (moment.act != HeroMoment::kDead) {
        holds_ = 0;
        if (moment.act == HeroMoment::kStand) go_round();
        else look_ = {kTiny, kWide, kFright};
        return;
    }
    holds_ += passed;
    constexpr int kFalls = 12, kStruggles = 34, kSees = 62;
    look_ = holds_ < kFalls ? both(kHurt, kPain) : holds_ < kStruggles ? Look{kHurt, kSquint, kPain} : holds_ < kSees ? Look{kShut, kHalf, kSmall} : both(kShut, kSmall);
}

void HeroFace::feel(const HeroMoment& moment, double aside, int passed, const HeroMotion* motion) {
    if (moment.dies || moment.act == HeroMoment::kDead) return die(moment, passed);
    constexpr int kStuck = 50;
    const bool is_stuck = since_ > kStuck && std::hypot(moment.x - from_x_, moment.y - from_y_) < 2;
    const Feeling now = feeling_of(moment.act, since_, is_stuck);
    if (now.after > 0) {
        look_ = now.look, after_ = now.after, then_ = now.then, lasts_ = now.lasts, is_giddy_ = now.is_giddy;
        mood_ = kCalm, holds_ = 0;
        return;
    }
    if (after_ > 0) return;
    const bool stands = moment.act == HeroMoment::kStand, is_in_danger = moment.sight.kind == HeroMoment::Sight::kDanger;
    // As long as somebody is after him he has no time for that.
    if (lasts_ > 0 && stands && !is_in_danger) {
        look_ = then_;
        if (is_giddy_) go_round();
        return;
    }
    lasts_ = 0;
    Look calm = moment.is_weak ? Look{kHalf, kWorried, kSmall} : Look{};
    if (motion && stands && motion->gasps()) calm.mouth = kOh;
    if (const HeroBody::Movement::Shown* const shown = motion && stands ? motion->shows() : nullptr) {
        look_ = {named<Eye>(shown->right, kEyes), named<Eye>(shown->left, kEyes), named<Mouth>(shown->mouth, kMouths)};
        mood_ = kCalm, holds_ = 0;
        return;
    }
    if (moment.sits) {
        constexpr Look kRide[] = {{kOpen, kOpen, kGrin}, {kGlad, kGlad, kGrin}, {kWide, kWide, kShout}, {kGlad, kOpen, kGrin}};
        look_ = kRide[since_ / 70 % 4];
        return;
    }
    const double way = std::remainder(moment.sight.way - moment.ahead(), 360);
    constexpr double kBehind = 130;  // There he has no eyes.
    if (moment.sight.kind != HeroMoment::Sight::kNothing && std::abs(way) < kBehind && speed_ < kRuns) {
        look_ = calm;
        look_at(moment, way, passed);
        mood_ = kCalm, holds_ = 0;
    } else if (stands) {
        think(passed);
        look_ = mood_ == kCalm || (moment.is_weak && mood_ != kGlances) ? calm : thought();
        constexpr double kLeans = 6;
        if (mood_ == kGlances) wants_turn_ = side_ * kFar;
        else if (mood_ != kCalm) wants_tilt_ = (mood_ == kDoubts ? -side_ : side_) * kLeans;
    } else {
        mood_ = kCalm, holds_ = 0;
        look_ = speed_ > kRuns ? both(kFirm, calm.mouth) : aside > kPast ? both(kLeft, calm.mouth) : aside < -kPast ? both(kRight, calm.mouth) : calm;
    }
}

// What matters near him: something that hurts, or something to take. His eyes tell who plays where it is. `way`: from where he looks, in degrees, above 0 to his left
void HeroFace::look_at(const HeroMoment& moment, double way, int passed) {
    constexpr double kAhead = 24, kMost = 32;
    constexpr int kLeast = 18;
    const bool is_danger = moment.sight.kind == HeroMoment::Sight::kDanger;
    const Eye wanted = way > kAhead ? kLeft : way < -kAhead ? kRight : is_danger ? kFirm : kOpen;
    if ((stays_ -= passed) <= 0 && wanted != at_) at_ = wanted, stays_ = kLeast;
    if (at_ != kOpen) look_.right = look_.left = at_;
    if (is_danger) look_.mouth = kPressed;
    wants_turn_ = std::clamp(way * 0.4, -kMost, kMost);
}

// Most of the time he looks at us. Now and then it is something else, and what comes after that is a thought.
void HeroFace::think(int passed) {
    thinks_ += passed;
    holds_ -= passed;
    if (since_ < kPatience) {
        mood_ = kCalm, holds_ = 0;
        return;
    }
    if (holds_ > 0) return;
    thinks_ = 0;
    side_ = between(0, 1) * 2 - 1;
    if (mood_ == kCalm) {
        mood_ = kGlances, holds_ = between(45, 100);
    } else if (mood_ == kGlances && since_ > kBored && between(0, 2) == 0) {
        mood_ = kYawns, holds_ = 96;
    } else {
        constexpr Mood kNext[] = {kCalm, kCalm, kSmiles, kSmiles, kWinks, kDoubts};
        mood_ = mood_ == kGlances ? kNext[between(0, 5)] : kCalm;
        holds_ = mood_ == kCalm ? between(110, 260) : mood_ == kWinks ? between(26, 38) : between(55, 90);
    }
    if (blinks_ < 0 && mood_ <= kGlances && between(0, 1) == 0) blinks_ = 0;  // The lids like to fall when the eyes jump.
}

Look HeroFace::thought() const {
    const Eye there = side_ > 0 ? kLeft : kRight;
    switch (mood_) {
        case kGlances: return thinks_ < kLater ? mixed(kOpen, there, kSmile) : both(there, kSmile);
        case kSmiles: return both(kGlad, kSmile);
        case kWinks: return mixed(kOpen, kGlad, kSmirk);
        case kDoubts: return mixed(kSquint, kRaised, kSmirk);
        case kYawns: return thinks_ < 14 ? both(kHalf, kSmall) : thinks_ < 62 ? both(kShut, thinks_ < 20 || thinks_ > 54 ? kOh : kShout) : mixed(kHalf, thinks_ < 80 ? kHalf : kOpen, kSmall);
        default: return {};
    }
}

void HeroFace::blink(int passed) {
    if (blinks_ >= 0) {
        blinks_ += passed;
        if (blinks_ >= kBlink) {
            blinks_ = again_ ? 0 : -1;
            again_ = false;
        }
    } else if ((waits_ -= passed) <= 0) {
        blinks_ = 0;
        again_ = between(0, 6) == 0;
        waits_ = between(kSoon, kLate);
    }
    const Eye now[kSides] = {look_.right, look_.left};
    const bool can = blinks(now[0]) && blinks(now[1]);  // or a wink would be none
    for (int i = 0; i < kSides; i++) {
        if (blinks_ >= 0 && can) seen_[i] = blinks_ >= kCloses && blinks_ < kOpens ? kShut : kHalf;
        else seen_[i] = halfway_[i] > 0 && (blinks(now[i]) || is_shut(now[i])) ? kHalf : now[i];
    }
}

}  // namespace beyond
