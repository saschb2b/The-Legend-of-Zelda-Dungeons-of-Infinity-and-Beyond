// A hero of our own (view/hero_body.h, view/hero_motion.h): his file has a movement for everything that the game's hero does, and where the game shows the blade
// in a blow, his is.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "tests/files.h"
#include "system_checks.h"
#include "view/hero_face.h"
#include "view/hero_motion.h"
#include "view/turn.h"

using namespace beyond;

namespace {

constexpr double kDegrees = 180 / 3.14159265358979;

HeroBody read_hero(const std::string& name) {
    const std::vector<uint8_t> file = read_file(std::string(BEYOND_CHECKOUT) + "/game/models/heroes/" + name + ".glb");
    HeroBody body;
    std::string error;
    check(body.read({file.data(), file.size()}, error), name + " can be read: " + error);
    std::vector<uint8_t> half(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(file.size() / 2));
    HeroBody none;
    check(!none.read({half.data(), half.size()}, error) && none.bones.empty(), "and half of the file is none");
    return body;
}

struct Place {
    double x, y, z;
};
Place moved(const std::vector<float>& rows, size_t bone, const float (&at)[3]) {
    const float* const row = &rows[12 * bone];
    const auto one = [&](size_t k) { return static_cast<double>(row[4 * k] * at[0] + row[4 * k + 1] * at[1] + row[4 * k + 2] * at[2] + row[4 * k + 3]); };
    return {one(0), one(1), one(2)};
}

// The end of what hangs on a bone, as far as it can be from the joint
void find_tip(const HeroBody& body, size_t bone, float (&tip)[3]) {
    double far = -1;
    for (const Corner& corner : body.corners) {
        if ((corner.colour & 63) != bone || (corner.colour >> 16) != 0) continue;
        const double away = std::hypot(corner.x - body.bones[bone].at[0], corner.y - body.bones[bone].at[1], corner.z - body.bones[bone].at[2]);
        if (away <= far) continue;
        far = away;
        tip[0] = corner.x, tip[1] = corner.y, tip[2] = corner.z;
    }
}

double apart(double a, double b) { return std::fabs(a - b - 360 * std::round((a - b) / 360)); }

void test_movements(const HeroBody& body) {
    check(body.bones.size() <= HeroBody::kMostBones, "he has no more bones than the shader has room for");
    for (int act = 0; act < HeroMoment::kActs; act++) {
        const std::string name = HeroMotion::name_of(static_cast<HeroMoment::Act>(act));
        const bool has_each = body.movement(name + "_up") && body.movement(name + "_down") && body.movement(name + "_left") && body.movement(name + "_right");
        check(body.movement(name) || has_each, "he has the movement " + name + ", or one for each way");
    }
    check(body.movement("carry") && body.movement("blow_right"), "and those that one of the game's drawings hides in another one");
    check(body.movement("guard") && body.movement("guard_side") && body.bone("shield") >= 0, "and both ways of holding a shield");
    std::vector<float> rows;
    body.bend(body.at_rest(), rows, {});
    double most = 0;
    for (size_t i = 0; i < rows.size(); i++) most = std::max(most, std::fabs(rows[i] - (i % 12 == 0 || i % 12 == 5 || i % 12 == 10 ? 1.0 : 0.0)));
    check(most < 1e-3, "at rest no bone moves anything");
}

// Where the shader has a place that hangs on some bones, by the same steps (hero_shaders.h)
Place wrapped(const std::vector<float>& turns, const std::vector<std::pair<size_t, double>>& on, const float (&at)[3]) {
    double q[4] = {}, d[4] = {};
    for (const auto& [bone, much] : on) {
        for (size_t k = 0; k < 4; k++) q[k] += much * static_cast<double>(turns[8 * bone + k]), d[k] += much * static_cast<double>(turns[8 * bone + 4 + k]);
    }
    const double size = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (size_t k = 0; k < 4; k++) q[k] /= size, d[k] /= size;
    const auto cross = [&](const Place& b) { return Place{q[1] * b.z - q[2] * b.y, q[2] * b.x - q[0] * b.z, q[0] * b.y - q[1] * b.x}; };
    const Place p{at[0], at[1], at[2]}, one = cross(p), two = cross({one.x + q[3] * p.x + d[0], one.y + q[3] * p.y + d[1], one.z + q[3] * p.z + d[2]});
    return {p.x + 2 * (two.x + q[3] * d[0] - d[3] * q[0]), p.y + 2 * (two.y + q[3] * d[1] - d[3] * q[1]), p.z + 2 * (two.z + q[3] * d[2] - d[3] * q[2])};
}

// Seen from the side he shows more of his face than there would be, but he does not look at us while he runs somewhere else (HeroFigure::face).
void test_shares(const HeroBody& body) {
    for (const HeroBody::Share& side : body.shares) check(side.goes < side.stands && side.stands <= 0.4f, "he looks where he goes, and standing he turns less than half the way to us");
}

// What slides in his face when one sees it from the side (HeroFigure::slid)
void test_aside(const HeroBody& body) {
    const HeroBody::Movement* const aside = body.movement("aside");
    check(aside, "his file says what slides in his face when one sees it from the side");
    const auto way = [&](const char* name) {
        const int bone = body.bone(name);
        const auto moves = std::count_if(body.movements.begin(), body.movements.end(), [&](const auto& movement) {
            return std::any_of(movement.tracks.begin(), movement.tracks.end(), [&](const auto& track) { return track.bone == bone; });
        });
        check(moves == 1, std::string("and nothing else moves his ") + name);
        check(bone >= 0 && body.bones[static_cast<size_t>(bone)].parent == body.bone("head"), std::string("his ") + name + " go with his head");
        const auto track = std::find_if(aside->tracks.begin(), aside->tracks.end(), [&](const auto& one) { return one.bone == bone && one.what == HeroBody::Movement::Track::kAt; });
        return track == aside->tracks.end() ? 0.0f : track->numbers.back() - track->numbers[2];
    };
    const float eyes = aside ? way("eyes") : 0, nose = aside ? way("nose") : 0;
    check(eyes < -0.2f && eyes > -0.6f, "his eyes go back: " + std::to_string(eyes));
    check(nose > 0.1f && nose < 0.4f, "and his nose comes forward: " + std::to_string(nose));
}

// A blade is smaller while it is put away, and the flame on her wick never keeps its size. Once only the last of them got to the shader, and the blade came out below its sheath.
void test_sizes(const HeroBody& body) {
    HeroPose pose = body.at_rest();
    const int blade = body.bone("knife"), flame = body.bone("flame"), crown = body.bone("crown");
    check(blade >= 0 && flame >= 0 && crown >= 0, "she has a blade, a flame and a crown");
    if (blade < 0 || flame < 0 || crown < 0) return;
    pose.bones[static_cast<size_t>(crown)].size = 1.9f;
    pose.bones[static_cast<size_t>(blade)].size = 0.8f, pose.bones[static_cast<size_t>(flame)].size = 1.3f;
    std::vector<float> turns;
    const HeroBody::Sizes sizes = body.turns(pose, {}, turns);
    const auto more = [&](int bone) {
        const auto one = std::find_if(sizes.grown.begin(), sizes.grown.end(), [&](const auto& grown) { return grown.bone == bone; });
        return one == sizes.grown.end() ? 0.0f : one->more;
    };
    check(std::fabs(more(blade) + 0.2f) < 1e-4f && std::fabs(more(flame) - 0.3f) < 1e-4f && std::fabs(more(crown) - 0.9f) < 1e-4f, "all three can change size together");
}

// Small pictures have a skin with a quarter of the corners. It has the same parts in the same places, and only one of the two goes to the graphics chip.
void test_two_skins(const HeroBody& body) {
    HeroBody large = body, small = body;
    large.keep_skin(false);
    small.keep_skin(true);
    check(large.corners.size() + small.corners.size() == body.corners.size() && 3 * small.corners.size() < large.corners.size(), "the skin for small pictures has less than a third of the corners");
    bool are_same = large.parts.size() == small.parts.size();
    double most = 0;
    std::string who;
    for (size_t i = 0; are_same && i < large.parts.size(); i++) {
        are_same = large.parts[i].name == small.parts[i].name;
        const auto ends = [&](const HeroBody& of) {
            std::vector<double> to{1e9, 1e9, 1e9, 1e9, 1e9, 1e9};
            for (size_t k = 4 * of.parts[i].first; k < 4 * (of.parts[i].first + of.parts[i].quads); k++) {
                const Corner& corner = of.corners[k];
                const double at[] = {static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)};
                for (size_t axis = 0; axis < 3; axis++) to[axis] = std::min(to[axis], at[axis]), to[3 + axis] = std::min(to[3 + axis], -at[axis]);
            }
            return to;
        };
        const std::vector<double> one = ends(large), other = ends(small);
        for (size_t k = 0; k < one.size(); k++) {
            if (std::fabs(one[k] - other[k]) > most) most = std::fabs(one[k] - other[k]), who = large.parts[i].name;
        }
    }
    check(are_same, "both skins have the same parts");
    check(most < 0.75, "none of which ends elsewhere: " + who + " by " + std::to_string(most) + " pixels of the game");
}

