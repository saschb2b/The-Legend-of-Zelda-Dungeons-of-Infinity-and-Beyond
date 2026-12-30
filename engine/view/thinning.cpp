#include "view/thinning.h"

#include <algorithm>
#include <cmath>

#include "view/figure_page.h"
#include "view/passed.h"

namespace beyond {

namespace {
constexpr double kBehind = 4;  // pixels. What reaches so far to this side of him counts as before him
constexpr double kHighHouse = kLowerFloor + 58;
}  // namespace

// So far on this side of him: the nearest corner of a body. A card stands at its foot.
double Thinning::before(const Line& line, const Box& box, bool is_card) {
    const double x = (box.left + box.right) / 2 - line.his[0], y = (box.top + box.bottom) / 2 - line.his[1];
    const double reaches = is_card ? 0 : std::fabs(line.ahead[0]) * (box.right - box.left) / 2 + std::fabs(line.ahead[1]) * (box.bottom - box.top) / 2;
    return reaches - x * line.ahead[0] - y * line.ahead[1];
}

// Whether it would be right before the eye
bool Thinning::touches(const Line& line, const Box& box, double near) {
    const double from[] = {box.left, box.top, box.low}, to[] = {box.right, box.bottom, box.high};
    double away = 0;
    for (int way = 0; way < 3; way++) {
        const double beyond = std::max({from[way] - line.eye[way], line.eye[way] - to[way], 0.0});
        away += beyond * beyond;
    }
    return away < near * near;
}

// What stands beyond him hides nothing, however close it is: the enemy that he fights.
bool Thinning::hides(const Line& line, const Box& box, const Care& care, bool is_card) {
    constexpr double kHeights[] = {3, 11, 20};
    if (touches(line, box, care.touches)) return true;
    if (before(line, box, is_card) < kBehind / 2) return false;
    const double from[] = {box.left, box.top, box.low}, to[] = {box.right, box.bottom, box.high};
    for (const double beside : {-care.beside, 0.0, care.beside}) {
        for (const double high : kHeights) {
            const double end[] = {line.his[0] + line.aside[0] * beside, line.his[1] + line.aside[1] * beside, line.his[2] + high};
            const double far = std::hypot(end[0] - line.eye[0], end[1] - line.eye[1]);
            double first = 0, last = 1 - kBehind / std::max(far, 2 * kBehind);
            for (int way = 0; way < 3; way++) {
                const double wider = way < 2 ? care.early : 1, goes = end[way] - line.eye[way], low = from[way] - wider - line.eye[way], high_end = to[way] + wider - line.eye[way];
                if (std::fabs(goes) < 1e-6) {
                    if (low > 0 || high_end < 0) last = -1;
                    continue;
                }
                first = std::max(first, std::min(low / goes, high_end / goes));
                last = std::min(last, std::max(low / goes, high_end / goes));
            }
            if (first < last) return true;
        }
    }
    return false;
}

// A house on that ground. An eye in the street sees who stands close before its front, and who goes in by its door, which is in the south.
bool Thinning::hides(const Line& line, const Rectangle& house, double low, double high, double early) {
    constexpr double kEaves = 5, kInDoor = 5, kTouches = 5, kBeside = 4, kIn = 2;
    const double left = static_cast<double>(house.left), top = static_cast<double>(house.top), right = static_cast<double>(house.right), bottom = static_cast<double>(house.bottom);
    const double x = line.his[0], y = line.his[1], across = line.eye[0] - x, down = line.eye[1] - y;
    if (x > left && x < right && y > top && line.eye[1] > bottom + kEaves && std::fabs(across) * std::max(bottom - y, 0.0) < kInDoor * down) return false;
    return touches(line, {left - kEaves, top - kEaves, right + kEaves, bottom + kEaves, low, high}, kTouches + early) || hides(line, {left + kIn, top + kIn, right - kIn, bottom - kIn, low, high}, {0, early, kBeside});
}

Dodging::Box Thinning::trunk_of(const RoomModel& room, const Box& box) {
    const Props::Trunk* its = nullptr;
    double nearest = 1e9;  // Crowns reach over the trunks of others.
    for (const Props::Trunk& trunk : room.props.trunks) {
        if (trunk.x < box.left || trunk.x > box.right || trunk.y < box.top || trunk.y > box.bottom) continue;
        const double far = std::hypot(trunk.x - (box.left + box.right) / 2, trunk.y - (box.top + box.bottom) / 2);
        if (far < nearest) nearest = far, its = &trunk;
    }
    return its ? Box{its->x - its->wide, its->y - its->wide, its->x + its->wide, its->y + its->wide, box.low, box.high} : box;
}

// Whether these are the boxes of one thing, although it has other faces in another quality: at least half of all the ground below them is below both.
bool Thinning::is_same(const Box& one, const Box& other) {
    const auto ground = [](const Box& box) { return (box.right - box.left) * (box.bottom - box.top); };
    const double wide = std::min(one.right, other.right) - std::max(one.left, other.left), deep = std::min(one.bottom, other.bottom) - std::max(one.top, other.top);
    const double both = std::max(wide, 0.0) * std::max(deep, 0.0);
    return std::fabs(one.low - other.low) < 4 && 2 * both >= ground(one) + ground(other) - both;
}

bool Thinning::is_over_him(const std::vector<Door>& doors, const Box& frame, double x, double y) {
    constexpr double kPost = 2, kStandsOut = 8, kLongest = 48;
    if (std::max(frame.right - frame.left, frame.bottom - frame.top) > kLongest) return false;
    return std::any_of(doors.begin(), doors.end(), [&](const Door& door) {
        const double wide = door.across ? Door::kDeep : Door::kWide, tall = door.across ? Door::kWide : Door::kDeep, aside = door.aside_of(x, y);
        return (door.status == Door::kExit || door.status == Door::kEntrance) && aside > kPost && aside < Door::kWide - kPost && frame.left < door.x + wide + kStandsOut && frame.right > door.x - kStandsOut &&
            frame.top < door.y + tall + kStandsOut && frame.bottom > door.y - kStandsOut;
    });
}

Thinning::Piece* Thinning::find(const Piece& like) {
    const auto known = std::find_if(all_.begin(), all_.end(), [&](const Piece& one) {
        return one.room == like.room && one.whole == like.whole && one.instance == like.instance && one.piece == like.piece && (!like.room || is_same(one.box, like.box));
    });
    if (known != all_.end()) return &*known;
    if (!like.room) return nullptr;
    // A room that was built anew, for another quality, has the same things at the same places. What was gone there stays so.
    const auto before = std::find_if(all_.begin(), all_.end(), [&](const Piece& one) { return one.room && !one.is_there && is_same(one.box, like.box); });
    if (before == all_.end()) return nullptr;
    before->room = like.room;
    before->whole = like.whole;
    return &*before;
}

void Thinning::begin() {
    for (Piece& one : all_) one.is_there = false;
}

// All of them take as long. Nothing comes back before a moment has passed in which nothing wanted it to go, so none of them flickers.
void Thinning::go(const Piece& piece, float wanted, int passed, bool jumped) {
    constexpr float kLong = 15;  // steps
    constexpr int kWaits = 9;
    Piece* own = find(piece);
    if (!own && wanted <= 0) return;
    if (!own) own = &all_.emplace_back(piece);
    own->is_there = true;
    own->far = piece.far;
    own->box = piece.box;
    own->unasked = wanted > 0 ? 0 : own->unasked + passed;
    if (wanted > 0 || own->unasked > kWaits || jumped) own->wanted = wanted;
    const float speed = own->wanted > own->on_way ? (own->far < 24.0 ? 1.5f : 3.5f) : kLong;
    const float far = static_cast<float>(passed) / speed;
    own->on_way = jumped ? own->wanted : own->on_way + std::clamp(own->wanted - own->on_way, -far, far);
    own->much = own->on_way * own->on_way * (3 - 2 * own->on_way);
}

void Thinning::end() {
    all_.erase(std::remove_if(all_.begin(), all_.end(), [](const Piece& one) { return !one.is_there || (one.wanted <= 0 && one.on_way <= 0); }), all_.end());
    std::sort(all_.begin(), all_.end(), [](const Piece& one, const Piece& other) { return one.far > other.far; });
}

Thinning::Line Thinning::line_to(const TiltedCamera& camera, double x, double y, double floor) {
    const TiltedCamera::Way eye = camera.eye(), ahead = camera.ahead();
    return {{static_cast<double>(eye.x), static_cast<double>(eye.y), static_cast<double>(eye.z)}, {x, y, floor},
            {-static_cast<double>(ahead.y), static_cast<double>(ahead.x)}, {static_cast<double>(ahead.x), static_cast<double>(ahead.y)}};
}

bool Thinning::has_house_before(const RoomModels& rooms, const TiltedCamera& camera, double x, double y, double floor) const {
    const Line line = line_to(camera, x, y, floor);
    bool found = false;
    rooms.each([&](const RoomModel& room) {
        for (size_t whole = 0; whole < room.props.wholes.size() && !found; whole++) {
            const Props::Whole& thing = room.props.wholes[whole];
            if (thing.house < 0 || is_gone(room, whole)) continue;
            const Rectangle& house = room.props.houses[static_cast<size_t>(thing.house)];
            found = hides(line, {static_cast<double>(house.left), static_cast<double>(house.top), static_cast<double>(house.right), static_cast<double>(house.bottom), static_cast<double>(thing.low), kHighHouse}, {0, 0, 0});
        }
    });
    return found;
}

// What is there in a few steps if he and the eye go on as they do. Whatever would hide him then goes now, so it has gone when he comes there.
void Thinning::look_along(const TiltedCamera& camera, double x, double y, double floor, int passed, bool jumped) {
    constexpr double kSoon[] = {7, 14}, kTurns = 0.3, kQuick = 3.5, kLeaps = 14;  // steps, and pixels in one: no more of a way is known before, and further away nobody walked there
    const Line line = line_to(camera, x, y, floor);
    const auto look = [&](double (&goes)[3], const double (&was)[3], const double (&is)[3], double (Line::*then)[3]) {
        const double far = std::hypot(is[0] - was[0], is[1] - was[1], is[2] - was[2]) / std::max(passed, 1);
        for (int way = 0; way < 3; way++) {
            if (jumped || far > kLeaps) goes[way] = 0;
            else if (passed > 0) goes[way] += ((is[way] - was[way]) / passed * std::min(kQuick / std::max(far, kQuick), 1.0) - goes[way]) * eased(kTurns, passed);
            for (int i = 0; i < 2; i++) (soon_[i].*then)[way] = is[way] + goes[way] * kSoon[i];
        }
    };
    soon_[0] = soon_[1] = line;
    look(eye_goes_, now_.eye, line.eye, &Line::eye);
    look(he_goes_, now_.his, line.his, &Line::his);
    if (passed > 0 || jumped) now_ = line;
}

// Around the body of somebody or something that stands there
Thinning::Box Thinning::box_of(const SolidThings& bodies, const Stand& stand) {
    const SolidThings::Hull& hull = bodies.hull(stand);
    const double wide = std::max(static_cast<double>(hull.wide), 4.0), deep = std::max(static_cast<double>(hull.deep), 4.0), at_x = stand.left + static_cast<double>(hull.x) + stand.spot.aside, at_y = stand.spot.y + static_cast<double>(hull.y), low = stand.spot.z;
    return {at_x - wide, at_y - deep, at_x + wide, at_y + deep, low, low + static_cast<double>(hull.tall)};
}

void Thinning::update(const RoomModels& rooms, const SolidThings& bodies, const std::vector<Stand>& stands, const std::vector<Thing>& things, const TiltedCamera& camera, double x, double y,
                      double floor, int passed, bool jumped) {
    constexpr double kReaches = 48, kMore = 2, kCarries = 6;
    constexpr Care kThing{14, 1, 7}, kSomebody{14, 8, 7};  // nobody knows where that one walks. What lies there as it always did is no such one
    constexpr float kEnough = 0.567f;                      // so much of an enemy goes that 0.6 of it are gone
    look_along(camera, x, y, floor, passed, jumped);
    const double (&eye)[3] = now_.eye;
    const Box around{std::min(eye[0], x) - kReaches, std::min(eye[1], y) - kReaches, std::max(eye[0], x) + kReaches, std::max(eye[1], y) + kReaches, 0, 0};
    const auto is_near = [&](const Box& box) { return box.right > around.left && box.left < around.right && box.bottom > around.top && box.top < around.bottom; };
    const auto far_of = [&](const Box& box) { return std::hypot((box.left + box.right) / 2 - eye[0], (box.top + box.bottom) / 2 - eye[1]); };
    const auto is_going = [&](const Piece& piece) {
        const Piece* const own = find(piece);
        return own && own->wanted > 0;
    };
    // What will hide him goes in time, and what he only stands beside is as solid as ever. What is gone already stays so a little longer.
    const auto goes_with = [&](const Piece& piece, const Box& box) {
        const Care care{kThing.touches, kThing.early + (is_going(piece) ? kMore : 0), kThing.beside};
        return hides(now_, box, care) || (before(now_, box, false) > kBehind && (hides(soon_[0], box, care) || hides(soon_[1], box, care)));  // not what he walks up to
    };
    const auto goes_for = [&](const Piece& piece) { return goes_with(piece, piece.box); };
    const auto matters = [&](const Box& box) {
        return box.right > x - Dodging::kReach && box.left < x + Dodging::kReach && box.bottom > y - Dodging::kReach && box.top < y + Dodging::kReach;
    };
    dodging.begin();
    begin();
    rooms.each([&](const RoomModel& room) {
        for (size_t whole = 0; whole < room.props.wholes.size(); whole++) {
            const Props::Whole& thing = room.props.wholes[whole];
            if (thing.stays) continue;
            const Box box{static_cast<double>(thing.place.left), static_cast<double>(thing.place.top), static_cast<double>(thing.place.right), static_cast<double>(thing.place.bottom),
                          static_cast<double>(thing.low), static_cast<double>(thing.high)};
            const bool near = is_near(box);
            if (!near && all_.empty()) continue;
            Piece piece;
            piece.room = &room;
            piece.whole = whole;
            piece.far = far_of(box);
            piece.box = box;
            if (thing.house >= 0) {
                const Rectangle& house = room.props.houses[static_cast<size_t>(thing.house)];
                const double early = is_going(piece) ? kMore : 0;
                const auto hidden_by = [&](const Line& line) { return hides(line, house, box.low, kHighHouse, early); };
                go(piece, near && (hidden_by(now_) || hidden_by(soon_[0]) || hidden_by(soon_[1])), passed, jumped);
                continue;
            }
            if (thing.is_deck) {
                go(piece, near && floor < box.low && goes_for(piece), passed, jumped);
                continue;
            }
            if (is_over_him(rooms.doors(), box, x, y)) {
                go(piece, near && (touches(now_, box, 18.0) || goes_for(piece)), passed, jumped);
                continue;
            }
            // Keep low dungeon rails, parapets and village fences visible while turning unless the lens itself is right inside them.
            if (thing.is_barrier) {
                if (matters(box)) dodging.add(box);
                go(piece, near && touches(now_, box, 4.5), passed, jumped);
                continue;
            }
            // Below the crown of a tree one sees him, beside its trunk.
            const Box trunk = trunk_of(room, box), leaves{box.left, box.top, box.right, box.bottom, box.low + static_cast<double>(thing.leaves), box.high};
            if (matters(box)) dodging.add(trunk);
            go(piece, near && (thing.leaves > 0 ? goes_with(piece, trunk) || goes_with(piece, leaves) : goes_for(piece)), passed, jumped);
        }
    });
    // What stands on a table that is gone goes with it, also if its lowest row lies on the front of that one.
    const auto is_carried = [&](const Box& box) {
        constexpr double kBefore = 4;
        const double middle = (box.left + box.right) / 2, foot = (box.top + box.bottom) / 2;
        return std::any_of(all_.begin(), all_.end(), [&](const Piece& one) {
            return one.room && one.is_there && one.wanted > 0 && middle > one.box.left && middle < one.box.right && foot > one.box.top && foot < one.box.bottom + kBefore && box.low > one.box.low + kCarries && box.low < one.box.high + 1;
        });
    };
    // So do the sign on the roof of a house and its door.
    const auto is_of_house = [&](const Box& box) {
        constexpr double kBack = 24, kFront = 16;
        const double middle = (box.left + box.right) / 2, foot = (box.top + box.bottom) / 2;
        return std::any_of(all_.begin(), all_.end(), [&](const Piece& one) {
            return one.room && one.is_there && one.wanted > 0 && one.room->props.wholes[one.whole].house >= 0 && middle > one.box.left && middle < one.box.right && foot > one.box.top - kBack && foot < one.box.bottom + kFront;
        });
    };
    // Whoever plays at a machine or pushes a cart is drawn by that one, and has no number (Things::find_guest). They are told apart by their pieces.
    for (const Stand& stand : stands) {
        if (stand.form && (stand.form->shape == ThingShape::kEye || stand.form->shape == ThingShape::kRod || stand.form->shape == ThingShape::kGemRock)) continue;
        const bool is_sign = stand.form && stand.form->shape == ThingShape::kStoreSign, is_on_house = is_sign || (stand.form && stand.form->shape == ThingShape::kHouseDoor);
        if ((stand.type->kind != ThingType::kStanding && !is_sign) || stand.type->hero || stand.type->held || stand.borne || stand.blinks || stand.is_painted() || stand.hung) continue;
        const double middle = stand.middle + stand.spot.aside, foot = stand.spot.y, low = stand.spot.z;
        Piece piece;
        piece.instance = stand.instance;
        piece.piece = stand.piece;
        if (stand.form) {
            if (stand.cell.width <= 0) continue;
            piece.box = box_of(bodies, stand);
        } else {
            if (stand.figure.cell.width <= 0) continue;
            const Rectangle place = FigurePage::place_of(stand);
            const double half = static_cast<double>(place.right - place.left) * 0.4;
            piece.box = {middle - half, foot - half, middle + half, foot + half, low, low + static_cast<double>(static_cast<float>(stand.spot.foot) - place.top)};
        }
        const bool near = is_near(piece.box);
        if (stand.form && !is_on_house && matters(piece.box)) dodging.add(piece.box);
        if (!near && all_.empty()) continue;
        piece.far = far_of(piece.box);
        const bool goes_about = stand.x != stand.start.x || stand.y != stand.start.y;
        const Care care{kSomebody.touches, goes_about ? kSomebody.early : kThing.early + (is_going(piece) ? kMore : 0), kSomebody.beside};
        float wanted = 0;
        if (stand.form) wanted = (near && goes_for(piece)) || (is_on_house ? is_of_house(piece.box) : is_carried(piece.box));
        else if (near && touches(now_, piece.box, kSomebody.touches)) wanted = 1;
        else if ((near && hides(now_, piece.box, care, true)) || is_carried(piece.box)) wanted = kEnough;
        go(piece, wanted, passed, jumped);
    }
    for (const Thing& thing : things) {
        Piece piece;
        piece.instance = thing.number;
        piece.piece = thing.kind;
        piece.box = thing.box;
        piece.far = far_of(thing.box);
        const bool goes = thing.kind == kOnWall ? hides_from_wall(now_, thing.box) || hides_from_wall(soon_[0], thing.box) || hides_from_wall(soon_[1], thing.box) : goes_for(piece);
        go(piece, is_near(thing.box) && goes, passed, jumped);
    }
    end();
    find_faint();
    leave_out(rooms, bodies, stands, camera);
}

void Thinning::clear() {
    all_.clear();
    find_faint();
}

void Thinning::find_faint() {
    constexpr float kLacks = 0.55f, kLeast = 0.01f;
    std::fill(std::begin(faint_), std::end(faint_), Faint{});
    for (const Piece& one : all_) {
        if (!one.room || one.much < kLeast) continue;
        const Props::Whole& whole = one.room->props.wholes[one.whole];
        if (whole.house >= 0 || whole.leaves > 0 || whole.is_deck) continue;
        Faint here{static_cast<float>(one.box.left + one.box.right) / 2, static_cast<float>(one.box.top + one.box.bottom) / 2, static_cast<float>(one.box.right - one.box.left) / 2,
                   static_cast<float>(one.box.bottom - one.box.top) / 2, one.much * kLacks};
        for (Faint& other : faint_) {
            if (here.much > other.much) std::swap(here, other);
        }
    }
}

float Thinning::of(int instance, int piece) const {
    for (const Piece& one : all_) {
        if (!one.room && one.instance == instance && one.piece == piece) return one.much;
    }
    return 0;
}

float Thinning::left_at(double x, double y) const {
    float gone = 0;
    for (const Piece& one : all_) {
        if (one.room && x > one.box.left && x < one.box.right && y > one.box.top && y < one.box.bottom && !one.room->props.wholes[one.whole].is_deck) gone = std::max(gone, one.much);
    }
    return 1 - gone;
}

// What of these quads is among them, in order
const Thinning::Rest* Thinning::rest_of(const RoomModel& room) const {
    const auto found = std::find_if(rests_.begin(), rests_.end(), [&](const Rest& one) { return one.room == &room; });
    return found == rests_.end() ? nullptr : &*found;
}

bool Thinning::shows(const RoomModel& room, double top, double bottom) const {
    const Rest* const rest = rest_of(room);
    return !rest || (bottom > rest->north && top < rest->south);
}

Props::Range Thinning::seen_of(const RoomModel& room, Meadow::Layer layer, double from, double to) const {
    const Rest* const rest = rest_of(room);
    return rest ? room.meadow.between(layer, std::max(from, rest->north), std::min(to, rest->south)) : room.meadow.between(layer, from, to);
}

void Thinning::leave_out(const RoomModels& rooms, const SolidThings& bodies, const std::vector<Stand>& stands, const TiltedCamera& camera) {
    constexpr uint32_t kWorth = 192;  // quads, which take about as long as another call
    constexpr float kSways = 12;      // so far something reaches beyond its box, in the wind
    constexpr float kBeside = 48;     // what belongs to the edge of a room
    constexpr double kStrip = 32, kDeep = -60, kHigh = 120;
    const Matrix to = camera.to_picture();
    const Leaning& walls = camera.leaning();
    const auto sees = [&](const Rectangle& part, double low, double high, float more) {
        return TiltedCamera::sees(to, {part.left - more, part.top - more, part.right + more, part.bottom + more}, low, high);
    };
    const auto leans = [&](double high) { return kSways + static_cast<float>(walls.most() > 0 ? walls.back(high) : 0); };
    const auto shows_box = [&](const Rectangle& place, double low, double high) { return sees(place, walls.most() > 0 ? std::min(low, walls.foot) : low, high + static_cast<double>(kSways), leans(high)); };
    beside_.assign(stands.size(), false);
    for (size_t i = 0; i < stands.size(); i++) {
        if (!stands[i].form || stands[i].cell.width <= 0 || stands[i].hung || stands[i].borne || stands[i].type->held) continue;
        const Box box = box_of(bodies, stands[i]);
        beside_[i] = !shows_box({static_cast<float>(box.left), static_cast<float>(box.top), static_cast<float>(box.right), static_cast<float>(box.bottom)}, box.low, box.high);
    }
    size_t used = 0;
    rooms.each([&](const RoomModel& room) {
        const Rectangle all{static_cast<float>(room.left) - kBeside, static_cast<float>(room.top) - kBeside, static_cast<float>(room.right) + kBeside, static_cast<float>(room.bottom) + kBeside};
        if (used == rests_.size()) rests_.emplace_back();
        Rest& rest = rests_[used++];
        rest.room = &room;
        rest.left_out.clear();
        const auto take = [&](const Props::Whole& whole) {
            for (uint32_t i = whole.first; i < whole.first + whole.count; i++) rest.left_out.add(room.props.quads[i].first, room.props.quads[i].count);
        };
        for (const Props::Whole& whole : room.props.wholes) {
            if (!shows_box(whole.place, static_cast<double>(whole.low), static_cast<double>(whole.high))) take(whole);
        }
        rest.left_out.join();
        rest.left_out.only_from(kWorth);
        for (const Piece& one : all_) {
            if (one.room == &room) take(room.props.wholes[one.whole]);
        }
        rest.left_out.join();
        const double first = static_cast<double>(all.top), last = static_cast<double>(all.bottom);
        rest.north = last, rest.south = first;
        for (double row = first; row < last; row += kStrip) {
            if (!sees({all.left, static_cast<float>(row), all.right, static_cast<float>(row + kStrip)}, kDeep, kHigh, leans(kHigh))) continue;
            rest.north = std::min(rest.north, row - kStrip);
            rest.south = row + 2 * kStrip;
        }
    });
    rests_.resize(used);
}

}  // namespace beyond
