#include "view/roaming_shade.h"

#include <algorithm>
#include <cmath>

#include "view/atlas.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kSteps = 2;          // of a page for a pixel of height
constexpr float kFlame = 4;          // half of its size
constexpr float kBegins = 5;         // so close to it nothing is in its way,
constexpr float kDoorway = 30;       // or as far as its way through a door is, past the frame of that,
constexpr float kOwn = 2.5f;         // and so close to a place only what that belongs to
constexpr int kTaps = 3, kMostSteps = 28;
constexpr float kInPlaces = 24;      // of a reach
constexpr float kNarrowest = 3;      // pixels between two of these
constexpr float kLeast = 0.02f;      // A lamp that is weaker throws nothing.

}  // namespace

void RoamingShade::close() {
    for (const Page& page : pages_) graphics_.remove_texture(page.texture);
    pages_.clear();
    roamers_.clear();
}

float RoamingShade::reach_of(int lamp) const {
    const auto found = std::find_if(roamers_.begin(), roamers_.end(), [&](const Roamer& one) { return one.lamp == lamp; });
    return found == roamers_.end() ? 0 : found->reach;
}

void RoamingShade::find(const Lamps& lamps) {
    roamers_.clear();
    const auto is_gone = [&](const Page& page) {
        bool there = false;
        rooms_.each_model([&](const RoomModel& room) { there = there || room.serial == page.serial; });
        if (!there) graphics_.remove_texture(page.texture);
        return !there;
    };
    pages_.erase(std::remove_if(pages_.begin(), pages_.end(), is_gone), pages_.end());
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lamps.at(i);
        if (lamp.broad || lamp.sum() < kLeast) continue;
        const RoomModel* const own = rooms_.room_at(lamp.x, lamp.y);
        if (!own || (lamp.fixed && !lamp.swings && own->relief.walls)) continue;
        add_lamp(i, lamp, *own, true);
        // It shines through a door into the next room as well, or that would change at once when somebody carries it there.
        rooms_.each([&](const RoomModel& room) {
            if (&room != own) add_lamp(i, lamp, room, false);
        });
    }
}

void RoamingShade::add_lamp(int number, const Lamp& lamp, const RoomModel& room, bool inside) {
    const float reach = room.relief.walls ? lamp.wide() : lamp.reach;
    const float across = std::max({static_cast<float>(room.left) - lamp.x, lamp.x - static_cast<float>(room.right), 0.0f});
    const float down = std::max({static_cast<float>(room.top) - lamp.y, lamp.y - static_cast<float>(room.bottom), 0.0f});
    if (std::hypot(across, down) >= reach) return;
    const bool enters = inside && lamp.enters;
    for (const bool upper : {false, true}) {
        if (upper ? room.relief.tall : !room.relief.tall && !room.relief.below && room.relief.depths.empty()) continue;
        Roamer roamer{number, upper, lamp.x, lamp.y, lamp.z - (upper ? 0 : kLowerFloor), reach, enters ? kDoorway : kBegins, page_of(room, upper, enters)};
        if (inside && !enters && roamer.high > 0) {
            const auto over = [&](float x, float y) { return pages_[static_cast<size_t>(roamer.page)].at(x, y, 0) - roamer.high; };
            come_out(roamer.x, roamer.y, over);
            // One that is still deep in something shines out of it, as one that enters does.
            if (over(roamer.x, roamer.y) > 0) {
                roamer.page = page_of(room, upper, true);
                roamer.begins = kDoorway;
            }
        }
        roamers_.push_back(roamer);
    }
}

int RoamingShade::page_of(const RoomModel& room, bool upper, bool open) {
    const auto found = std::find_if(pages_.begin(), pages_.end(), [&](const Page& page) { return page.serial == room.serial && page.upper == upper && page.open == open; });
    if (found != pages_.end()) return static_cast<int>(found - pages_.begin());
    const HeightMap& heights = upper ? room.heights.upper : room.heights.lower;
    Page page;
    page.serial = room.serial;
    page.upper = upper;
    page.open = open;
    page.left = heights.x;
    page.top = heights.y;
    page.columns = std::max(heights.width / kCoarse, 1);
    page.rows = std::max(heights.height / kCoarse, 1);
    page.ends.assign(static_cast<size_t>(page.columns * page.rows) * 4, 0);
    const auto as_byte = [](int height) { return static_cast<uint8_t>(std::clamp(static_cast<float>(height) * (kSteps / HeightMap::kSteps) + 0.5f, 0.0f, 255.0f)); };
    for (int row = 0; row < (heights.rises.empty() ? 0 : page.rows); row++) {
        for (int column = 0; column < page.columns; column++) {
            int high = 0, low = HeightMap::kOpen;  // As high as it is in the middle: a wall that leans back would be too close to whoever stands before it.
            for (int i = 0; i < kCoarse * kCoarse; i++) {
                const size_t place = static_cast<size_t>(row * kCoarse + i / kCoarse) * static_cast<size_t>(heights.width) + static_cast<size_t>(column * kCoarse + i % kCoarse);
                const int there = heights.for_lamps()[place];
                high += open && !(there & HeightMap::kHasFloor) ? 0 : there;
                low = std::min(low, heights.under.empty() ? 0 : static_cast<int>(heights.under[place]));
            }
            uint8_t* const to = &page.ends[static_cast<size_t>(row * page.columns + column) * 4];
            high /= kCoarse * kCoarse;
            to[0] = as_byte(high);
            to[1] = as_byte(std::min(low, high));
        }
    }
    page.texture = graphics_.add_empty_texture(page.columns, page.rows, false);
    graphics_.fill_texture(page.texture, 0, page.rows, page.ends.data());
    pages_.push_back(std::move(page));
    return static_cast<int>(pages_.size()) - 1;
}