// The shader gets the bones in another form: each has its things at the same places, and what lies between two of them keeps its distance from their joint.
void test_skin(const HeroBody& body) {
    double worst = 0, least = 1, thinnest = 1;
    std::string who;
    for (const Corner& corner : body.corners) {
        const uint32_t c = corner.colour, third = (c >> 6 & 3) | (c >> 14 & 3) << 2 | (c >> 23 & 1) << 4 | c >> 31 << 5, much = (c >> 16 & 127) + (c >> 24 & 127);
        if ((c & 63) >= body.bones.size() || (c >> 8 & 63) >= body.bones.size() || third >= body.bones.size() || much > 127) worst = 99;
    }
    check(worst < 1, "each corner hangs on bones that he has");
    for (const HeroBody::Movement& movement : body.movements) {
        for (int moment = 0; moment <= 8; moment++) {
            HeroPose pose;
            body.pose(movement, static_cast<float>(moment) / 8, pose);
            for (HeroPose::Bone& bone : pose.bones) bone.size = 1;
            std::vector<float> rows, turns;
            body.bend(pose, rows, {});
            body.turns(pose, {}, turns);
            for (size_t bone = 0; bone < body.bones.size(); bone++) {
                const float(&joint)[3] = body.bones[bone].at;
                const float there[3] = {joint[0] + 1, joint[1] - 2, joint[2] + 3};
                const Place a = moved(rows, bone, there), b = wrapped(turns, {{bone, 1.0}}, there);
                worst = std::max(worst, std::hypot(a.x - b.x, a.y - b.y, a.z - b.z));
                if (body.bones[bone].parent < 0) continue;
                const auto over = static_cast<size_t>(body.bones[bone].parent);
                double same = 0;
                for (size_t k = 0; k < 4; k++) same += static_cast<double>(turns[8 * bone + k] * turns[8 * over + k]);
                least = std::min(least, same);
                if (body.bones[bone].name.rfind("cap_", 0) != 0 && body.bones[bone].name.rfind("arm_", 0) != 0 && body.bones[bone].name.rfind("fore_", 0) != 0) continue;
                const Place middle = wrapped(turns, {{bone, 0.5}, {over, 0.5}}, there), held = moved(rows, bone, joint);
                const double far = std::hypot(middle.x - held.x, middle.y - held.y, middle.z - held.z) / std::sqrt(14.0);
                if (far < thinnest) thinnest = far, who = movement.name + ", " + body.bones[bone].name;
            }
        }
    }
    check(worst < 0.01, "as dual quaternions the bones are where they are as matrices, but for " + std::to_string(worst));
    check(least > -1e-4, "and each turns the short way from the one that it hangs on");
    check(thinnest > 0.98, "no shoulder and no elbow shrinks: " + std::to_string(thinnest) + " " + who);
}

