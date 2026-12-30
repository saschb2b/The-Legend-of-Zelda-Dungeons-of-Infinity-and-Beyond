#include "view/follower.h"

#include <algorithm>
#include <cmath>

#include "view/passed.h"

namespace beyond {

namespace {
constexpr double kDegree = 3.14159265358979323846 / 180;
constexpr double kNearest = 64, kBeforeWall = 7;  // Outside: of the eye to him, and to a cliff
constexpr double kOver = 5;                       // that it stays higher than what it looks over
constexpr double kSteep = 56, kClose = 70;        // Highest climb (over a higher floor ledge) and closest distance.
const double kLeast = kClose * std::cos(kSteep * kDegree);
constexpr double kWallSteep = 41, kWallClose = 63;  // For ordinary walls: smooth quadratic pitch rise keeps horizon steady while staying out of deep wall folds.
const double kWallLeast = kWallClose * std::cos(kWallSteep * kDegree);
constexpr double kInDoor = 46, kDoorDown = 7, kDoorHigh = 15;  // In a door it is so far away, and lower than its lintel.

double mix(double from, double to, double part) { return from + (to - from) * part; }
double smooth(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
}  // namespace

void Follower::Soft::go(double to, double quickness, int passed, bool at_once) {
    const double away = at - to, push = speed + quickness * away, left = std::exp(-quickness * passed);
    at = at_once ? to : to + (away + push * passed) * left;
    speed = at_once ? 0 : (speed - quickness * push * passed) * left;
}

double Follower::ways_apart(double from, double to) { return std::remainder(to - from, 360.0); }

// --- Under the open sky ----------------------------------------------------------------------------------------------

// How far the eye can go back from him if it looks down like that, until something is in the way. The edge of a higher floor may hide his feet.
Follower::Sight Follower::sight(const EyeRooms& rooms, double x, double y, const Wish& wish, double down) const {
    constexpr double kStep = 2, kAside = 5, kBegins = 8, kTall = 22;
    if (wish.through) return {wish.away, 0, 0};
    const double back_x = -std::sin(wish.turn * kDegree), back_y = std::cos(wish.turn * kDegree), level = std::cos(down * kDegree), rises = std::sin(down * kDegree);
    const double eye = floor_ + wish.high + wish.away * rises, whole = wish.away * level;
    double free = wish.away, hides = 0;
    int places = 0, within = 0;
    for (double way = kBegins; way < wish.away + kBeforeWall; way += kStep, places++) {
        const double far = way * level, high = floor_ + wish.high + way * rises;
        bool is_in = false;
        for (const double aside : {-kAside, 0.0, kAside}) {
            const double top = rooms.top_at(x + back_x * far - back_y * aside, y + back_y * far + back_x * aside) + kOver;
            is_in = is_in || top > high;
            // The ray over it from the eye reaches him so high over his feet.
            if (aside == 0 && far < whole - 1 && !within) hides = std::max(hides, std::min((top - kOver - (eye - top + kOver) * far / (whole - far) - floor_) / kTall, 1.0));
        }
        if (is_in && !within) free = std::max(way - kStep - kBeforeWall / level, 0.0);
        within += is_in;
    }
    return {free, hides, static_cast<double>(within) / std::max(places, 1)};
}

// So far to the right the eye has to go so that no wall of a house is right beside it, or it would look along that, and into its eaves. In a narrow lane it is
// in the middle.
double Follower::off_houses(const EyeRooms& rooms, const Wish& wish) const {
    constexpr double kOff = 9, kStep = 1.5;  // from the eaves
    constexpr int kPlaces = 4;
    const double sine = std::sin(wish.turn * kDegree), cosine = std::cos(wish.turn * kDegree), level = wish.away * std::cos(wish.down * kDegree);
    double left = kOff, right = kOff;
    for (int place = 0; place <= kPlaces; place++) {
        const double back = level * place / kPlaces, x = x_ - sine * back, y = y_ + cosine * back;
        if (rooms.has_house(x, y)) continue;  // that one goes
        for (double aside = kStep; aside < kOff; aside += kStep) {
            if (aside < left && rooms.has_house(x - cosine * aside, y - sine * aside)) left = aside;
            if (aside < right && rooms.has_house(x + cosine * aside, y + sine * aside)) right = aside;
        }
    }
    return right < kOff && left < kOff ? (right - left) / 2 : right - left;
}

// Close over-the-shoulder framing (indoors & outdoors): away 36, high 18, lateral magnitude 9 (left -9 default when
// global.NovaShoulder is 0 or undefined, right +9 when 1), base down 13 preserving deliberate vertical stick aim,
// and Z-lock capped to 37.5 with full lateral offset and steady pitch (no wide boss zoom-out).
Follower::ShoulderPose Follower::shoulder_pose(const Wish& wish, bool jumped, int passed) {
    constexpr double kShoulderAway = 36.0, kShoulderHigh = 18.0, kShoulderRight = 9.0, kShoulderDown = 13.0, kLockAway = 37.5;
    const bool locked = wish.holds > 0;
    const double target_lock = locked ? 1.0 : 0.0;
    lock_blend_ = jumped ? target_lock : lock_blend_ + (target_lock - lock_blend_) * eased(locked ? 0.20 : 0.12, passed);
    if (lock_blend_ < 0.001 && !locked) lock_blend_ = 0;
    const double sh_right = wish.shoulder > 0 ? kShoulderRight : -kShoulderRight;
    const double base_down = std::clamp(wish.down + (kShoulderDown - 12.0), 1.0, 50.0);
    const double lock_down = std::clamp(base_down, kShoulderDown - 4.0, kShoulderDown + 3.0);
    return {mix(kShoulderAway, kLockAway, lock_blend_), mix(base_down, lock_down, lock_blend_), kShoulderHigh, sh_right, locked};
}

// Available shoulder offset (easing toward center, only stepping slightly past center if needed to keep the near-plane inside a side wall)
// and arm length for a candidate yaw indoors.
Follower::ShoulderSpace Follower::shoulder_space_inside(const EyeRooms& rooms, int here, double turn_deg, double sh_right, double sh_level, double sh_min_level) const {
    constexpr double kSidePad = 8.5, kOppMax = 6.5, kNearAside = 6.0, kBackPad = 4.5;
    const double s = std::sin(turn_deg * kDegree), c = std::cos(turn_deg * kDegree);
    const double want_mag = std::fabs(sh_right);
    const double probe_len = std::max(want_mag, kOppMax) + kSidePad + 4.0;
    double clear_r = probe_len, clear_l = probe_len;
    for (const double part : {0.0, 0.2, 0.4, 0.6, 0.8, 1.0}) {
        const double by_x = free_x_ - s * part * sh_level, by_y = free_y_ + c * part * sh_level;
        if (!rooms.is_free(here, by_x, by_y)) {
            // Even when the centerline hits a wall, check side clearance at the last free point before the wall so corners ease early.
            break;
        }
        clear_r = std::min(clear_r, free_to(rooms, here, by_x, by_y, c, s, probe_len));
        clear_l = std::min(clear_l, free_to(rooms, here, by_x, by_y, -c, -s, probe_len));
    }
    // Keep within available room band while capping opposite-side travel to kOppMax (no full shoulder swap across Link).
    const double band_lo = sh_right >= 0 ? -kOppMax : -want_mag;
    const double band_hi = sh_right >= 0 ? want_mag : kOppMax;
    const double max_r = std::clamp(clear_r - kSidePad, band_lo, band_hi);
    const double min_l = std::clamp(-(clear_l - kSidePad), band_lo, band_hi);
    const double safe_aside = min_l < max_r ? std::clamp(sh_right, min_l, max_r) : std::clamp((min_l + max_r) * 0.5, band_lo, band_hi);
    const double cand_x = his_x_ + c * safe_aside, cand_y = his_y_ + s * safe_aside;
    const bool cand_free = rooms.is_free(here, cand_x, cand_y);
    const double px = cand_free ? cand_x : free_x_ + c * safe_aside, py = cand_free ? cand_y : free_y_ + s * safe_aside;
    double free_arm = sh_level + kBackPad;
    for (const double aside_ray : {-kNearAside, 0.0, kNearAside}) {
        const double rx = px + c * aside_ray, ry = py + s * aside_ray;
        if (rooms.is_free(here, rx, ry)) free_arm = std::min(free_arm, free_to(rooms, here, rx, ry, -s, c, free_arm));
        else if (aside_ray == 0.0) free_arm = 0.0;
    }
    double safe_back = std::clamp(free_arm - kBackPad, sh_min_level, sh_level);
    while (safe_back > sh_min_level && !can_see(rooms, here, px - s * safe_back, py + c * safe_back)) safe_back -= 1.5;
    return {safe_aside, std::max(safe_back, sh_min_level)};
}

// Available shoulder offset (signed, easing toward center only) and arm length for a candidate yaw outdoors (e.g. Rebel Village).
Follower::ShoulderSpace Follower::shoulder_space_outside(const EyeRooms& rooms, double turn_deg, double sh_right, double sh_level, double sh_min_level, double eye_z) const {
    constexpr double kSidePad = 7.5, kBackPad = 4.5, kStep = 2.0, kNearAside = 4.5;
    const double s = std::sin(turn_deg * kDegree), c = std::cos(turn_deg * kDegree);
    const double sign = sh_right >= 0 ? 1.0 : -1.0, want_mag = std::fabs(sh_right);
    const auto blocked = [&](double px, double py) { return rooms.has_house(px, py) || rooms.top_at(px, py) > eye_z - 2.0; };
    double safe_mag = want_mag;
    for (const double part : {0.0, 0.35, 0.7, 1.0}) {
        const double by_x = his_x_ - s * part * sh_level, by_y = his_y_ + c * part * sh_level;
        if (blocked(by_x, by_y)) break;
        double clear_own = want_mag + kSidePad;
        for (double d = kStep; d < clear_own; d += kStep) {
            if (blocked(by_x + sign * c * d, by_y + sign * s * d)) {
                clear_own = d;
                break;
            }
        }
        safe_mag = std::min(safe_mag, std::clamp(clear_own - kSidePad, 0.0, want_mag));
    }
    const double safe_aside = sign * safe_mag;
    const double px = his_x_ + c * safe_aside, py = his_y_ + s * safe_aside;
    double free_arm = sh_level + kBackPad;
    for (const double aside_ray : {-kNearAside, 0.0, kNearAside}) {
        const double rx = px + c * aside_ray, ry = py + s * aside_ray;
        for (double d = 4.0; d < free_arm; d += kStep) {
            if (blocked(rx - s * d, ry + c * d)) {
                free_arm = d;
                break;
            }
        }
    }
    return {safe_aside, std::clamp(free_arm - kBackPad, sh_min_level, sh_level)};
}

// Where something is in the way it comes nearer, and goes higher as far as that helps.
void Follower::follow_outside(const EyeRooms& rooms, const Wish& wish, bool jumped, int passed) {
    const bool puzzle_overview = wish.holds <= 0 && wish.down >= 48.0 && wish.away >= 115.0;
    if (!wish.through && !puzzle_overview) {
        const ShoulderPose sh = shoulder_pose(wish, jumped, passed);
        const int sh_sign = sh.right >= 0 ? 1 : -1;
        const bool flipped = !jumped && last_sh_sign_ != 0 && sh_sign != last_sh_sign_;
        last_sh_sign_ = sh_sign;
        const double cos_d = std::max(std::cos(sh.down * kDegree), 0.1), sin_d = std::sin(sh.down * kDegree);
        const double sh_level = sh.away * cos_d, sh_min_away = std::min(17.5, sh.away), sh_min_level = sh_min_away * cos_d;
        const double eye_z = floor_ + sh.high + sh.away * sin_d;
        const ShoulderSpace now = shoulder_space_outside(rooms, wish.turn, sh.right, sh_level, sh_min_level, eye_z);
        double pred_aside = now.aside, pred_back = now.back;
        if (std::fabs(turns_) > 0.15) {
            for (const double lead : {2.0, 4.0, 6.0}) {
                const double lead_turn = wish.turn + std::clamp(turns_ * lead, -28.0, 28.0);
                const ShoulderSpace fut = shoulder_space_outside(rooms, lead_turn, sh.right, sh_level, sh_min_level, eye_z);
                if (std::fabs(fut.aside) < std::fabs(pred_aside)) pred_aside = fut.aside;
                const double back_w = lead <= 4.0 ? 1.0 : 0.5;
                pred_back = std::min(pred_back, mix(sh_level, fut.back, back_w));
            }
        }
        const bool walking = std::hypot(walks_x_, walks_y_) > 0.25;
        const bool crossing = aside_.at * sh.right < -0.5;
        const bool aside_in = !crossing && std::fabs(pred_aside) < std::fabs(aside_.at) - 0.25;
        if (jumped || flipped || crossing) aside_hold_ = 0;
        else if (aside_in) aside_hold_ = 6;
        else if (std::fabs(pred_aside) > std::fabs(aside_.at) + 0.25) aside_hold_ = std::max(aside_hold_ - passed * (walking ? 1.5 : 1.0), 0.0);
        const double target_aside = jumped || aside_in || aside_hold_ <= 0 ? pred_aside : aside_.at;
        aside_.go(target_aside, aside_in ? 0.42 : 0.15, passed, jumped);
        const bool back_in = pred_back < way_.at - 0.5;
        if (jumped) back_hold_ = 0;
        else if (back_in) back_hold_ = 6;
        else if (pred_back > way_.at + 0.5) back_hold_ = std::max(back_hold_ - passed * (walking ? 1.5 : 1.0), 0.0);
        const double target_back = jumped || back_in || back_hold_ <= 0 ? pred_back : way_.at;
        way_.go(target_back, back_in ? 0.36 : 0.14, passed, jumped);
        if (way_.at > now.back) way_.at = now.back, way_.speed = std::min(way_.speed, 0.0);
        const double use_away = std::clamp(way_.at / cos_d, sh_min_away, sh.away);
        const double tight = std::clamp((sh_min_away + 6.0 - use_away) / 6.0, 0.0, 1.0);
        const double s = std::sin(wish.turn * kDegree), c = std::cos(wish.turn * kDegree);
        const double px = his_x_ + c * aside_.at, py = his_y_ + s * aside_.at;
        const bool cliff_in = rooms.top_at(px - s * way_.at, py + c * way_.at) > floor_ + sh.high + use_away * sin_d - 2.0;
        in_wall_ += ((cliff_in ? tight : 0.0) - in_wall_) * (jumped ? 1 : eased(0.22, passed));
        more_.go(0.0, 0.16, passed, jumped);
        ledge_pitch_.go(0.0, 1, passed, true);
        high_ += (sh.high - high_) * (jumped ? 1 : eased(0.22, passed));
        eye_.turn = wish.turn;
        eye_.down = sh.down;
        eye_.away = use_away;
        eye_.x = px;
        eye_.y = py;
        const double most_ahead = sh.locked ? 8.0 : 64.0;
        look_ahead(wish, 0.0, jumped, passed, most_ahead, 26.0);
        for (int side = 0; side < Leaning::kSides; side++) lean_low_[side].go(0, 1, passed, true);
        door_.go(0, 1, passed, true);
        for (int side = 0; side < Leaning::kSides; side++) leaning_.sides[side] = leaning_.above[side] = 0;
        leaning_.there = false;
        leaning_.cut_much = 0;
        cut_much_ = cut_hold_ = 0;
        way_there_.much = 0, way_there_.leads = 0;
        // Preserve original wish dodge geometry outdoors so Rebel Village movement/auto-dodge are unchanged.
        dodge_own_ = true;
        constexpr double kChest = 12;
        const double orig_level = std::max(wish.away * std::cos(wish.down * kDegree), 1.0);
        const double orig_high = wish.high + wish.away * std::sin(wish.down * kDegree);
        dodge_away_ = orig_level;
        dodge_rises_ = (orig_high - kChest) / orig_level;
        return;
    }
    constexpr double kHighest = 62, kMore = 6, kSteepness = 1.4, kWide = 50, kSeesHim = 14, kInside = 4;
    double best = 1e9, more = 0, free = wish.away;
    for (double down = wish.down; down <= std::max(kHighest, wish.down); down += kMore) {
        const Sight seen = sight(rooms, x_, y_, wish, down);
        // It weighs being too near against looking too far down. Where it would only see his head it rather looks through the cliff, which opens then, and through
        // as little of that as it can.
        const double steep = (down - wish.down) / kWide, lacks = 1 - seen.way / wish.away;
        const double cost = lacks * lacks + kSteepness * steep * steep + kSeesHim * seen.hidden * seen.hidden + (seen.way < kNearest ? kInside * seen.within + 0.4 : 0);
        if (cost >= best) continue;
        best = cost;
        more = down - wish.down;
        free = seen.way;
    }
    more_.go(more, more > more_.at ? 0.26 : 0.11, passed, jumped);
    const double there = sight(rooms, x_, y_, wish, wish.down + more_.at).way, tight = std::clamp((kNearest - 4 - there) / 8, 0.0, 1.0);
    in_wall_ += (tight - in_wall_) * (jumped ? 1 : eased(0.22, passed));
    free = std::max(there, kNearest);
    // It comes nearer at once and goes back softly.
    if (free < way_.at) way_.go(way_.at + (free - way_.at) * eased(0.5, passed), 1, passed, true);
    else way_.go(free, 0.12, passed, jumped);
    high_ += (wish.high - high_) * (jumped ? 1 : eased(0.12, passed));
    aside_.go(wish.through ? 0 : off_houses(rooms, wish), 0.14, passed, jumped);
    eye_.turn = wish.turn;
    eye_.down = wish.down + more_.at;
    eye_.away = std::max(way_.at, kNearest);
    eye_.x = x_ + std::cos(wish.turn * kDegree) * aside_.at;
    eye_.y = y_ + std::sin(wish.turn * kDegree) * aside_.at;
    for (int side = 0; side < Leaning::kSides; side++) lean_low_[side].go(0, 1, passed, true);
    door_.go(0, 1, passed, true);
    for (int side = 0; side < Leaning::kSides; side++) leaning_.sides[side] = leaning_.above[side] = 0;
    leaning_.there = false;
    leaning_.cut_much = 0;
    cut_much_ = cut_hold_ = lock_blend_ = aside_hold_ = 0;
    last_sh_sign_ = 0;
    ledge_pitch_.go(0.0, 1, passed, true);
    dodge_own_ = false;
    way_there_.much = 0, way_there_.leads = 0;
}

// --- In a closed room ------------------------------------------------------------------------------------------------

double Follower::free_to(const EyeRooms& rooms, int here, double x, double y, double across, double down, double most) {
    double far = 0;
    while (far < most && rooms.is_free(here, x + across * far, y + down * far)) far++;
    return far;
}

// How far a place is behind the face of a wall, up to a few pixels
double Follower::deep_in(const EyeRooms& rooms, int here, double x, double y) {
    constexpr int kMost = 6, kTurns = 8;
    if (rooms.is_free(here, x, y)) return 0;
    for (int far = 1; far < kMost; far++) {
        for (int turn = 0; turn < kTurns; turn++) {
            const double way = turn * 360.0 / kTurns * kDegree;
            if (rooms.is_free(here, x + std::sin(way) * far, y - std::cos(way) * far)) return far;
        }
    }
    return kMost;
}

// Whether no wall is between him and an eye over that place
bool Follower::can_see(const EyeRooms& rooms, int here, double x, double y) const {
    const double across = x - free_x_, down = y - free_y_, far = std::hypot(across, down);
    for (double way = 4; way < far - 4; way += 3) {
        if (!rooms.is_free(here, free_x_ + across / far * way, free_y_ + down / far * way)) return false;
    }
    return true;
}

// The place of an eye that has only so much room behind him, on the floor: for ordinary low views pitch eases in quadratically up to `kWallSteep`
// so touching moderate wall clearance never spikes vertical tilt, while wider combat/boss views (`wish.down >= 34`) and higher-floor ledges still
// keep full distance and climb up to `kSteep` so both Link and high locked targets stay framed.
Follower::Pose Follower::climbed(const Wish& wish, double back) {
    constexpr double kLower = 0.80, kWallLower = 0.90;
    const double level = std::max(wish.away * std::cos(wish.down * kDegree), kLeast + 1);
    const double part_full = std::clamp((back - kLeast) / (level - kLeast), 0.0, 1.0);
    const double away_full = mix(kClose, wish.away, part_full * part_full);
    const double down_full = std::max(std::acos(std::clamp(back / away_full, 0.0, 1.0)) / kDegree, wish.down);
    const Pose full{away_full, down_full, wish.high * mix(kLower, 1.0, part_full)};
    const double wide = smooth(24, 34, wish.down);
    if (wide >= 1.0) return full;
    const double wall_least = std::min(kWallLeast, level);
    Pose steady = full;
    if (back >= wall_least && level > wall_least + 0.5) {
        const double part = std::clamp((back - wall_least) / (level - wall_least), 0.0, 1.0);
        const double t = 1.0 - part;
        const double down = std::max(mix(wish.down, std::max(kWallSteep, wish.down), t * t), wish.down);
        const double away = std::clamp(back / std::max(std::cos(down * kDegree), 0.1), kClose * 0.8, wish.away);
        steady = {away, down, wish.high * mix(kWallLower, 1.0, part)};
    } else {
        const double wall_close = std::min(wall_least / std::max(std::cos(std::max(kWallSteep, wish.down) * kDegree), 0.1), wish.away);
        const double part = std::clamp((back - kLeast) / std::max(wall_least - kLeast, 1.0), 0.0, 1.0);
        const double away = mix(kClose, wall_close, part * part);
        const double down = std::acos(std::clamp(back / away, 0.0, 1.0)) / kDegree;
        steady = {away, std::max(down, wish.down), wish.high * mix(kLower, kWallLower, part)};
    }
    return {mix(steady.away, full.away, wide), mix(steady.down, full.down, wide), mix(steady.high, full.high, wide)};
}

// So much of that there is, and less if it has to look over the edge of a higher floor. Only walls behind the eye count: side rays widen only while turning,
// and walking lookahead applies only when backing toward the camera so running forward or alongside a wall never lifts the view.
double Follower::room_behind(const EyeRooms& rooms, int here, double x, double y, const Wish& wish, double least, double most) const {
    constexpr double kOff = 3, kAside = 6, kFeet = 5;  // from the wall, and so much of him that edge may hide
    constexpr double kTurned = 5, kFurther = 18, kQuickFurther = 13;  // degrees to the next ray, and allowance for off-axis rays
    constexpr double kComes = 3.6, kQuick = 1.4;                    // quicker lookahead when turning swiftly toward a corner
    constexpr int kStaticRays = 2, kTurnRays = 6;                   // tight cone when not turning; wider ahead of active turns
    constexpr double kSoon = 4, kLater = 10, kSteps = 3;
    const double back_x = -std::sin(wish.turn * kDegree), back_y = std::cos(wish.turn * kDegree);
    double free = most + kOff;
    const bool is_quick = std::fabs(turns_) > kQuick;
    const int neg_rays = is_quick && turns_ < 0 ? 2 * kTurnRays : turns_ < -0.5 ? kTurnRays : kStaticRays;
    const int pos_rays = is_quick && turns_ > 0 ? 2 * kTurnRays : turns_ > 0.5 ? kTurnRays : kStaticRays;
    for (int ray = -neg_rays; ray <= pos_rays; ray++) {
        const double turn = (wish.turn + ray * kTurned) * kDegree, way_x = -std::sin(turn), way_y = std::cos(turn);
        const double usual = std::abs(ray) * (is_quick ? kQuickFurther : kFurther);
        const double more = is_quick && ray * turns_ > 0 ? std::min(ray * kTurned / turns_ * kComes, usual) : usual;
        for (const double aside : {-kAside, 0.0, kAside}) {
            const double from_x = x - back_y * aside, from_y = y + back_x * aside, longest = free - more;
            if ((ray != 0 && aside != 0) || longest <= 0 || !rooms.is_free(here, from_x, from_y)) continue;
            free = std::min(free, free_to(rooms, here, from_x, from_y, way_x, way_y, longest) + more);
        }
    }
    const double backing = walks_x_ * back_x + walks_y_ * back_y;
    if (backing > 0.3) {
        for (double steps = kSteps; steps < kLater; steps += kSteps) {
            const double there_x = x + walks_x_ * steps, there_y = y + walks_y_ * steps, more = std::clamp((steps - kSoon) / (kLater - kSoon), 0.0, 1.0) * (most - least);
            if (!rooms.is_free(here, there_x, there_y)) break;
            for (const double aside : {-kAside, 0.0, kAside}) {
                const double from_x = there_x - back_y * aside, from_y = there_y + back_x * aside;
                if (free > more && rooms.is_free(here, from_x, from_y)) free = std::min(free, free_to(rooms, here, from_x, from_y, back_x, back_y, free - more) + more);
            }
        }
    }
    double room = std::clamp(free - kOff, least, most), steep = 0;
    while (room > least && !can_see(rooms, here, x + back_x * room, y + back_y * room)) room -= 2;
    for (double far = 4; far < room; far += 2) steep = std::max(steep, (rooms.floor_at(x + back_x * far, y + back_y * far) - floor_ - kFeet) / far);
    const double needed = std::atan(steep) / kDegree;
    while (room > kLeast && climbed(wish, room).down < needed) room--;
    return std::max(room, steep > 0 ? kLeast : least);
}

// 0..1 obstruction of the sightline between `(eye_x, eye_y)` and `(from_x, from_y)` (Link or shoulder pivot).
double Follower::wall_obstruction(const EyeRooms& rooms, int here, double from_x, double from_y, double eye_x, double eye_y) const {
    const auto check_origin = [&](double ox, double oy) -> double {
        const double across = eye_x - ox, down = eye_y - oy, far = std::hypot(across, down);
        if (far < 4) return 0;
        const double dir_x = across / far, dir_y = down / far;
        const double side_x = -dir_y, side_y = dir_x;
        const auto ray_blocked = [&](double shift) {
            const double sx = ox + side_x * shift, sy = oy + side_y * shift;
            for (double way = 5; way <= far + 3; way += 2.5) {
                if (!rooms.is_free(here, sx + dir_x * way, sy + dir_y * way)) return true;
            }
            return false;
        };
        if (deep_in(rooms, here, eye_x, eye_y) > 0 || ray_blocked(0.0)) return 1.0;
        if (ray_blocked(-7.0) || ray_blocked(7.0)) return 1.0;
        return 0.0;
    };
    return std::max(check_origin(free_x_, free_y_), check_origin(from_x, from_y));
}

void Follower::look_for_place(const EyeRooms& rooms, int here, double his_x, double his_y, bool jumped) {
    constexpr double kNear = 28, kStep = 4, kTurns = 45;
    const auto is_free = [&](double x, double y) { return rooms.is_free(here, x, y); };
    if (is_free(his_x, his_y)) {
        free_x_ = his_x, free_y_ = his_y;
        return;
    }
    if (!jumped && is_free(free_x_, free_y_) && std::hypot(free_x_ - his_x, free_y_ - his_y) < kNear) return;
    for (double far = kStep; far <= kNear; far += kStep) {
        for (double turn = 0; turn < 360; turn += kTurns) {
            const double x = his_x + std::sin(turn * kDegree) * far, y = his_y - std::cos(turn * kDegree) * far;
            if (!is_free(x, y)) continue;
            free_x_ = x, free_y_ = y;
            return;
        }
    }
    free_x_ = his_x, free_y_ = his_y;
}

// The door that he goes through, and whether he still does. If he comes towards the eye there, it goes ahead of him, and the way is that of the door
// from the other side.
void Follower::look_for_door(const EyeRooms& rooms, double x, double y, const Wish& wish, double furthest) {
    constexpr double kNear = 60, kBeside = 14, kOutBeside = 7, kSoon = 5, kTurned = 50;  // kSoon: steps
    const bool asked = wish.door >= 0;
    if (asked) {
        for (const Door& door : rooms.doors()) {
            const bool across = door.across != 0;
            const int out = across ? door.across : door.down;
            const double turn = across ? (out > 0 ? 90 : 270) : out > 0 ? 180 : 0, face = (across ? door.x : door.y) + (out < 0 ? Door::kDeep : 0), exit = face + out * door.length();
            const double middle = (across ? door.y : door.x) + Door::kWide / 2, deep = out * ((across ? x : y) - face), apart = std::fabs(ways_apart(turn, wish.door));
            if ((apart > 1 && apart < 179) || std::fabs((across ? y : x) - middle) > kBeside || deep < -kNear || deep > door.length() + kNear) continue;
            passage_ = apart < 1 ? Passage{across, out, middle, face, exit, turn, door.vaulted, false} : Passage{across, -out, middle, exit, face, wish.door, door.vaulted, true};
            passes_ = true;
        }
    }
    if (!passes_) return;
    const double along = passage_.across ? x : y, past = passage_.out * (along - passage_.exit), before = passage_.out * (passage_.face - along);
    // Where he turns aside right behind it, the frame would be before him in a moment.
    // The last step through a vault draws him back into his lane. Predicting that step would let the eye climb inside the vault.
    const double aside = (passage_.across ? y : x) - passage_.middle + (past > 0 && !passage_.vaulted ? kSoon * (passage_.across ? walks_y_ : walks_x_) : 0);
    const bool is_beside = std::fabs(aside) > (past > 0 ? kOutBeside : kBeside + 4), is_turned = past > 0 && std::fabs(ways_apart(passage_.turn, wish.turn)) > kTurned;
    if (is_beside || is_turned || past > furthest || (!asked && before > 0)) passes_ = false;
}

Follower::Reach Follower::reach_to(const EyeRooms& rooms, int here, double x, double y) const {
    constexpr double kMost = 400, kNearer = 6;
    const double out_x = x > free_x_ ? 1 : -1, out_y = y > free_y_ ? 1 : -1;
    const double across = free_to(rooms, here, free_x_, free_y_, out_x, 0, kMost), down = free_to(rooms, here, free_x_, free_y_, 0, out_y, kMost);
    double near_x = across, near_y = down;
    for (double way = kTile; way < std::min(down, std::fabs(y - free_y_) + kTile); way += kTile) near_x = std::min(near_x, free_to(rooms, here, free_x_, free_y_ + out_y * way, out_x, 0, near_x));
    for (double way = kTile; way < std::min(across, std::fabs(x - free_x_) + kTile); way += kTile) near_y = std::min(near_y, free_to(rooms, here, free_x_ + out_x * way, free_y_, 0, out_y, near_y));
    const bool corner = near_x + kNearer < across && near_y + kNearer < down;
    return {corner ? near_x : across, corner ? near_y : down, corner};
}

// Around him are these walls. Only a wall over which the eye has gone gives way, each of the four for itself, while every wall at which one looks
// stands upright. As long as a wall leans it does not jump. When `allow_lean` is false, wall bounds are kept current while all walls stay rigid.
void Follower::lean_walls(const EyeRooms& rooms, int here, bool jumped, int passed, bool allow_lean) {
    constexpr double kMost = 400, kStep = 9, kBegins = 22, kSteepEnough = 36, kBesideIt = 9;
    const double sine = std::sin(eye_.turn * kDegree), cosine = std::cos(eye_.turn * kDegree), level = eye_.away * std::cos(eye_.down * kDegree);
    double eye_x = eye_.x - sine * level, eye_y = eye_.y + cosine * level;
    const double door = std::clamp(door_.at, 0.0, 1.0);
    bool is_east = eye_x > free_x_, is_south = eye_y > free_y_;
    if (rooms.is_free(here, free_x_, free_y_)) {
        const Leaning now = leaning_;
        Reach reach = reach_to(rooms, here, eye_x, eye_y);
        // One along whose face it looks would stand right before it, so it counts as between them already a little beside that.
        for (const double side : {-kBesideIt, kBesideIt}) {
            const double beside_x = eye_x + cosine * side, beside_y = eye_y + sine * side;
            const Reach beside = reach.corner ? reach : reach_to(rooms, here, beside_x, beside_y);
            if (reach.corner || !beside.corner) continue;
            reach = beside;
            eye_x = beside_x, eye_y = beside_y;
        }
        is_east = eye_x > free_x_, is_south = eye_y > free_y_;
        const auto place = [&](int side, double was, double at, double out, double far) {
            const double face = std::round((at + out * far) / kTile) * kTile;
            return std::max(now.sides[side], now.above[side]) > 0.02 && !jumped ? was + std::clamp(face - was, -kStep * passed, kStep * passed) : face;
        };
        leaning_.west = place(Leaning::kWest, now.west, free_x_, -1, is_east ? free_to(rooms, here, free_x_, free_y_, -1, 0, kMost) : reach.across);
        leaning_.north = place(Leaning::kNorth, now.north, free_y_, -1, is_south ? free_to(rooms, here, free_x_, free_y_, 0, -1, kMost) : reach.down);
        leaning_.east = place(Leaning::kEast, now.east, free_x_, 1, is_east ? reach.across : free_to(rooms, here, free_x_, free_y_, 1, 0, kMost));
        leaning_.south = place(Leaning::kSouth, now.south, free_y_, 1, is_south ? reach.down : free_to(rooms, here, free_x_, free_y_, 0, 1, kMost));
        leaning_.foot = rooms.foot_of(here);
        leaning_.corner = reach.corner;
    }
    leaning_.there = true;
    if (!allow_lean) {
        for (int side = 0; side < Leaning::kSides; side++) {
            lean_low_[side].go(0, 0.42, passed, jumped);
            leaning_.sides[side] = leaning_.above[side] = 0;
        }
        return;
    }
    double raw[Leaning::kSides] = {leaning_.west - eye_x, leaning_.north - eye_y, eye_x - leaning_.east, eye_y - leaning_.south};
    if (leaning_.corner) {
        const int across_side = is_east ? Leaning::kEast : Leaning::kWest, down_side = is_south ? Leaning::kSouth : Leaning::kNorth;
        const double both = std::min(raw[across_side], raw[down_side]);
        raw[across_side] = raw[down_side] = both;
    }
    const double steep = smooth(kBegins, kSteepEnough, eye_.down), open_door = 1 - smooth(0.6, 0.95, door), open_eye = 1 - smooth(0.5, 0.95, door);
    double need_low[Leaning::kSides] = {}, need_above[Leaning::kSides] = {};
    lean_for_eye(rooms, here, need_low, need_above);
    const double eps = 1e-3;
    for (int side = 0; side < Leaning::kSides; side++) {
        const double beyond = raw[side];
        const double target = smooth(0, 9, beyond) * steep * open_door;
        lean_low_[side].go(target, 0.42, passed, jumped);
        if (target <= 0 && lean_low_[side].at < eps && std::fabs(lean_low_[side].speed) < eps) lean_low_[side].at = lean_low_[side].speed = 0;
        const double floor_low = need_low[side] * open_eye;
        leaning_.sides[side] = std::clamp(std::max(lean_low_[side].at, floor_low), 0.0, 1.0);
        const double floor_above = std::max(leaning_.sides[side], need_above[side] * open_eye);
        leaning_.above[side] = std::clamp(floor_above, 0.0, 1.0);
    }
}

// How far each wall has to lean at least, so that an eye that is behind its face is before it again, with all that its picture begins with
void Follower::lean_for_eye(const EyeRooms& rooms, int here, double (&low)[Leaning::kSides], double (&above)[Leaning::kSides]) const {
    constexpr double kAhead = 6, kEnough = 1;  // where the picture begins (TiltedCamera), and a little more than that
    const double sine = std::sin(eye_.turn * kDegree), cosine = std::cos(eye_.turn * kDegree), level = eye_.away * std::cos(eye_.down * kDegree);
    const double eye_x = eye_.x - sine * level, eye_y = eye_.y + cosine * level, up = eye_.z + eye_.away * std::sin(eye_.down * kDegree) - leaning_.foot;
    const double ahead = kAhead * std::cos(eye_.down * kDegree), aside = kAhead * std::tan(eye_.view / 2 * kDegree) * eye_.aspect;
    // In a wide room beside the narrow part where he is it may be further away than his walls, and is behind none.
    double deep = deep_in(rooms, here, eye_x, eye_y);
    for (const double side : {-aside, aside}) deep = std::max(deep, deep_in(rooms, here, eye_x + sine * ahead + cosine * side, eye_y - cosine * ahead + sine * side));
    if (deep <= 0 || up <= 0) return;
    const double fade = smooth(0, 3, deep);
    const auto past = [&](double beyond, double across, double down) {
        return beyond <= 0 ? 0.0 : beyond + std::max((sine * across - cosine * down) * ahead + std::fabs(cosine * across + sine * down) * aside, 0.0) + kEnough;
    };
    double p[Leaning::kSides] = {
        past(leaning_.west - eye_x, -1, 0),
        past(leaning_.north - eye_y, 0, -1),
        past(eye_x - leaning_.east, 1, 0),
        past(eye_y - leaning_.south, 0, 1),
    };
    if (leaning_.corner) {
        const int across_side = eye_x > free_x_ ? Leaning::kEast : Leaning::kWest, down_side = eye_y > free_y_ ? Leaning::kSouth : Leaning::kNorth;
        const double both = std::min(p[across_side], p[down_side]);
        p[across_side] = p[down_side] = both;
    }
    for (int side = 0; side < Leaning::kSides; side++) {
        if (p[side] <= 0) continue;
        low[side] = leaning_.needed_low(p[side], up) * fade;
        above[side] = leaning_.needed_above(p[side], up, low[side]) * fade;
    }
}

// Who goes into a door from the side is in it before the eye is behind him. It comes down in time to see him under the lintel all the same.
void Follower::look_under_lintel(double his, double level, double much) {
    constexpr double kChest = 12, kUnder = 8.4, kSoft = 18;  // under the lintel, from there
    const double at = passage_.out * his, eye = passage_.out * (passage_.across ? eye_.x : eye_.y) - level * std::max(std::cos((eye_.turn - passage_.turn) * kDegree), 0.3);
    const double whole = at - eye, below = at - std::max(eye, passage_.out * passage_.face);
    if (below <= 0 || whole <= 0) return;
    const double high = high_ + eye_.away * std::sin(eye_.down * kDegree), most = kChest + kUnder * whole / below;
    const double soft = std::clamp(high - kChest - kUnder, 0.1, kSoft), near = std::max(soft - std::fabs(high - most), 0.0) / soft;
    const double lower = std::min(high, most) - near * near * soft / 4;
    eye_.down = std::asin(std::clamp((mix(high, lower, much) - high_) / eye_.away, 0.0, 1.0)) / kDegree;
}

// From the same place it looks a little ahead of him where it is high over him, or one would see the least of where he goes. Whoever he holds on to is in the
// picture, too: he below in it, and the other one above. A face that talks with him is hardly above the middle, because the words may lie over that, and of
// himself his head is enough then.
void Follower::look_ahead(const Wish& wish, double climbs, bool jumped, int passed, double most_ahead, double head_high) {
    constexpr double kAhead = 4;
    const bool holds = wish.holds > 0;
    const double other_far = holds ? wish.holds : wish.talks, to_feet = holds ? 21 : 30, to_head = holds ? 19 : 7;  // the last two: degrees from the middle of the picture
    const double level = eye_.away * std::cos(eye_.down * kDegree), rises = eye_.away * std::sin(eye_.down * kDegree);
    double ahead = kAhead * climbs;
    if (other_far > 0) {
        const double high = high_ + rises, feet = std::atan2(high, level) / kDegree, other = std::atan2(high - head_high, level + other_far) / kDegree;
        const double down = std::max({std::min(std::atan2(rises, level + ahead) / kDegree, other + to_head), feet - to_feet, 1.0});
        ahead = std::clamp(rises / std::tan(down * kDegree) - level, 0.0, most_ahead);
    }
    looks_ahead_.go(ahead, 0.16, passed, jumped);
    eye_.x += std::sin(eye_.turn * kDegree) * looks_ahead_.at;
    eye_.y -= std::cos(eye_.turn * kDegree) * looks_ahead_.at;
    eye_.away = std::hypot(level + looks_ahead_.at, rises);
    eye_.down = std::atan2(rises, level + looks_ahead_.at) / kDegree;
}

// Who looks from above has the room in the picture and little of what is around it, as today's view does: the eye looks at a place that is further away from the walls
// than he is, as long as he stays well in the picture himself.
void Follower::look_into_room(const EyeRooms& rooms, int here, const Wish& wish, double much, bool jumped, int passed) {
    constexpr double kBefore = 60, kBehind = 28, kBeside = 80;       // from that place to the wall where it looks, to the one behind it and to the others
    constexpr double kMostBefore = 40, kMostBehind = 60, kMostBeside = 60;  // so far before him it is at most, behind him or beside him
    const double sine = std::sin(wish.turn * kDegree), cosine = std::cos(wish.turn * kDegree);
    double ahead = 0, beside = 0;
    if (much > 0) {
        const auto reach = [&](double across, double down) {
            const double along = across * sine - down * cosine, aside = std::fabs(across * cosine + down * sine);
            return along * (along > 0 ? kBefore : -kBehind) + aside * kBeside;
        };
        const auto pull = [&](double across, double down) {
            const double less = reach(-across, -down), more = reach(across, down);
            const double before = free_to(rooms, here, free_x_, free_y_, -across, -down, less + more) - less, after = free_to(rooms, here, free_x_, free_y_, across, down, less + more) - more;
            if (before + after < 0) return (after - before) / 2;  // There is no room for both.
            return before < 0 ? -before : after < 0 ? after : 0;
        };
        const double to_x = pull(1, 0), to_y = pull(0, 1);
        ahead = std::clamp(to_x * sine - to_y * cosine, -kMostBehind, kMostBefore) * much;
        beside = std::clamp(to_x * cosine + to_y * sine, -kMostBeside, kMostBeside) * much;
    }
    into_ahead_.go(ahead, 0.2, passed, jumped);
    into_beside_.go(beside, 0.2, passed, jumped);
}

void Follower::follow_inside(const EyeRooms& rooms, int here, double his_x, double his_y, const Wish& wish, bool jumped, int passed) {
    constexpr double kAbove = 40, kFromAbove = 52;  // degrees down
    constexpr double kBeside = 20, kReaches = 2 * kBeside, kApproach = 28, kAligned = 40, kSideways = 75, kOut = 2, kThrough = 21.5, kOverIt = 26;  // the last two: how high it is
    const double sine = std::sin(wish.turn * kDegree), cosine = std::cos(wish.turn * kDegree);
    look_for_place(rooms, here, his_x, his_y, jumped);
    const double above = smooth(kAbove, kFromAbove, wish.down);
    const double wide = smooth(24, 34, wish.down);
    // Close over-the-shoulder framing stays active through manual vertical tilt and Z-lock, yielding only to explicit puzzle overviews.
    const bool puzzle_overview = wish.holds <= 0 && wish.down >= 48.0 && wish.away >= 115.0;
    const bool is_shoulder = !puzzle_overview;
    ShoulderPose sh{};
    if (is_shoulder) sh = shoulder_pose(wish, jumped, passed);
    else {
        lock_blend_ = 0;
        last_sh_sign_ = 0;
        ledge_pitch_.go(0.0, 1, passed, true);
    }
    // It goes around a point that is not so near to a wall beside him, and in the middle between two.
    const double level = std::max(wish.away * std::cos(wish.down * kDegree), kLeast + 1);
    const double sh_cos_d = is_shoulder ? std::max(std::cos(sh.down * kDegree), 0.1) : 1.0;
    const double sh_nominal_level = is_shoulder ? sh.away * sh_cos_d : level;
    const double sh_min_away = is_shoulder ? std::min(17.5, sh.away) : 17.5;
    const double sh_min_level = sh_min_away * sh_cos_d;
    ShoulderSpace sh_now{0, level};
    double sh_pred_back = sh_nominal_level;
    const bool walking = std::hypot(walks_x_, walks_y_) > 0.25;
    if (is_shoulder) {
        const int sh_sign = sh.right >= 0 ? 1 : -1;
        const bool flipped = !jumped && last_sh_sign_ != 0 && sh_sign != last_sh_sign_;
        last_sh_sign_ = sh_sign;
        // Early turn lookahead (4-6 frames ahead of stick velocity): ease shoulder toward center first (no swap), then shorten arm smoothly (~100-130 ms in, ~250-300 ms out).
        sh_now = shoulder_space_inside(rooms, here, wish.turn, sh.right, sh_nominal_level, sh_min_level);
        double pred_aside = sh_now.aside;
        sh_pred_back = sh_now.back;
        if (std::fabs(turns_) > 0.15) {
            for (const double lead : {2.0, 4.0, 6.0}) {
                const double lead_turn = wish.turn + std::clamp(turns_ * lead, -28.0, 28.0);
                const ShoulderSpace fut = shoulder_space_inside(rooms, here, lead_turn, sh.right, sh_nominal_level, sh_min_level);
                if (std::fabs(fut.aside - sh.right) > std::fabs(pred_aside - sh.right)) pred_aside = fut.aside;
                const double back_w = lead <= 4.0 ? 1.0 : 0.5;
                sh_pred_back = std::min(sh_pred_back, mix(sh_nominal_level, fut.back, back_w));
            }
        }
        const bool crossing = aside_.at * sh.right < -0.5;
        const bool aside_in = !crossing && std::fabs(pred_aside - sh.right) > std::fabs(aside_.at - sh.right) + 0.25;
        if (jumped || flipped || crossing || door_.at > 0.5) aside_hold_ = 0;
        else if (aside_in) aside_hold_ = 6;
        else if (std::fabs(pred_aside - sh.right) < std::fabs(aside_.at - sh.right) - 0.25) aside_hold_ = std::max(aside_hold_ - passed * (walking ? 1.5 : 1.0), 0.0);
        const double prev_aside = aside_.at;
        const double target_aside = jumped || aside_in || aside_hold_ <= 0 ? pred_aside : aside_.at;
        aside_.go(target_aside, aside_in ? 0.44 : 0.15, passed, jumped);
        // Immediate pivot safety clamp ONLY against the wall directly beside Link (never snapping across center or from a distant arm corner).
        constexpr double kPivotPad = 3.5;
        const double pivot_r = free_to(rooms, here, free_x_, free_y_, cosine, sine, std::fabs(sh.right) + kPivotPad + 4.0) - kPivotPad;
        const double pivot_l = free_to(rooms, here, free_x_, free_y_, -cosine, -sine, std::fabs(sh.right) + kPivotPad + 4.0) - kPivotPad;
        if (aside_.at > std::max(pivot_r, 0.0)) aside_.at = std::max(pivot_r, 0.0), aside_.speed = std::min(aside_.speed, 0.0);
        if (aside_.at < -std::max(pivot_l, 0.0)) aside_.at = -std::max(pivot_l, 0.0), aside_.speed = std::max(aside_.speed, 0.0);
        if (!jumped) {
            const double max_da = 1.35 * std::max(passed, 1);
            aside_.at = std::clamp(aside_.at, prev_aside - max_da, prev_aside + max_da);
        }
    } else {
        aside_hold_ = 0;
        double left = free_to(rooms, here, free_x_, free_y_, -cosine, -sine, kReaches), right = free_to(rooms, here, free_x_, free_y_, cosine, sine, kReaches);
        // What stands beside its own way to him is nearer to it, and would be a third of the picture. So it stays further away from that.
        constexpr double kPast = 25, kFurthest = 22;
        const bool turning_now = std::fabs(turns_) > 0.15 && std::hypot(walks_x_, walks_y_) < 0.2;
        const double aside_reach = std::min(level, std::max(back_.at, kWallLeast));
        for (const double part : {0.35, 0.7, 1.0}) {
            const double by_x = free_x_ - sine * part * aside_reach, by_y = free_y_ + cosine * part * aside_reach;
            if (!rooms.is_free(here, by_x, by_y)) break;
            left = std::min(left, free_to(rooms, here, by_x, by_y, -cosine, -sine, kReaches + kPast) - kPast);
            right = std::min(right, free_to(rooms, here, by_x, by_y, cosine, sine, kReaches + kPast) - kPast);
        }
        const double least = std::min(kBeside - left, kFurthest), most = std::max(right - kBeside, -kFurthest);
        aside_.go(least < most ? std::clamp(0.0, least, most) : (least + most) / 2, turning_now ? 0.05 : 0.08, passed, jumped);
    }
    // For tight over-the-shoulder, anchor directly on original player origin (no walking lead) + shoulder offset so walking never throws Link off-centre.
    const double base_x = is_shoulder ? his_x : x_, base_y = is_shoulder ? his_y : y_;
    double x = base_x + cosine * aside_.at, y = base_y + sine * aside_.at;
    look_into_room(rooms, here, wish, is_shoulder ? 0.0 : above, jumped, passed);
    // Visibility strictly behind the eye; hold height briefly after a wall behind clears in ordinary low views so obstacles do not bounce the view.
    // Wide combat, Z-lock, and overview requests bypass the hold and always honour `floor_least` so hero and high locked targets stay framed.
    const double min_back = mix(std::min(kWallLeast, level), std::min(kLeast, level), wide);
    const double floor_least = mix(min_back, level, above);
    const bool is_free = rooms.is_free(here, x, y), sees_him = can_see(rooms, here, x - sine * back_.at, y + cosine * back_.at);
    const double probe_x = is_free ? x : free_x_ + cosine * aside_.at, probe_y = is_free ? y : free_y_ + sine * aside_.at;
    Pose pose{wish.away, wish.down, wish.high};
    if (is_shoulder) {
        const double sh_level = sh_nominal_level;
        // Measure actual immediate ray clearance behind the current smoothed pivot `(probe_x, probe_y)` for the safety clamp.
        constexpr double kHardAside = 4.5, kHardPad = 3.5;
        double hard_arm = sh_level + kHardPad;
        for (const double aside_ray : {-kHardAside, 0.0, kHardAside}) {
            const double rx = probe_x + cosine * aside_ray, ry = probe_y + sine * aside_ray;
            if (rooms.is_free(here, rx, ry)) hard_arm = std::min(hard_arm, free_to(rooms, here, rx, ry, -sine, cosine, hard_arm));
            else if (aside_ray == 0.0) hard_arm = 0.0;
        }
        double hard_back = std::clamp(hard_arm - kHardPad, sh_min_level, sh_level);
        while (hard_back > sh_min_level && !can_see(rooms, here, probe_x - sine * hard_back, probe_y + cosine * hard_back)) hard_back -= 1.5;
        hard_back = std::max(hard_back, sh_min_level);
        const double behind = std::min(sh_pred_back, hard_back);
        // Measure walkable higher-floor ledges strictly within shoulder reach (stopping at solid walls).
        // Apply only a smooth pitch lift rather than switching to wide overview distance.
        double ledge_extra = 0.0;
        {
            constexpr double kFeet = 5.0;
            double steep = 0.0;
            for (double far = 4.0; far < sh_level; far += 2.0) {
                const double px = free_x_ - sine * far, py = free_y_ + cosine * far;
                if (!rooms.is_free(here, px, py)) break;
                steep = std::max(steep, (rooms.floor_at(px, py) - floor_ - kFeet) / far);
            }
            if (steep > 0.0) {
                const double need = std::atan(steep) / kDegree;
                ledge_extra = std::clamp(need - sh.down, 0.0, 43.0);
            }
        }
        ledge_pitch_.go(ledge_extra, ledge_extra > ledge_pitch_.at ? 0.22 : 0.10, passed, jumped);
        if (ledge_extra <= 0.0 && ledge_pitch_.at < 0.05 && std::fabs(ledge_pitch_.speed) < 0.05) ledge_pitch_.at = ledge_pitch_.speed = 0.0;
        const double wanted = behind;
        const bool back_in = wanted < back_.at - 0.5;
        if (jumped || door_.at > 0.5) back_hold_ = 0;
        else if (back_in) back_hold_ = 6;
        else if (wanted > back_.at + 0.5) back_hold_ = std::max(back_hold_ - passed * (walking ? 1.5 : 1.0), 0.0);
        const double target_back = jumped || back_in || back_hold_ <= 0 ? wanted : back_.at;
        // Smooth ~100-130 ms compression (0.36) and ~250-300 ms release (0.14); immediate safety clamp only against actual current wall `hard_back`.
        back_.go(target_back, target_back < back_.at ? 0.36 : 0.14, passed, jumped);
        if (back_.at > hard_back) back_.at = hard_back, back_.speed = std::min(back_.speed, 0.0);
        // Eye-plane safety guard: if either near-plane side edge at the actual eye still pokes into a side wall or a wall cuts between eye and Link,
        // nudge laterally ONLY the minimal pixels needed to keep the lens inside the room (eliminates wall-through-hero & side-wall black holes without snapping).
        if (door_.at < 0.25) {
            constexpr double kEyeSide = 6.5, kMaxNudge = 6.5;
            const double ex = x - sine * back_.at, ey = y + cosine * back_.at;
            const bool left_bad = !rooms.is_free(here, ex - cosine * kEyeSide, ey - sine * kEyeSide);
            const bool right_bad = !rooms.is_free(here, ex + cosine * kEyeSide, ey + sine * kEyeSide);
            const bool mid_bad = !rooms.is_free(here, ex, ey) || !can_see(rooms, here, ex, ey);
            if (left_bad || right_bad || mid_bad) {
                const double dir = left_bad && !right_bad ? 1.0 : right_bad && !left_bad ? -1.0 : (aside_.at > 0 ? -1.0 : 1.0);
                double best_nudge = 0;
                for (double n = 1.0; n <= kMaxNudge; n += 1.0) {
                    const double nx = ex + cosine * dir * n, ny = ey + sine * dir * n;
                    if (rooms.is_free(here, nx, ny) && rooms.is_free(here, nx - cosine * kEyeSide, ny - sine * kEyeSide) &&
                        rooms.is_free(here, nx + cosine * kEyeSide, ny + sine * kEyeSide) && can_see(rooms, here, nx, ny)) {
                        best_nudge = dir * n;
                        break;
                    }
                }
                if (best_nudge == 0 && (mid_bad || left_bad || right_bad)) {
                    for (double n = 1.0; n <= kMaxNudge; n += 1.0) {
                        const double nx = ex + cosine * dir * n, ny = ey + sine * dir * n;
                        if (rooms.is_free(here, nx, ny) && can_see(rooms, here, nx, ny)) {
                            best_nudge = dir * n;
                            break;
                        }
                    }
                }
                if (best_nudge != 0) {
                    // Always slew-limit lateral eye nudges so a corner crossing never causes a single-frame sideways jump;
                    // 6-frame lookahead pre-steers early, and hard_back + lean_walls guard immediate wall clearance.
                    const double step_limit = 1.35 * std::max(passed, 1);
                    const double applied = std::clamp(best_nudge, -step_limit, step_limit);
                    const double new_aside = aside_.at + applied;
                    const double p_nx = base_x + cosine * new_aside, p_ny = base_y + sine * new_aside;
                    if (rooms.is_free(here, p_nx, p_ny)) {
                        aside_.at = new_aside;
                        aside_.speed = 0;
                        x = p_nx;
                        y = p_ny;
                    }
                }
            }
        }
        const double max_down = ledge_pitch_.at > 0.05 ? 56.0 : 50.0;
        const double use_down = std::clamp(sh.down + ledge_pitch_.at, 1.0, max_down);
        const double use_cos_d = std::max(std::cos(use_down * kDegree), 0.1);
        pose = {std::clamp(back_.at / use_cos_d, sh_min_away, sh.away), use_down, sh.high};
    } else {
        const double room = room_behind(rooms, here, probe_x, probe_y, wish, floor_least, level);
        back_hold_ = 0;
        const double held_back = std::max(back_.at, floor_least);
        const double target_back = jumped || room < back_.at ? room : held_back;
        const double release_speed = 0.16;
        const double compress_speed = !sees_him ? 0.45 : std::fabs(turns_) > 2.0 ? 0.26 : 0.095;
        const double back_speed = target_back > back_.at ? release_speed : target_back < back_.at ? compress_speed : 0.14;
        back_.go(target_back, back_speed, passed, jumped);
        pose = climbed(wish, back_.at);
    }
    // Through a door. When he has come out of it the eye waits in its frame, until he is as far away as he usually is.
    look_for_door(rooms, his_x, his_y, wish, level);
    const double along = passage_.across ? x_ : y_, past = passage_.out * (along - passage_.exit), before = passage_.out * (passage_.face - along), off = ways_apart(wish.turn, passage_.turn);
    const double part = !passes_ ? 0 : 1 - smooth(0, kApproach, before), into = smooth(0, level, past);
    const bool vault = passage_.vaulted;
    const double speed = vault && past > 0 ? 0.13 : passage_.towards && passes_ ? 0.24 : mix(0.16, 0.26, smooth(0, 24, -before));
    door_.go(part * (1 - smooth(kAligned, kSideways, std::fabs(off))), speed, passed, jumped);
    const double door = std::clamp(door_.at, 0.0, 1.0);
    const double beside = std::fabs((passage_.across ? his_y : his_x) - passage_.middle), out = std::max(smooth(0, 14, past), past > -6 ? smooth(1, 8, beside) : 0);
    way_there_ = {passage_.across ? (passage_.face + passage_.exit) / 2 : passage_.middle, passage_.across ? passage_.middle : (passage_.face + passage_.exit) / 2, passage_.across, door, out, passage_.exit, passage_.out};
    eye_.turn = wish.turn + (std::fabs(off) < kSideways || (vault && past > 0) ? off * door : 0);
    // Keep the frame still while he takes the first steps. As he nears the other side the eye follows him under the vault.
    // The blend ends before the ordinary retreat from the exit begins. The same curve runs backwards if he comes towards us.
    const double outside = 62 + std::clamp(-before, 0.0, 12.0);
    const double forward = mix(outside, 49, smooth(12, 82, -before));
    const double back_in_gate = vault ? mix(forward, wish.away, smooth(54, 124, past)) : std::clamp(past + kOut, kInDoor, wish.away);
    const double rises = vault ? smooth(48, 98, past) : into;
    eye_.down = mix(pose.down, mix(vault ? 4 : kDoorDown, wish.down, rises), door);
    eye_.away = mix(pose.away, back_in_gate, door);
    eye_.x = passage_.across ? mix(x, x_, door) : mix(x, passage_.middle, door);
    eye_.y = passage_.across ? mix(y, passage_.middle, door) : mix(y, y_, door);
    high_ = mix(pose.high, mix(vault ? 19 : kDoorHigh, wish.high, rises), door);
    eye_.x += (into_ahead_.at * sine + into_beside_.at * cosine) * (1 - door);
    eye_.y += (into_beside_.at * sine - into_ahead_.at * cosine) * (1 - door);
    if (passes_ && !vault) look_under_lintel(passage_.across ? his_x : his_y, eye_.away * std::cos(eye_.down * kDegree), 1 - smooth(0, 14, past));
    eye_.z = floor_ + high_;
    const double back = eye_.away * std::cos(eye_.down * kDegree), turned = eye_.turn * kDegree;
    const double fwd_x = std::sin(turned), fwd_y = -std::cos(turned);
    const double eye_x = eye_.x - fwd_x * back, eye_y = eye_.y - fwd_y * back;
    if (is_shoulder) {
        const double open_door = 1 - smooth(0.35, 0.80, door);
        const bool eye_clips_wall = deep_in(rooms, here, eye_x, eye_y) > 0 ||
            deep_in(rooms, here, eye_x - cosine * 6.0, eye_y - sine * 6.0) > 1 ||
            deep_in(rooms, here, eye_x + cosine * 6.0, eye_y + sine * 6.0) > 1;
        // Only when the eye or its near-plane edges still sit behind a corner wall at sh_min_away, let that wall yield minimally so
        // Scene::is_before never culls a side wall into a black hole; when the eye is clear inside the room keep all walls rigid while keeping wall bounds current.
        lean_walls(rooms, here, jumped, passed, eye_clips_wall);
        const double want_cut = wall_obstruction(rooms, here, x, y, eye_x, eye_y) * open_door;
        if (jumped) {
            cut_much_ = want_cut;
            cut_hold_ = want_cut > 0.05 ? 24 : 0;
        } else if (want_cut > cut_much_ + 0.01) {
            cut_hold_ = 28;
            cut_much_ += (want_cut - cut_much_) * eased(0.45, passed);
        } else if (want_cut > 0.05) {
            cut_hold_ = std::max(cut_hold_, 18.0);
            cut_much_ += (want_cut - cut_much_) * eased(0.18, passed);
        } else {
            cut_hold_ = std::max(cut_hold_ - passed * (walking ? 1.5 : 1.0), 0.0);
            if (cut_hold_ <= 0 || door > 0.5) cut_much_ += (0 - cut_much_) * eased(door > 0.5 ? 0.35 : 0.09, passed);
        }
        if (cut_much_ < 0.002 && want_cut <= 0.001) cut_much_ = 0;
        leaning_.cut_much = cut_much_;
    } else {
        lean_walls(rooms, here, jumped, passed);
        cut_hold_ = 0;
        cut_much_ = jumped ? 0 : cut_much_ * (1 - eased(0.25, passed));
        if (cut_much_ < 0.002) cut_much_ = 0;
        leaning_.cut_much = cut_much_;
    }
    const double over = smooth(vault ? 35 : kThrough, vault ? 41 : kOverIt, high_ + eye_.away * std::sin(eye_.down * kDegree)) * smooth(1, 5, deep_in(rooms, here, eye_x, eye_y));
    in_wall_ += (over * smooth(0.03, 0.3, door) - in_wall_) * (jumped ? 1 : eased(0.3, passed));
    way_.go(eye_.away, 1, passed, true);
    more_.go(eye_.down - wish.down, 1, passed, true);
    const double climbs_ahead = is_shoulder ? 0.0 : (1 - smooth(kLeast, level, back_.at)) * (1 - door);
    const double most_ahead = is_shoulder ? (sh.locked ? 8.0 : 14.0) : 64.0;
    look_ahead(wish, climbs_ahead, jumped, passed, most_ahead, 26.0);
    // Separate tight shoulder pose from Dodge inputs using original wish geometry so gameplay paths stay identical while avoiding shoulder-offset dodge drift.
    dodge_own_ = is_shoulder;
    if (dodge_own_) {
        constexpr double kChest = 12;
        const double orig_level = std::max(wish.away * std::cos(wish.down * kDegree), 1.0);
        const double orig_high = wish.high + wish.away * std::sin(wish.down * kDegree);
        dodge_away_ = orig_level;
        dodge_rises_ = (orig_high - kChest) / orig_level;
    }
}

// --- Both ------------------------------------------------------------------------------------------------------------

void Follower::see_everything(const EyeRooms& rooms) {
    constexpr double kAround = 48;
    const EyeRooms::Edges all = rooms.edges();
    eye_.west = all.left - kAround;
    eye_.north = all.top - kAround;
    eye_.east = all.right + kAround;
    eye_.south = all.bottom + kAround;
}

Dodging::Walk Follower::walk() const {
    if (dodge_own_) return {his_x_, his_y_, floor_, walks_x_, walks_y_, eye_.turn, dodge_away_, dodge_rises_};
    constexpr double kChest = 12;
    const double turn = eye_.turn * kDegree, level = eye_.away * std::cos(eye_.down * kDegree), high = eye_.z + eye_.away * std::sin(eye_.down * kDegree);
    const double away = std::hypot(eye_.x - std::sin(turn) * level - his_x_, eye_.y + std::cos(turn) * level - his_y_);
    return {his_x_, his_y_, floor_, walks_x_, walks_y_, eye_.turn, away, (high - floor_ - kChest) / std::max(away, 1.0)};
}

void Follower::update(const EyeRooms& rooms, double his_x, double his_y, double floor, const Wish& wish, double aspect, bool jumped, int passed) {
    // It follows him a little late, and no jolt of his shakes it. Where he walks it looks a little ahead, or one would see the least of where he goes.
    constexpr double kLate = 0.2, kLost = 48, kAhead = 9, kMost = 15, kTurns = 0.06, kWalks = 0.3;
    const int here = rooms.room_at(his_x, his_y);
    const bool is_inside = here != EyeRooms::kNone && rooms.is_closed(here) && !wish.through;
    // Whoever has fallen into a pit is put back somewhere else in the same room.
    jumped = jumped || begins_ || is_inside != was_inside_ || std::hypot(his_x - x_, his_y - y_) > kLost;
    begins_ = false;
    was_inside_ = is_inside;
    const double across = his_x - his_x_, down = his_y - his_y_, far = std::hypot(across, down) * kAhead / std::max(passed, 1);
    const bool walks = far > 0 && far < 3 * kMost;
    const double some = walks ? std::min(far, kMost) / std::hypot(across, down) * (1 - std::clamp(door_.at, 0.0, 1.0)) : 0;
    his_x_ = his_x, his_y_ = his_y;
    walks_x_ += ((walks ? across / std::max(passed, 1) : 0) - walks_x_) * eased(kWalks, passed);
    walks_y_ += ((walks ? down / std::max(passed, 1) : 0) - walks_y_) * eased(kWalks, passed);
    turns_ = jumped ? 0 : turns_ + (ways_apart(turned_, wish.turn) / std::max(passed, 1) - turns_) * eased(0.4, passed);
    turned_ = wish.turn;
    double ahead_to_x = across * some, ahead_to_y = down * some;
    if (is_inside && (ahead_to_x != 0 || ahead_to_y != 0)) {
        const double aim = std::hypot(ahead_to_x, ahead_to_y), clear = std::max(free_to(rooms, here, his_x, his_y, ahead_to_x / aim, ahead_to_y / aim, aim + 4) - 4, 0.0);
        if (clear < aim) ahead_to_x *= clear / aim, ahead_to_y *= clear / aim;
    }
    ahead_x_ = jumped ? 0 : ahead_x_ + (ahead_to_x - ahead_x_) * eased(kTurns, passed);
    ahead_y_ = jumped ? 0 : ahead_y_ + (ahead_to_y - ahead_y_) * eased(kTurns, passed);
    x_ = jumped ? his_x : x_ + (his_x + ahead_x_ - x_) * eased(kLate, passed);
    y_ = jumped ? his_y : y_ + (his_y + ahead_y_ - y_) * eased(kLate, passed);
    floor_ = jumped ? floor : floor_ + (floor - floor_) * eased(0.18, passed);
    eye_.view = wish.view;
    eye_.aspect = aspect;
    if (is_inside) follow_inside(rooms, here, his_x, his_y, wish, jumped, passed);
    else follow_outside(rooms, wish, jumped, passed);
    eye_.z = floor_ + high_;
    see_everything(rooms);
}

}  // namespace beyond