bool RoamingShade::Page::has(float x, float y) const {
    return x >= left && y >= top && x < left + static_cast<float>(columns * kCoarse) && y < top + static_cast<float>(rows * kCoarse);
}

// Outside it is as at its edge: from there light only comes in where that is open.
float RoamingShade::Page::at(float x, float y, int which) const {
    const float across = std::clamp((x - left) / kCoarse - 0.5f, 0.0f, static_cast<float>(columns - 1)), down = std::clamp((y - top) / kCoarse - 0.5f, 0.0f, static_cast<float>(rows - 1));
    const int column = static_cast<int>(across), row = static_cast<int>(down), beside = column + 1 < columns ? 4 : 0, below = row + 1 < rows ? columns * 4 : 0;
    const uint8_t* const here = &ends[static_cast<size_t>(row * columns + column) * 4 + static_cast<size_t>(which)];
    const float part = across - static_cast<float>(column), under = down - static_cast<float>(row);
    const auto between = [part](uint8_t one, uint8_t other) { return static_cast<float>(one) + (static_cast<float>(other) - static_cast<float>(one)) * part; };
    const float above = between(here[0], here[beside]);
    return (above + (between(here[below], here[below + beside]) - above) * under) / kSteps;
}

void RoamingShade::draw(const Rectangle& seen, const Area& to) const {
    if (roamers_.empty()) return;
    graphics_.set_shader(shaders_[ShaderSet::kRoamingShade]);
    graphics_.set_filter(true);
    for (const Roamer& roamer : roamers_) {
        const Page& page = pages_[static_cast<size_t>(roamer.page)];
        const int width = to.width / 4, picture = roamer.lamp / 4 * 2 + (roamer.upper ? 1 : 0);
        graphics_.set_view(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top, {to.x + picture * width, to.y, width, to.height});
        const float across = 1 / static_cast<float>(page.columns * kCoarse), down = 1 / static_cast<float>(page.rows * kCoarse);
        put(graphics_, "OnHeights", {-page.left * across, -page.top * down, across, down});
        put(graphics_, "Lamp", {roamer.x, roamer.y, roamer.high, roamer.reach});
        put(graphics_, "Begins", roamer.begins);
        const int channel = roamer.lamp % 4;
        put(graphics_, "Whose", {channel == 0 ? 1.0f : 0.0f, channel == 1 ? 1.0f : 0.0f, channel == 2 ? 1.0f : 0.0f, channel == 3 ? 1.0f : 0.0f});
        const float right = page.left + static_cast<float>(page.columns * kCoarse), bottom = page.top + static_cast<float>(page.rows * kCoarse);
        put_part(graphics_, page.texture, {std::max(roamer.x - roamer.reach, page.left), std::max(roamer.y - roamer.reach, page.top), std::min(roamer.x + roamer.reach, right), std::min(roamer.y + roamer.reach, bottom)}, {0, 0, 1, 1});
    }
    graphics_.set_filter(false);
    graphics_.set_shader(-1);
}

// As the shader does it, but with fewer rays and longer steps. It is only for who stands there.
float RoamingShade::until(const Roamer& roamer, float x, float y) const {
    const float close = std::min(FireShade::kHighest / std::max(roamer.high, 1.0f), 1.0f);  // under a high lamp only what stands there keeps light away
    const float across = x - roamer.x, down = y - roamer.y, far = std::max(std::hypot(across, down), 1.0f), apart = std::max(roamer.reach * close / kInPlaces, kNarrowest);
    if (far >= roamer.reach) return 0;
    if (roamer.high <= 0) return 1;  // Nothing of it comes up to here.
    const Page& page = pages_[static_cast<size_t>(roamer.page)];
    float covered = 0, until = 0;
    for (int i = 0; i < kTaps; i++) {
        const float aside = kFlame / far * (static_cast<float>(i) * 2 / (kTaps - 1) - 1), from_x = roamer.x - down * aside, from_y = roamer.y + across * aside;
        const float along_x = (x - from_x) / far, along_y = (y - from_y) / far;
        float one = 0, gone = roamer.begins + std::floor(std::max(far * (1 - close) - roamer.begins, 0.0f) / apart) * apart;
        for (int j = 0; j < kMostSteps; j++, gone += apart) {
            const float counts = std::min((far - kOwn - gone) / apart + 1, 1.0f), further = far / gone;
            if (counts <= 0) break;
            const float at_x = from_x + along_x * gone, at_y = from_y + along_y * gone;
            const float high = page.at(at_x, at_y, 0), ends = high < FireShade::kEndless ? high - FireShade::kFalls * (far - gone) : FireShade::kHighest;
            const float top = std::min({roamer.high + (high - roamer.high) * further, ends, FireShade::kHighest});
            if (top * counts > one) one = std::max(one, top * counts * std::clamp(1.5f - (roamer.high + (page.at(at_x, at_y, 1) - roamer.high) * further) * 0.5f, 0.0f, 1.0f));
        }
        const float there = std::min(one * 0.2f, 1.0f);
        covered += there;
        until += one * there;
    }
    until /= std::max(covered, 0.01f);
    return ShadeOfLamps::until_there(until, covered / kTaps);
}

void RoamingShade::add(ShadeOfLamps& all, double x, double y, bool lower) const {
    for (const Roamer& roamer : roamers_) {
        const float at_x = static_cast<float>(x), at_y = static_cast<float>(y);
        if (roamer.upper == lower || !pages_[static_cast<size_t>(roamer.page)].has(at_x, at_y)) continue;
        float& most = all.until[roamer.lamp];
        most = std::max(most, until(roamer, at_x, at_y));
    }
}

}  // namespace beyond