// Where the game has the blade in the pictures of a blow that hit, from straight ahead on, and to his right it counts up (oSword)
void test_blow(const HeroBody& body, int sword, double far) {
    constexpr double kGame[14] = {90, 67.5, 45, 22.5, 22.5, 0, 0, 0, 0, -22.5, -45, -67.5, -67.5, -67.5};
    constexpr int kFirst = 2, kLast = 9;
    constexpr double kNear = 24;
    const auto knife = static_cast<size_t>(body.bone("knife"));
    float tip[3] = {};
    find_tip(body, knife, tip);
    for (const HeroMoment::Way way : {HeroMoment::kUp, HeroMoment::kDown, HeroMoment::kLeft, HeroMoment::kRight}) {
        const double facing = way == HeroMoment::kUp ? 0 : way == HeroMoment::kRight ? 90 : way == HeroMoment::kDown ? 180 : 270;
        HeroMotion motion;
        motion.begin(body);
        HeroMoment moment;
        moment.act = HeroMoment::kStand;
        moment.way = way;
        moment.pictures = 2;
        for (int i = 0; i < 40; i++) motion.step(body, moment, 1);
        moment.act = HeroMoment::kSword;
        moment.pictures = 14;
        moment.gear.sword = sword;
        double worst = 0, reach = 99;
        for (int picture = 0; picture < 14; picture++) {
            moment.picture = static_cast<float>(picture);
            motion.step(body, moment, 1);
            std::vector<float> rows;
            body.bend(motion.pose(), rows, {});
            const Place grip = moved(rows, knife, body.bones[knife].at), end = moved(rows, knife, tip);
            // He looks to z and has his left at x. On the floor that is turned by what turned() says: 0 to the south, 90 to the east.
            const double turned = motion.turned() / kDegrees, x = end.x - grip.x, z = end.z - grip.z;
            const double east = x * std::cos(turned) + z * std::sin(turned), south = z * std::cos(turned) - x * std::sin(turned);
            const double bearing = std::atan2(east, -south) * kDegrees, wanted = facing + (way == HeroMoment::kRight ? -1 : 1) * kGame[picture];
            if (picture >= kFirst && picture <= kLast) {
                worst = std::max(worst, apart(bearing, wanted));
                reach = std::min(reach, std::hypot(end.x, end.z));
            }
            if (std::getenv("BEYOND_TELL")) std::printf("%d %d: %.0f, the game %.0f, reach %.1f\n", way, picture, bearing, wanted, std::hypot(end.x, end.z));
        }
        check(worst < kNear, "a blow has the blade where the game has it, but for " + std::to_string(worst) + " degrees");
        check(reach > far - 3 && reach < far + 3, "and reaches " + std::to_string(far) + " pixels as the game counts it: " + std::to_string(reach));
    }
}

