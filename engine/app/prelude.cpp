#include "app/prelude.h"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <system_error>
#include <vector>

#include "app/arrival.h"
#include "app/pack.h"
#include "app/shader_work.h"
#include "app/version.h"
#include "core/log.h"
#include "system/clock.h"
#include "system/device.h"
#include "system/own_program.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "system/shader_process.h"
#include "system/window.h"
#include "view/quality.h"

namespace beyond {

namespace {

FirstDisplay display_for(const Options& options) {
    // The test uses an explicit home and never a player's folder.
#if defined(_WIN64) || (defined(__linux__) && !defined(__ANDROID__))
    if (!options.data.empty() && environment("BEYOND_TEST_PRELUDE") == "1") return {0x1002, 1, 1, true};
#endif
#if defined(_WIN64)
    return first_display();
#else
    (void)options;
    return {};
#endif
}

std::string stamp(const std::string& program, const FirstDisplay& display, int quality, bool bright) {
    namespace fs = std::filesystem;
    const auto path = fs::u8path(program);
    std::error_code error;
    const auto date = fs::last_write_time(path, error);
    if (error) return {};
    const auto size = fs::file_size(path, error);
    if (error || !size) return {};
    return std::string(version()) + " " + std::to_string(size) + " " + std::to_string(date.time_since_epoch().count()) + " " +
           std::to_string(display.device) + " " + std::to_string(display.driver) + " " + std::to_string(quality) + (bright ? " HDR\n" : " SDR\n");
}

struct Child {
    ShaderProcess process;
    double began = 0;
    bool ended = false, greeted = false;
    int quality = 0, percent = 0, count = 0;

    bool take(int index, int& chosen) {
        if (ended) return true;
        std::vector<uint8_t> answers;
        const auto state = process.read(answers);
        for (const int value : answers) {
            if (!greeted) {
                if (value != 0) return false;
                greeted = true;
            } else if (!quality) {
                if (value < 1 || value > kQualities || (chosen && value != chosen)) return false;
                quality = chosen = value;
            } else {
                if (value < kFirstPercent + percent || value > kFirstPercent + 100) return false;
                percent = value - kFirstPercent;
                count++;
            }
        }
        if (state == ShaderProcess::kBusy) return true;
        ended = true;
        const bool good = state == ShaderProcess::kEnded && percent == 100;
        log_line("Prelude: child %d %s after %.3f seconds, %d programs in quality %d", index + 1, good ? "finished" : "failed", Clock::now() - began, count, quality);
        return good;
    }
};

bool prepare(const std::string& program, const std::string& pack, const FirstDisplay& display, int quality, bool bright, FirstWindow& light, double until) {
    const int count = std::clamp(SDL_GetCPUCount() / 4, 2, kMostChildren);
    log_line("Prelude: %d children for %d x %d, %s", count, display.width, display.height, bright ? "HDR" : "ordinary colours");
    std::array<Child, kMostChildren> children;
    int started = 0;
    while (!light.closed() && Clock::now() < until) {
        if (light.failed()) return false;
        // With Automatic only the first may start until its chip test has chosen for all of them.
        while (started < count && (!started || quality)) {
            if (light.closed() || Clock::now() >= until) return false;
            Child& child = children[static_cast<size_t>(started)];
            child.began = Clock::now();
            if (!child.process.start(program, {std::to_string(started), std::to_string(count), std::to_string(quality), bright ? "1" : "0",
                                               std::to_string(display.width), std::to_string(display.height), pack})) {
                log_line("Prelude: could not start child %d", started + 1);
                return false;
            }
            started++;
        }
        int done = 0, progress = 0;
        for (int i = 0; i < started; i++) {
            Child& child = children[static_cast<size_t>(i)];
            if (!child.take(i, quality)) return false;
            done += child.ended;
            progress += child.percent;
        }
        light.show(progress / count);
        if (done == count) return true;
        Clock::sleep(0.01);
    }
    log_line("Prelude: %s", light.closed() ? "closed by the player" : "time is up");
    return false;
}

}  // namespace

bool Prelude::start(const Options& options, int quality, const WindowSettings& settings, const Pack& pack) {
    if (quality < 0 || options.crashed || options.keep.empty() || !pack.bytes().size || options.head_start == "none") return true;
    const FirstDisplay device = display_for(options);
    if (device.vendor != 0x1002 || memory_of_device() < 4096) return true;
    if (!device.driver) {
        log_line("Prelude: Windows did not give the Radeon driver version");
        return true;
    }
    Arrival::Request request;
    request.folder = options.folder;
    if (!Arrival::is_there(request)) return true;

    const bool bright = device.hdr && settings.hdr.wanted && !settings.hdr.is_away;
    const std::string program = program_file(), mark = options.keep + "/prepared-shaders.txt";
    const std::string wanted = stamp(program, device, quality, bright);
    if (wanted.empty()) return true;
    std::vector<uint8_t> previous;
    if (file_size(mark) == wanted.size() && read_file(mark, previous) && std::equal(previous.begin(), previous.end(), wanted.begin(), wanted.end())) {
        log_line("Prelude: already tried on an earlier start");
        return true;
    }

    began_ = Clock::now();
    FirstDisplay display = device;
    const std::string file = pack.bytes().data == own_pack().data ? std::string() : pack.name();
    const bool ready = light_.start(settings, display) && prepare(program, file, display, quality, bright, light_, began_ + 40);
    log_line("Prelude: %.3f seconds, %s", Clock::now() - began_, ready ? "prepared" : light_.closed() ? "cancelled" : "leaving it to the game");
    if (light_.closed()) return false;
    // Even after a failure the ordinary start fills the driver's cache. Never impose the same timeout at every start.
    std::string error;
    if (!write_file(mark, {reinterpret_cast<const uint8_t*>(wanted.data()), wanted.size()}, error)) log_line("Prelude: %s", error.c_str());
    return true;
}

void Prelude::first_picture() {
    if (began_ == 0) return;
    light_.stop();
    log_line("Prelude: first picture in the game window after %.3f seconds", Clock::now() - began_);
    began_ = 0;
}

}  // namespace beyond
