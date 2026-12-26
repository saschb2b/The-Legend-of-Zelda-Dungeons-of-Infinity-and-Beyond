#include "app/updates.h"

#include <utility>

#include "core/log.h"
#include "system/clock.h"
#include "system/platform.h"

namespace beyond {

UpdateSteps::Platform Updates::this_platform() {
    using Way = UpdateSteps::Way;
#if defined(__EMSCRIPTEN__)
    return {Way::kReloads, "", ""};
#elif defined(__ANDROID__)
    return {Way::kOpensPage, "Dungeons-of-Infinity-and-Beyond-Android.apk", ""};
#elif defined(__IPHONEOS__)
    return {Way::kOpensPage, "Dungeons-of-Infinity-and-Beyond-iOS.ipa", "", "SideStore or AltStore brings it."};
#elif defined(__APPLE__)
    return {Way::kOpensPage, "Dungeons-of-Infinity-and-Beyond-macOS.dmg", ""};
#elif defined(_WIN32)
    return {Way::kReplaces, "Dungeons-of-Infinity-and-Beyond-Windows.zip", "Dungeons of Infinity and Beyond.exe"};
#elif defined(__SWITCH__)
    return {Way::kReplaces, "Dungeons-of-Infinity-and-Beyond-Switch.nro", ""};
#elif defined(__aarch64__)
    return {Way::kReplaces, "Dungeons-of-Infinity-and-Beyond-PortMaster.zip", "dungeonsofinfinityandbeyond/beyond.aarch64"};
#else
    // Whoever has unpacked an AppImage or built the program brings the new one, too.
    return {app_image().empty() ? Way::kOpensPage : Way::kReplaces, "Dungeons-of-Infinity-and-Beyond-Linux.AppImage", ""};
#endif
}

void Updates::start(Request request) {
    request_ = std::move(request);
    steps_ = std::make_unique<UpdateSteps>(request_.version, request_.platform);
    if (request_.address.empty() || request_.program.empty()) return;
    // What is still there from the last time: the version before this one, and what a program had loaded that was ended in the middle. But
    // another window may be loading right now.
    if (!lock_.take_file(request_.program)) return;
    remove_replaced_program(request_.program);
    remove_file(new_place());
    remove_file(new_place() + ".new");
    lock_.let_go();
}

void Updates::stop() {
    if (!steps_) return;
    if (!restarts()) clear();
    download_.stop();
    trial_.stop();
}

// Nothing is left of what was loading.
void Updates::clear() {
    download_.stop();
    trial_.stop();
    loads_ = tries_ = false;
    list_ = {};
    fresh_.reset();
    if (holds_) remove_file(new_place());
    holds_ = false;
    lock_.let_go();
}

void Updates::work(AboutProgram& about, double seconds) {
    if (!steps_) return;
    const bool asked = !about.asked.empty();
    for (const std::string& action : std::exchange(about.asked, {})) steps_->ask(action);
    const UpdateSteps::Do task = steps_->next(Clock::now());
    if (!asked && task == UpdateSteps::kNothing && !loads_ && !tries_) return;
    begin(task);
    const double end = Clock::now() + seconds;
    while (loads_ && Clock::now() < end && take()) {
    }
    if (tries_ && !trial_.runs()) {
        tries_ = false;
        steps_->tried(trial_.good());
        if (!trial_.good()) clear();
    }
    about.update = steps_->state();
}

void Updates::begin(UpdateSteps::Do task) {
    std::string error;
    switch (task) {
        case UpdateSteps::kNothing: return;
        case UpdateSteps::kStop: return clear();
        case UpdateSteps::kOpenPage:
            open_page(steps_->page());
            return;
        case UpdateSteps::kLoadList:
            clear();
            if (request_.address.empty()) return fail("This copy of the game does not look for new versions.");
            download_.start(request_.address);
            break;
        case UpdateSteps::kLoadFile:
            clear();
            if (request_.program.empty()) return fail("This program cannot replace itself. The new version is on the page of the game.");
            holds_ = lock_.take_file(request_.program);
            if (!holds_) return fail("Another window is loading the new version.");
            fresh_ = std::make_unique<NewProgram>();
            if (!fresh_->start(steps_->file(), steps_->platform().program, new_place(), error)) return fail(error);
            download_.start(steps_->file().address);
            break;
        case UpdateSteps::kGoOn: download_.start(steps_->file().address, fresh_->received()); break;
        case UpdateSteps::kTry:
            tries_ = true;
            trial_.start(new_place());
            return;
    }
    loads_ = true;
}

// The next piece. False if there is none at the moment, or no more.
bool Updates::take() {
    constexpr size_t kLongestList = 32 * 1024 * 1024;
    const Bytes bytes = download_.take();
    const bool ended = !download_.running();
    std::string error;
    if (fresh_) {
        if (bytes.size > 0 && !fresh_->put(bytes, error)) return fail(error), false;
        steps_->arrived(fresh_->received());
    } else {
        list_.append(reinterpret_cast<const char*>(bytes.data), bytes.size);
        if (list_.size() > kLongestList) return fail("The server says too much. Please try again later."), false;
    }
    if (!ended) return bytes.size > 0;
    loads_ = false;
    if (download_.problem() != Download::Problem::kNone) {
        steps_->broke_off(download_.problem(), Clock::now());
        if (steps_->state().state == "error") clear();
    } else if (fresh_) {
        end_file();
    } else {
        end_list();
    }
    return false;
}

// The list says which checksum a new version has. So it has to come from the right server, or everything else would prove nothing.
void Updates::end_list() {
    if (!download_.proven()) return fail("This device cannot check who sends a new version, so it does not take any.");
    steps_->listed(std::exchange(list_, {}));
}

void Updates::end_file() {
    std::string error;
    if (!fresh_->finish(error)) return fail(error);
    fresh_.reset();
    steps_->stored();
}

void Updates::fail(const std::string& reason) {
    log_line("no new version: %s", reason.c_str());
    clear();
    steps_->failed(reason);
}

void Updates::take_place() {
    if (request_.platform.way != UpdateSteps::Way::kReplaces) return;
    std::string error;
    if (!replace_program(request_.program, new_place(), error)) {
        log_line("the new version cannot take the place of %s: %s", request_.program.c_str(), error.c_str());
        remove_file(new_place());
    }
    lock_.let_go();  // the new version looks for what is left here
}

void Updates::restart(char** arguments) {
    if (!start_again(request_.program, arguments)) log_line("%s cannot be started again", request_.program.c_str());
}

}  // namespace beyond