// From any movement into any other one nothing of him jumps, but for a blow, which has to be there at once.
void test_changes(const HeroBody& body, int shield) {
    double worst = 0;
    std::string who;
    for (int from = 0; from < HeroMoment::kActs; from++) {
        for (int to = 0; to < HeroMoment::kActs; to++) {
            if (from == HeroMoment::kDead && to != HeroMoment::kStand) continue;  // who gets up again gets up first
            if (to == HeroMoment::kThrowing && from != HeroMoment::kCarrying) continue;  // nothing to throw
            HeroMotion motion;
            motion.begin(body);
            HeroMoment moment;
            moment.pictures = 8;
            moment.gear.shield = shield;
            std::vector<float> before, now;
            const auto step = [&](int act) {
                moment.act = static_cast<HeroMoment::Act>(act);
                motion.step(body, moment, 1);
                before = now;
                body.bend(motion.pose(), now, {});
            };
            for (int i = 0; i < 12; i++) step(from);
            step(to);
            for (size_t bone = 0; bone < body.bones.size(); bone++) {
                const std::string& name = body.bones[bone].name;
                if (name == "knife" || name.rfind("finger_", 0) == 0 || name.rfind("tip_", 0) == 0 || name.rfind("thumb_", 0) == 0) continue;  // Fingers go with their hand, only farther out
                const Place a = moved(before, bone, body.bones[bone].at), b = moved(now, bone, body.bones[bone].at);
                const double far = std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
                if (far > worst) worst = far, who = std::string(HeroMotion::name_of(static_cast<HeroMoment::Act>(from))) + " to " + HeroMotion::name_of(static_cast<HeroMoment::Act>(to)) + ", " + body.bones[bone].name;
            }
        }
    }
    check(worst < 11, "the largest jump is " + std::to_string(worst) + " pixels: " + who);
}

// Nothing of him stops dead: an arm that swings while he runs goes on for a moment when he stops, and what hangs on him stays behind when he turns round, swings back and comes to rest.
void test_trails(const HeroBody& body) {
    const auto place = [&](const HeroMotion& motion, const char* name) {
        std::vector<float> rows;
        body.bend(motion.pose(), rows, {});
        const auto bone = static_cast<size_t>(body.bone(name));
        return moved(rows, bone, body.bones[bone].at);
    };
    double worst = 0;
    for (int ran = 30; ran < 54; ran++) {
        HeroMotion motion;
        motion.begin(body);
        HeroMoment moment;
        moment.gear.shield = -1;
        Place at[3] = {};
        const auto step = [&](HeroMoment::Act act) {
            moment.act = act, moment.y += act == HeroMoment::kWalk ? 1.5 : 0;
            motion.step(body, moment, 1);
            at[0] = at[1], at[1] = at[2], at[2] = place(motion, "fore_l");
        };
        for (int i = 0; i < ran; i++) step(HeroMoment::kWalk);
        for (int i = 0; i < 6; i++) {  // how much faster or slower the elbow gets from one picture to the next
            step(HeroMoment::kStand);
            worst = std::max(worst, std::hypot(at[2].x - 2 * at[1].x + at[0].x, at[2].y - 2 * at[1].y + at[0].y, at[2].z - 2 * at[1].z + at[0].z));
        }
    }
    check(worst < 1.3, "who stops running does not stop his arm at once: " + std::to_string(worst));

    HeroMotion motion;
    motion.begin(body);
    HeroMoment moment;
    moment.act = HeroMoment::kStand, moment.gear.shield = -1, moment.listens = true;  // so he does nothing else
    const auto turns = [&](HeroMoment::Way way, int steps) {
        moment.way = way;
        double least = 0, most = 0;
        const double before = place(motion, "plait5").x;
        for (int i = 0; i < steps; i++) {
            motion.step(body, moment, 1);
            const double now = place(motion, "plait5").x - before;
            least = std::min(least, now), most = std::max(most, now);
        }
        return std::pair{least, most};
    };
    turns(HeroMoment::kDown, 200);
    const auto [left, right] = turns(HeroMoment::kRight, 200);
    check(left < -2 && right > 0.5, "a plait stays behind when he turns round and swings back: " + std::to_string(left) + " and " + std::to_string(right));
    HeroMotion other;  // He has always looked that way.
    other.begin(body);
    for (int i = 0; i < 400; i++) other.step(body, moment, 1);
    check(std::fabs(place(motion, "plait5").x - place(other, "plait5").x) < 0.6, "and hangs as before after that");
}

