#include "view/near_ground.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/camera.h"
#include "view/rooms.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {
constexpr float kKept = 40;      // pixels: only when a part lies so much further away it is given back, or whoever goes to and fro would have it made again and again
constexpr float kRises = 1 / 24.0f;  // in a step
}  // namespace

Rectangle NearGround::place_of(const GroundCast& ground, int part) {
    const float left = ground.x + static_cast<float>(part % ground.across() * GroundCast::kPart), top = ground.y + static_cast<float>(part / ground.across() * GroundCast::kPart);
    return {left, top, std::min(left + GroundCast::kPart, ground.x + static_cast<float>(ground.width)), std::min(top + GroundCast::kPart, ground.y + static_cast<float>(ground.height))};
}

float NearGround::away(const GroundCast& ground, int part) const {
    const Rectangle place = place_of(ground, part);
    return std::hypot(std::max({place.left - x_, x_ - place.right, 0.0f}), std::max({place.top - y_, y_ - place.bottom, 0.0f}));
}

bool NearGround::has(const GroundCast& ground, int part) const {
    return (made_ && of_.get() == &ground && made_->part == part) || std::any_of(parts_.begin(), parts_.end(), [&](const Part& one) { return one.of.get() == &ground && one.part == part; });
}

void NearGround::remove(size_t number) {
    if (parts_[number].mesh) graphics_.remove_block(parts_[number].mesh);
    parts_.erase(parts_.begin() + static_cast<ptrdiff_t>(number));
}

void NearGround::clear() {
    while (!parts_.empty()) remove(parts_.size() - 1);
    next_ = {}, made_.reset(), of_.reset();
}

size_t NearGround::bytes() const {
    size_t bytes = 0;
    for (const Part& part : parts_) bytes += part.mesh ? graphics_.bytes_of(part.mesh) : 0;
    return bytes;
}

void NearGround::let_go(const RoomModels& rooms) {
    if (parts_.empty() && !made_) return;
    const auto is_there = [&](const GroundCast* ground) {
        bool found = false;
        rooms.each_model([&](const RoomModel& room) { found = found || room.ground[0].cast.get() == ground || room.ground[1].cast.get() == ground; });
        return found;
    };
    for (size_t number = parts_.size(); number-- > 0;) {
        if (!is_there(parts_[number].of.get())) remove(number);
    }
    if (made_ && !is_there(of_.get())) made_.reset(), of_.reset();
    next_ = {};
}

void NearGround::go_to(const RoomModels& rooms, double x, double y, int passed) {
    x_ = static_cast<float>(x), y_ = static_cast<float>(y);
    let_go(rooms);
    for (size_t number = parts_.size(); number-- > 0;) {
        parts_[number].risen = std::min(parts_[number].risen + kRises * static_cast<float>(passed), 1.0f);
        if (away(*parts_[number].of, parts_[number].part) > kTill + kKept) remove(number);
    }
    if (made_ && away(*of_, made_->part) > kTill + kKept) made_.reset(), of_.reset();
    find_next(rooms);
}

void NearGround::find_next(const RoomModels& rooms) {
    next_ = {};
    float nearest = kTill;
    rooms.each_model([&](const RoomModel& room) {
        for (const GroundModel& floor : room.ground) {
            if (!floor.cast) continue;
            const int parts = floor.cast->across() * floor.cast->down();
            for (int part = 0; part < parts; part++) {
                const float far = away(*floor.cast, part);
                if (far < nearest && !has(*floor.cast, part)) nearest = far, next_ = {floor.cast, part};
            }
        }
    });
}

bool NearGround::step() {
    if (!made_) {
        if (next_.part < 0) return false;
        made_ = std::make_unique<GroundCast::Making>(next_.of->begin(next_.part));
        of_ = std::move(next_.of);
        next_ = {};
        return true;
    }
    if (of_->step(*made_)) return true;
    // One without any quads is there, too, or it would be made again and again.
    const uint32_t quads = static_cast<uint32_t>(made_->corners.size() / 4);
    Part part{std::move(of_), made_->part, quads > 0 ? graphics_.add_mesh(made_->corners.data(), quads, true) : 0, {}, 0};
    std::copy(std::begin(made_->until), std::end(made_->until), part.until);
    parts_.push_back(std::move(part));
    made_.reset();
    return true;
}

void NearGround::draw(const GroundCast& ground, const TiltedCamera& camera, GroundCast::Layer layer, int picture) const {
    constexpr float kBeside = 16;  // A stone belongs to the part in which its middle lies.
    constexpr double kLow = -1, kHigh = 4;
    float told = -1;
    for (const Part& part : parts_) {
        const uint32_t first = layer == GroundCast::kEarth ? 0 : part.until[layer - 1], count = part.until[layer] - first;
        if (part.of.get() != &ground || count == 0) continue;
        const Rectangle place = place_of(ground, part.part);
        if (!camera.sees({place.left - kBeside, place.top - kBeside, place.right + kBeside, place.bottom + kBeside}, static_cast<double>(ground.floor) + kLow, static_cast<double>(ground.floor + ground.highest) + kHigh)) continue;
        // As long as it rises it is as if he was further away.
        if (part.risen != told) put(graphics_, "Nearby", {x_, y_, kFrom - (1 - (told = part.risen)) * (kTill - kFrom), 1 / (kTill - kFrom)});
        graphics_.draw_mesh(part.mesh, first, count, picture);
    }
    if (told >= 0) put(graphics_, "Nearby", {0, 0, 0, 0});
}

}  // namespace beyond
