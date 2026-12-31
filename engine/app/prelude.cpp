#include "app/prelude.h"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

#include "app/arrival.h"
#include "app/early_shaders.h"
#include "app/home.h"
#include "app/pack.h"
#include "app/shader_work.h"
#include "core/archive.h"
#include "core/log.h"
#include "core/png.h"
#include "language/keys.h"
#include "language/texts.h"
#include "system/clock.h"
#include "system/own_program.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "system/shader_process.h"
#include "system/window.h"
#include "view/fitting.h"
#include "view/quality.h"

namespace beyond {

namespace {

FirstDisplay display_for(const Options& options) {
    // The test uses an explicit home and never a player's folder.
#if (defined(_WIN64) && !defined(BEYOND_XBOX)) || (defined(__linux__) && !defined(__ANDROID__))
    if (!options.data.empty() && environment("BEYOND_TEST_PRELUDE") == "1") {
        const std::string mb = environment("BEYOND_TEST_PRELUDE_MB");
        return {0x1002, 1, 1, true, 0, 0, mb.empty() ? 8192 : std::atoi(mb.c_str())};
    }
#endif
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    return first_display();
#else
    (void)options;
    return {};
#endif
}

std::string stamp(const std::string& program, Bytes pack, const FirstDisplay& display, int quality, bool bright) {
    // AMD's Windows OpenGL cache keys entries by executable path, so an in-place update keeps the cache while a moved copy starts cold.
    uint64_t path_hash = 14695981039346656037ull;
    for (const char ch : program) path_hash = (path_hash ^ static_cast<unsigned char>(ch)) * 1099511628211ull;
    return EarlyShaders::fingerprint(pack, bright) + " " + std::to_string(path_hash) + " " + std::to_string(display.device) + " " +
           std::to_string(display.driver) + " " + std::to_string(quality) + (bright ? " HDR\n" : " SDR\n");
}

struct Child {
    ShaderProcess process;
    double began = 0;
    bool ended = false, greeted = false, finished = false;
    int quality = 0, total = -1, total_low = -1, percent = 0, count = 0;

    bool take(int index, int& chosen, int& all_shaders) {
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
            } else if (total_low < 0) {
                total_low = value;
            } else if (total < 0) {
                total = total_low | (value << 8);
                if (total <= 0) return false;
                if (!all_shaders) all_shaders = total;
            } else if (finished) {
                return false;
            } else if (value == kFinished) {
                finished = true;
            } else {
                if (value < kFirstPercent + percent || value > kFirstPercent + 100) return false;
                percent = value - kFirstPercent;
                count++;
            }
        }
        if (state == ShaderProcess::kBusy) return true;
        ended = true;
        const bool good = state == ShaderProcess::kEnded && finished;
        log_line("Prelude: child %d %s after %.3f seconds, %d programs in quality %d", index + 1, good ? "finished" : "failed", Clock::now() - began, count, quality);
        return good;
    }
};

FirstScene scene_for(Bytes pack, const Texts& texts) {
    FirstScene scene;
    scene.headline = texts.say(text::start_prepares);
    scene.detail = texts.say(text::start_prepares_help);
    scene.count_format = texts.say(text::start_prepares_count, {{value::percent, "{percent}"}, {value::done, "{done}"}, {value::all, "{all}"}});
    scene.still_working = texts.say(text::start_prepares_still);
    scene.calm = (calm_picture() & 1) != 0;
    Archive archive;
    std::string error;
    if (!archive.open(pack, error)) return scene;
    const auto load = [&](const char* name, Pixels& out) {
        const ArchiveEntry* const entry = archive.find(name);
        std::vector<uint8_t> bytes;
        if (entry && archive.read(*entry, bytes, error)) read_png({bytes.data(), bytes.size()}, out);
    };
    load("setup/scene.png", scene.scene);
    load("setup/title.png", scene.title);
    return scene;
}

bool prepare(const std::string& program, const std::string& pack, const FirstDisplay& display, const Home& home, int count, bool bright, FirstWindow& light, double until) {
    int quality = home.for_window(steps_in({display.width, display.height}));
    if (quality && !home.quality()) log_line("Prelude: previous measurement gives quality %d", quality);
    log_line("Prelude: %d children for %d x %d, %s", count, display.width, display.height, bright ? "HDR" : "ordinary colours");
    ShaderQueue queue;
    if (!queue.create()) return false;
    std::array<Child, kMostChildren> children;
    int started = 0, total_shaders = 0;
    while (!light.closed() && Clock::now() < until) {
        if (light.failed()) return false;
        // With Automatic only the first may start until its chip test has chosen for all of them.
        while (started < count && (!started || quality)) {
            if (light.closed() || Clock::now() >= until) return false;
            Child& child = children[static_cast<size_t>(started)];
            child.began = Clock::now();
            if (!child.process.start(program, queue, {std::to_string(quality), bright ? "1" : "0",
                                               std::to_string(display.width), std::to_string(display.height), pack})) {
                log_line("Prelude: could not start child %d", started + 1);
                return false;
            }
            started++;
        }
        int done = 0, progress = 0, done_shaders = 0;
        for (int i = 0; i < started; i++) {
            Child& child = children[static_cast<size_t>(i)];
            if (!child.take(i, quality, total_shaders)) return false;
            done += child.ended;
            progress += child.percent;
            done_shaders += child.count;
        }
        light.show(done == count ? 100 : std::min(progress, 99), done == count && total_shaders > 0 ? total_shaders : done_shaders, total_shaders);
        if (done == count) return true;
        Clock::sleep(0.01);
    }
    log_line("Prelude: %s", light.closed() ? "closed by the player" : "time is up");
    return false;
}

}  // namespace

bool Prelude::start(const Options& options, const Home& home, const WindowSettings& settings, const Pack& pack, const Texts& texts) {
    const int quality = home.quality();
    if (quality < 0 || options.crashed || options.keep.empty() || !pack.bytes().size || options.head_start == "none") return true;
    const FirstDisplay device = display_for(options);
    if (device.vendor != 0x1002) return true;
    if (!device.driver) {
        log_line("Prelude: Windows did not give the Radeon driver version");
        return true;
    }
    Arrival::Request request;
    request.folder = options.folder;
    if (!Arrival::is_there(request)) return true;

    const bool bright = device.hdr && settings.hdr.wanted && !settings.hdr.is_away;
    const std::string program = program_file(), mark = options.keep + "/prepared-shaders.txt";
    const std::string wanted = stamp(program, pack.bytes(), device, quality, bright);
    if (wanted.empty()) return true;
    std::vector<uint8_t> previous;
    if (file_size(mark) == wanted.size() && read_file(mark, previous) && std::equal(previous.begin(), previous.end(), wanted.begin(), wanted.end())) {
        log_line("Prelude: already tried on an earlier start");
        return true;
    }

    // Four processes together took 2.8 GB on the RX 7900 XTX. Leave room for the game itself.
    const int count = std::min(std::clamp(SDL_GetCPUCount() / 4, 2, kMostChildren), (device.available_mb - 1536) / 750);
    if (count < 2) {
        log_line("Prelude: only %d MB available, leaving it to the game", device.available_mb);
        return true;
    }
    began_ = Clock::now();
    FirstDisplay display = device;
    const std::string file = pack.bytes().data == own_pack().data ? std::string() : pack.name();
    const bool ready = light_.start(settings, display, scene_for(pack.bytes(), texts)) &&
                       prepare(program, file, display, home, count, bright, light_, began_ + 40);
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