// Nobody stands still for a minute: he does something of his own now and then, and whatever happens breaks it off.
void test_habits(const HeroBody& body) {
    constexpr int kMinute = 3600;
    HeroMotion motion;
    motion.begin(body);
    HeroMoment moment;
    moment.act = HeroMoment::kStand;
    const auto name = [&] { return motion.now() ? motion.now()->name : std::string(); };
    const auto is_habit = [&] { return name().rfind("habit_", 0) == 0; };
    const auto stand = [&](int steps) {  // how often he begins one
        moment.act = HeroMoment::kStand;
        int begun = 0;
        for (int i = 0; i < steps; i++) {
            const std::string before = name();
            motion.step(body, moment, 1);
            begun += is_habit() && name() != before;
        }
        return begun;
    };
    std::vector<std::string> had;
    int first = 0;
    for (int i = 0; i < kMinute; i++) {
        const std::string before = name();
        motion.step(body, moment, 1);
        if (is_habit() && name() != before) had.push_back(name()), first = first ? first : i;
    }
    check(had.size() >= 5 && had.size() <= 10, "in a minute he has " + std::to_string(had.size()) + " habits");
    check(first > 240, "the first one after " + std::to_string(first) + " steps");
    check(std::adjacent_find(had.begin(), had.end()) == had.end(), "never the same one twice in a row");
    for (const HeroBody::Movement& movement : body.movements) {
        if (movement.name.rfind("habit_", 0) != 0) continue;
        check(std::find(had.begin(), had.end(), movement.name) != had.end(), movement.name + " is one of them");
        check(!movement.faces.empty(), "and has a face of its own");
        for (const auto& shown : movement.faces) {
            const auto is_there = [&](const std::string& part) { return std::any_of(body.parts.begin(), body.parts.end(), [&](const HeroBody::Part& one) { return one.name == part; }); };
            check(is_there("right eye " + shown.right) && is_there("left eye " + shown.left) && is_there("mouth " + shown.mouth), "which he can make: " + shown.right + ", " + shown.left + ", " + shown.mouth);
        }
    }
    const auto begin_one = [&] {
        for (int i = 0; i < kMinute && !is_habit(); i++) motion.step(body, moment, 1);
        return is_habit();
    };
    check(begin_one(), "he begins another one");
    moment.act = HeroMoment::kWalk, moment.x += 1.5;
    motion.step(body, moment, 1);
    check(name() == "walk", "and who walks on is out of it at once");
    moment.act = HeroMoment::kStand;
    check(begin_one(), "he begins one again");
    moment.listens = true;
    motion.step(body, moment, 1);
    check(!is_habit() && stand(kMinute) == 0, "nobody does that while somebody talks with him");
    moment.listens = false, moment.is_weak = true;
    check(stand(kMinute) == 0 && name() == "weary", "or with hardly a heart left");
    moment.is_weak = false, moment.sight = {HeroMoment::Sight::kDanger, 40};
    motion.step(body, moment, 1);
    check(name() == "wary", "with an enemy near him he is ready");
    check(stand(kMinute) == 0, "and stays so");
    moment.sight = {};
    stand(20);
    check(name() == "wary", "a moment longer than that one is there");
    stand(60);
    check(name() == "stand", "and then he stands as before");
}

