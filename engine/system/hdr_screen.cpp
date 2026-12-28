#include "system/hdr_screen.h"

#include <SDL.h>

#include <cstdio>

namespace beyond {

using namespace vulkan;

namespace {
constexpr uint64_t kMoment = 250000000, kLong = 2000000000;  // nanoseconds
}

bool HdrScreen::fail(const char* what, int answer) {
    char text[200];
    std::snprintf(text, sizeof text, answer ? "%s (%d)" : "%s", what, answer);
    reason_ = text;
    return false;
}

bool HdrScreen::open(SDL_Window* window, bool ordinary, std::string& reason) {
    close();
    window_ = window;
    ordinary_ = ordinary;
    if (!opengl_.load()) {
        fail("OpenGL cannot share memory with Vulkan");
    } else if (load_vulkan() && make_instance() && make_surface() && find_chip() && find_format() && make_device() && make_swapchain() && make_pictures()) {
        reason_.clear();
        return true;
    }
    reason = reason_;
    close();
    reason_ = reason;
    return false;
}

void HdrScreen::close() {
    if (device_) {
        opengl_.Finish();
        vulkan_.DeviceWaitIdle(device_);
        drop_pictures();
        drop_swapchain();
        for (const Copy& copy : copies_) {
            if (copy.place_free) vulkan_.DestroySemaphore(device_, copy.place_free, nullptr);
            if (copy.done) vulkan_.DestroyFence(device_, copy.done, nullptr);
        }
        if (times_) vulkan_.DestroyQueryPool(device_, times_, nullptr);
        if (pool_) vulkan_.DestroyCommandPool(device_, pool_, nullptr);  // and all its buffers
        vulkan_.DestroyDevice(device_, nullptr);
    }
    if (surface_) vulkan_.DestroySurfaceKHR(instance_, surface_, nullptr);
    if (instance_) vulkan_.DestroyInstance(instance_, nullptr);
    const std::string reason = reason_;
    *this = {};
    reason_ = reason;
}

std::string HdrScreen::description() const {
    char text[400];
    std::snprintf(text, sizeof text, "%s copies %d x %d pixels, %s, %d places%s", chip_name_.c_str(), width(), height(),
                  ordinary_                         ? "ordinary colours"
                  : format_.format == kFormatRgb10 ? "HDR10 with red first"
                                                   : "HDR10 with blue first",
                  static_cast<int>(places_.size()), can_wait_ ? "" : ", and nobody says when a picture is shown");
    return text;
}

// --- Picture after picture -----------------------------------------------------------------------------------------------

bool HdrScreen::follow_window() {
    int across = 0, down = 0;
    SDL_GL_GetDrawableSize(window_, &across, &down);
    if (!stale_ && across == window_width_ && down == window_height_) return true;
    const Extent2D before = size_;
    opengl_.Finish();
    vulkan_.DeviceWaitIdle(device_);
    if (!make_swapchain()) return false;
    if (size_.width == before.width && size_.height == before.height) return true;
    drop_pictures();
    return make_pictures();
}

uint32_t HdrScreen::begin() {
    if (!device_ || !follow_window()) return 0;
    Shared& picture = pictures_[next_];
    if (picture.is_vulkans) {
        SubmitInfo submit;
        submit.buffer_count = 1;
        submit.buffers = &picture.give_back;
        submit.signal_count = 1;
        submit.signals = &picture.copied;
        if (const int answer = vulkan_.QueueSubmit(queue_, 1, &submit, 0)) {
            fail("the chip takes no commands of Vulkan", answer);
            return 0;
        }
        opengl_.WaitSemaphoreEXT(picture.gl_copied, 0, nullptr, 1, &picture.texture, &shared_gl::kLayoutCopySource);
        picture.is_vulkans = false;
        if (last_ == next_) last_ = -1;
    }
    return picture.texture;
}

bool HdrScreen::show() {
    if (!device_) return false;
    opengl_.Flush();  // the chip begins with the picture while the program waits for a place
    uint32_t place = 0;
    bool free = false;
    if (!take_place(place, free)) return false;
    if (!free) return true;
    Shared& picture = pictures_[next_];
    opengl_.SignalSemaphoreEXT(picture.gl_drawn, 0, nullptr, 1, &picture.texture, &shared_gl::kLayoutCopySource);
    opengl_.Flush();
    opengl_.GetError();  // OpenGL may have a thread of its own, and has to be through with that when Vulkan waits for the signal
    picture.is_vulkans = true;
    last_ = next_;
    next_ = (next_ + 1) % kPictures;
    return copy_to(place, picture, true);
}

bool HdrScreen::show_again() {
    if (!device_ || last_ < 0) return false;
    uint32_t place = 0;
    bool free = false;
    if (!take_place(place, free)) return false;
    return free ? copy_to(place, pictures_[last_], false) : true;
}

// Waits for a place of the swapchain that is free. False if there will be none any more. `free` is false if there is none now, because nobody
// looks at the window or because its size has changed.
bool HdrScreen::take_place(uint32_t& place, bool& free) {
    const Copy& copy = copies_[copy_];
    if (const int answer = vulkan_.WaitForFences(device_, 1, &copy.done, 1, kLong)) return fail("the chip does not answer", answer);
    for (int tries = 0; tries < 2; tries++) {
        const int answer = vulkan_.AcquireNextImageKHR(device_, swapchain_, kMoment, copy.place_free, 0, &place);
        free = answer == kSuccess || answer == kSuboptimal;
        if (free || answer == kTimeout || answer == kNotReady) return true;
        if (answer != kOutOfDate) return fail("the window takes no picture", answer);
        const Extent2D before = size_;
        vulkan_.DeviceWaitIdle(device_);
        if (!make_swapchain()) return false;
        if (size_.width == before.width && size_.height == before.height) continue;
        size_ = before;  // begin() makes pictures with the new one
        stale_ = true;
        break;
    }
    return true;
}

bool HdrScreen::copy_to(uint32_t place, const Shared& picture, bool drawn_now) {
    const uint32_t number = copy_;
    Copy& copy = copies_[number];
    copy_ = (copy_ + 1) % kPictures;
    read_time(copy);
    vulkan_.ResetFences(device_, 1, &copy.done);

    const CommandBufferBeginInfo begin;
    vulkan_.BeginCommandBuffer(copy.commands, &begin);
    copy.timed = times_ != 0;
    if (times_) {
        vulkan_.CmdResetQueryPool(copy.commands, times_, 2 * number, 2);
        vulkan_.CmdWriteTimestamp(copy.commands, kStageTop, times_, 2 * number);
    }
    ImageMemoryBarrier barriers[2];
    ImageMemoryBarrier &to = barriers[0], &from = barriers[1];
    to.access_after = kWrites;
    to.layout_after = kLayoutCopyTarget;
    to.image = places_[place];
    from.access_after = kReads;
    from.layout_before = from.layout_after = kLayoutCopySource;
    from.family_before = kOutsideFamily;
    from.family_after = family_;
    from.image = picture.image;
    vulkan_.CmdPipelineBarrier(copy.commands, kStageCopy, kStageCopy, 0, 0, nullptr, 0, nullptr, drawn_now ? 2 : 1, barriers);
    if (format_.format == kFormatRgb10 || format_.format == kFormatRgba8) {
        ImageCopy part;
        part.size = {size_.width, size_.height, 1};
        vulkan_.CmdCopyImage(copy.commands, picture.image, kLayoutCopySource, to.image, kLayoutCopyTarget, 1, &part);
    } else {  // with red and blue in the other order
        ImageBlit part;
        part.from_corners[1] = part.to_corners[1] = {static_cast<int32_t>(size_.width), static_cast<int32_t>(size_.height), 1};
        vulkan_.CmdBlitImage(copy.commands, picture.image, kLayoutCopySource, to.image, kLayoutCopyTarget, 1, &part, 0);
    }
    to.access_before = kWrites;
    to.access_after = 0;
    to.layout_before = kLayoutCopyTarget;
    to.layout_after = kLayoutPresent;
    vulkan_.CmdPipelineBarrier(copy.commands, kStageCopy, kStageBottom, 0, 0, nullptr, 0, nullptr, 1, &to);
    if (times_) vulkan_.CmdWriteTimestamp(copy.commands, kStageBottom, times_, 2 * number + 1);
    if (const int answer = vulkan_.EndCommandBuffer(copy.commands)) return fail("Vulkan takes no commands", answer);

    const Semaphore waits[] = {copy.place_free, picture.drawn};
    constexpr uint32_t kStages[] = {kStageCopy, kStageCopy};
    SubmitInfo submit;
    submit.wait_count = drawn_now ? 2 : 1;
    submit.waits = waits;
    submit.wait_stages = kStages;
    submit.buffer_count = 1;
    submit.buffers = &copy.commands;
    submit.signal_count = 1;
    submit.signals = &ready_[place];
    if (const int answer = vulkan_.QueueSubmit(queue_, 1, &submit, copy.done)) return fail("the chip takes no commands of Vulkan", answer);

    shown_++;
    PresentId id;
    id.swapchain_count = 1;
    id.ids = &shown_;
    PresentInfo present;
    if (can_wait_) present.next = &id;
    present.wait_count = 1;
    present.waits = &ready_[place];
    present.swapchain_count = 1;
    present.swapchains = &swapchain_;
    present.images = &place;
    int answer = vulkan_.QueuePresentKHR(queue_, &present);
    // Never more than one picture waits, or what a player does would be seen later.
    if (answer >= 0 && can_wait_ && shown_ > 1) answer = vulkan_.WaitForPresentKHR(device_, swapchain_, shown_ - 1, kMoment);
    if (answer == kOutOfDate) stale_ = true;
    return answer >= 0 || answer == kOutOfDate ? true : fail("the window takes no picture", answer);
}

void HdrScreen::read_time(Copy& copy) {
    uint64_t steps[2];
    constexpr uint32_t k64Bits = 1;
    const uint32_t first = static_cast<uint32_t>(2 * (&copy - copies_));
    if (!copy.timed || vulkan_.GetQueryPoolResults(device_, times_, first, 2, sizeof steps, steps, sizeof *steps, k64Bits)) return;
    copy_time_ = static_cast<double>(steps[1] - steps[0]) * static_cast<double>(period_) / 1e6;
}

void HdrScreen::announce(const HdrDisplay& display, float brightest, float whole) {
    metadata_.red = {display.red.x, display.red.y};
    metadata_.green = {display.green.x, display.green.y};
    metadata_.blue = {display.blue.x, display.blue.y};
    metadata_.white = {display.neutral.x, display.neutral.y};
    metadata_.brightest = metadata_.brightest_content = brightest;
    metadata_.brightest_mean = whole;
    announced_ = true;
    announce_again();
}

void HdrScreen::announce_again() {
    if (vulkan_.SetHdrMetadataEXT && swapchain_) vulkan_.SetHdrMetadataEXT(device_, 1, &swapchain_, &metadata_);
}

}  // namespace beyond