// He leans to where he gets faster, and looks round before he turns, but his blade is where the game has it.
void test_leaning(const HeroBody& body) {
    HeroMotion motion;
    motion.begin(body);
    HeroMoment moment;
    moment.act = HeroMoment::kStand, moment.way = HeroMoment::kRight;
    const auto ahead = [&] {  // where his head is, from his feet, along his way, which is ahead of him
        std::vector<float> rows;
        body.bend(motion.pose(), rows, {});
        const auto head = static_cast<size_t>(body.bone("head"));
        return moved(rows, head, body.bones[head].at).z;
    };
    for (int i = 0; i < 100; i++) motion.step(body, moment, 1);
    const auto walk = [&](int steps) {
        moment.act = HeroMoment::kWalk;
        double most = -100, least = 100;
        for (int i = 0; i < steps; i++) {
            moment.x += 1.5, motion.step(body, moment, 1);
            most = std::max(most, ahead()), least = std::min(least, ahead());
        }
        return std::pair{least, most};
    };
    const double begins = walk(24).second;
    walk(120);
    const auto [least, most] = walk(24);
    check(begins > most + 0.8, "he leans forward when he starts: " + std::to_string(begins) + ", and later " + std::to_string(most));
    check(most - least < 1.5, "and runs evenly after that");
    moment.way = HeroMoment::kUp;
    moment.y -= 1.5, motion.step(body, moment, 1);
    check(motion.leads() > 15, "his head is ahead of him when he turns: " + std::to_string(motion.leads()));
    for (int i = 0; i < 40; i++) moment.y -= 1.5, motion.step(body, moment, 1);
    check(std::fabs(motion.leads()) < 1, "and then he looks where he goes");
    moment.act = HeroMoment::kSword, moment.pictures = 14;
    for (int i = 0; i < 8; i++) moment.picture = static_cast<float>(i), motion.step(body, moment, 1);
    const Quaternion turn = motion.pose().bones[static_cast<size_t>(body.bone("root"))].turn;
    check(std::hypot(turn.x, turn.z) < 0.01, "nobody leans in a blow");
}

// What he lifts he sets down on his hat, with both hands at its rim, wherever the view turns his head. Then he lets go and balances it, his arms out at his sides.
void test_load(const HeroBody& body) {
    const int head = body.bone("head"), hat = body.bone("hat");
    check(hat >= 0 && body.bones[static_cast<size_t>(hat)].parent == head, "the hollow in the crown has its own joint on the head");
    const int crown = body.bone("crown");
    check(crown >= 0 && body.bones[static_cast<size_t>(crown)].parent == hat, "the fold opens around the hollow");
    if (hat < 0 || crown < 0) return;
    constexpr double kDegree = 3.14159265358979 / 180;
    const char* const kHands[] = {"hand_l", "hand_r"};
    const auto vector = [](const Place& place) { return Vector{place.x, place.y, place.z}; };
    double furthest = 0, moves = 0, highest = -100, inside = 100, least = 100, tilt = 0;
    Vector level{};
    for (const char* const name : {"carry_first", "carry", "carry_walk"}) {
        const HeroBody::Movement* const movement = body.movement(name);
        check(movement && movement->holds == 1, std::string("his hands go with his hat in ") + name);
        if (!movement) return;
        const bool holds = !movement->loops;
        for (int i = 0; i < 5; i++) {
            HeroPose pose;
            body.pose(*movement, static_cast<float>(i) * 0.1f, pose);  // The first half: later he feels with one hand whether it is still there.
            std::vector<float> before, after;
            body.bend(pose, before, {});
            const auto at = [&](const std::vector<float>& rows, int bone) { return vector(moved(rows, static_cast<size_t>(bone), body.bones[static_cast<size_t>(bone)].at)); };
            // The second row gives the vertical in the hat's own axes. Turning around that line leaves the seat level.
            const float* const row = &before[12 * static_cast<size_t>(hat) + 4];
            const Vector up{row[0], row[1], row[2]};
            if (length(level) == 0) level = up;
            tilt = std::max(tilt, length(up - level));
            least = std::min(least, static_cast<double>(pose.bones[static_cast<size_t>(crown)].size));
            const Vector neck = at(before, head);
            for (const double aside : {-30.0, 0.0, 30.0}) {
                for (const double back : {-24.0, 0.0, 18.0}) {
                    const Turn turn = turned(turn_around({1, 0, 0}, -back * kDegree), turn_around({0, 1, 0}, aside * kDegree));
                    const HeroBody::View view = body.holding(pose, {head, {static_cast<float>(turn.x), static_cast<float>(turn.y), static_cast<float>(turn.z), static_cast<float>(turn.w)}}, 1);
                    body.bend(pose, after, view);
                    for (const char* const side : kHands) {
                        const Vector hand = at(before, body.bone(side)), now = at(after, body.bone(side));
                        if (holds) furthest = std::max(furthest, length(now - (neck + turned(hand - neck, turn))));
                        else moves = std::max(moves, length(now - hand)), highest = std::max(highest, hand.y - neck.y), inside = std::min(inside, std::abs(hand.x));
                    }
                }
            }
        }
    }
    check(tilt < 0.02 && least * 2.0 > 3.6, "the hollow stays level and open around the pot's foot throughout a step");
    check(furthest < 2, "and stay at its rim when the view turns his head: " + std::to_string(furthest));
    check(moves < 0.01 && highest < -2 && inside > 4.5, "then his arms are free and out at his sides: " + std::to_string(highest) + " above his chin, " + std::to_string(inside) + " beside him");
    HeroMotion motion;
    motion.begin(body);
    HeroMoment step;
    step.act = HeroMoment::kCarrying;
    for (int i = 0; i < 8; i++) {
        const double heading = i * 45.0;
        for (int j = 0; j < 20; j++) {
            step.x += std::sin(heading * kDegree);
            step.y += std::cos(heading * kDegree);
            motion.step(body, step, 1);
        }
        check(apart(motion.turned(), heading) < 1, "the lamp and plait show which way she walks with the pot");
    }
    const auto* const fling = body.movement("throw");
    if (fling) {
        const auto width = [&](float t) {
            HeroPose pose;
            body.pose(*fling, t, pose);
            return pose.bones[static_cast<size_t>(crown)].size;
        };
        check(width(0) > width(.15f) && width(.15f) > width(.3f) && width(.3f) > width(.5f) && width(.5f) == 1, "the fold closes gradually after release");
    }
    const HeroBody::View view = body.holding(body.at_rest(), {head, {}}, 0);
    check(view[1].bone < 0 && view[2].bone < 0, "and nobody else's arms go with his head");
}

// Whatever his face can do is in his file, and it neither stands still nor blinks at the wrong time.
void test_face(const HeroBody& body) {
    using F = HeroFace;
    const auto has = [&](const std::string& name) { check(std::count_if(body.parts.begin(), body.parts.end(), [&](const HeroBody::Part& part) { return part.name == name; }) == 1, "he has the " + name); };
    for (int i = 0; i < F::kEyes; i++) has(std::string("right eye ") + F::name_of(static_cast<F::Eye>(i))), has(std::string("left eye ") + F::name_of(static_cast<F::Eye>(i)));
    for (int i = 0; i < F::kMouths; i++) has(std::string("mouth ") + F::name_of(static_cast<F::Mouth>(i)));

    constexpr int kMinute = 3600;
    HeroFace face, other;
    face.begin();
    other.begin();
    HeroMoment moment;
    moment.act = HeroMoment::kStand;
    const auto shows = [&](F::Eye right, F::Eye left, F::Mouth mouth) { return face.eye(F::kHisRight) == right && face.eye(F::kHisLeft) == left && face.mouth() == mouth; };
    const auto go = [&](HeroMoment::Act act, int steps) {
        moment.act = act;
        for (int step = 0; step < steps; step++) face.step(moment, 0, 1);
    };
    int blinks = 0, shut = 0, longest = 0, still = 0, stillest = 0, glances = 0, apart = 0;
    bool is_same = true;
    for (int step = 0; step < kMinute; step++) {
        const F::Eye right = face.eye(F::kHisRight), left = face.eye(F::kHisLeft);
        face.step(moment, 0, 1);
        other.step(moment, 0, 1);
        is_same = is_same && face.eye(F::kHisRight) == other.eye(F::kHisRight) && face.eye(F::kHisLeft) == other.eye(F::kHisLeft) && face.mouth() == other.mouth();
        const bool is_other = face.eye(F::kHisRight) != right || face.eye(F::kHisLeft) != left, blinks_now = shows(F::kShut, F::kShut, F::kSmile);
        blinks += blinks_now && shut == 0;
        shut = blinks_now ? shut + 1 : 0;
        longest = std::max(longest, shut);
        glances += is_other && face.eye(F::kHisLeft) == face.eye(F::kHisRight) && (face.eye(F::kHisLeft) == F::kLeft || face.eye(F::kHisLeft) == F::kRight) && left != F::kHalf;
        apart += is_other && face.mouth() == F::kSmirk;
        still = is_other ? 0 : still + 1;
        stillest = std::max(stillest, still);
    }
    check(blinks >= 10 && blinks <= 30, "standing for a minute he blinks " + std::to_string(blinks) + " times");
    check(longest == 5, "his eyes are shut for " + std::to_string(longest) + " steps then");
    check(glances >= 5, "he looks around " + std::to_string(glances) + " times");
    check(apart >= 1, "his eyes do not agree " + std::to_string(apart) + " times");
    check(stillest < 360, "and his face never stays the same for longer than " + std::to_string(stillest) + " steps");
    check(is_same, "the same steps give the same face");

    bool blinked = false;
    for (int step = 0; step < kMinute; step++) {
        go(HeroMoment::kSword, 1);
        blinked = blinked || face.eye(F::kHisLeft) != F::kFirm;
    }
    check(!blinked, "in a blow he does not blink");
    go(HeroMoment::kStand, 20);
    check(face.mouth() == F::kSmirk, "and afterwards he is pleased with it");
    go(HeroMoment::kSword, 14);
    moment.sight = {HeroMoment::Sight::kDanger, 90};
    go(HeroMoment::kStand, 30);
    check(shows(F::kLeft, F::kLeft, F::kPressed), "but not as long as somebody is after him: he looks there");
    moment.sight = {};
    go(HeroMoment::kHurt, 1);
    check(shows(F::kHurt, F::kHurt, F::kPain), "hurt he shuts his eyes at once");
    go(HeroMoment::kHurt, 10);
    check(face.is_shut(F::kHisRight) && !face.is_shut(F::kHisLeft), "and then he has a look with one of them");
    go(HeroMoment::kHoldingItem, 1);
    check(shows(F::kWide, F::kWide, F::kOh), "a find first surprises him");
    go(HeroMoment::kHoldingItem, 30);
    check(shows(F::kGlad, F::kGlad, F::kGrin), "then he is glad");
    go(HeroMoment::kStand, 24);
    check(shows(F::kGlad, F::kOpen, F::kSmirk), "and at last he winks");
    go(HeroMoment::kBow, 2);
    check(face.is_shut(F::kHisRight) != face.is_shut(F::kHisLeft), "he aims with one eye");
    moment.dies = true;
    go(HeroMoment::kHurt, 3);
    check(face.mouth() == F::kFright, "the last blow frightens him");
    go(HeroMoment::kStand, 3);
    check(face.eye(F::kHisRight) != face.eye(F::kHisLeft), "then the world turns round him");
    moment.picture = 2, moment.pictures = 3;
    go(HeroMoment::kDead, 50);
    check(face.is_shut(F::kHisRight) != face.is_shut(F::kHisLeft), "one of his eyes closes,");
    go(HeroMoment::kDead, 30);
    check(face.is_shut(F::kHisRight) && face.is_shut(F::kHisLeft), "and then the other one");
}

// What the game has nothing for: he takes his blade home after a blow, but only if nobody wants anything else of him.
void test_after(const HeroBody& body) {
    const auto knife = static_cast<size_t>(body.bone("knife"));
    const auto plays = [&](HeroMoment::Act then, int steps) {
        HeroMotion motion;
        motion.begin(body);
        HeroMoment moment;
        moment.act = HeroMoment::kSword, moment.pictures = 14;
        for (int picture = 0; picture < moment.pictures; picture++) moment.picture = static_cast<float>(picture), motion.step(body, moment, 1);
        moment.act = then, moment.picture = 0, moment.pictures = 1;
        for (int step = 0; step < steps; step++) moment.y += then == HeroMoment::kWalk ? 1.5 : 0, motion.step(body, moment, 1);
        const HeroPose::Bone now = motion.pose().bones[knife];
        const HeroPose home = body.at_rest();
        double apart = 0;
        for (int k = 0; k < 3; k++) apart += std::pow(static_cast<double>(now.at[k] - home.bones[knife].at[k]), 2);
        return std::sqrt(apart);
    };
    constexpr double kOut = 4, kHome = 3;
    check(plays(HeroMoment::kStand, 12) > kOut, "after a blow his blade is still out for a moment");
    check(plays(HeroMoment::kStand, 60) < kHome, "and then it is in its sheath");
    check(plays(HeroMoment::kWalk, 8) < kHome, "but who walks on has it there at once");
    for (const char* const name : {"blow_after", "spin_after", "throw_after", "hurt_first", "hurt_after", "find_first", "walk_after", "doomed", "swoon"}) check(body.movement(name) != nullptr, std::string("he has the movement ") + name);
}

}  // namespace

int main() {
    const HeroBody taper = read_hero("taper");
    if (taper.bones.empty()) return result();
    test_movements(taper);
    test_aside(taper);
    test_sizes(taper);
    test_shares(taper);
    test_skin(taper);
    test_two_skins(taper);
    test_face(taper);
    test_after(taper);
    test_blow(taper, 0, 25);
    test_blow(taper, 3, 28);
    test_changes(taper, -1);
    test_changes(taper, 0);
    test_trails(taper);
    test_habits(taper);
    test_leaning(taper);
    test_load(taper);
    return result();
}
