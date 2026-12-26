#include "app/app_list.h"

#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "app/releases.h"
#include "app/version.h"
#include "core/log.h"
#include "library/options.h"
#include "system/app_folder.h"
#include "system/clock.h"
#include "system/desktop_entry.h"
#include "system/own_program.h"
#include "system/platform.h"
#include "system/real_files.h"

namespace beyond {

namespace {

namespace fs = std::filesystem;

constexpr const char* kName = "io.github.saschb2b.beyond";
// Says that an entry is ours, and which version has written it.
constexpr const char* kMark = "X-DungeonsOfInfinityAndBeyond-Version";

std::string entry_in(const std::string& data) { return data + "/applications/" + kName + ".desktop"; }
std::string picture_in(const std::string& data) { return data + "/icons/hicolor/256x256/apps/" + kName + ".png"; }
std::string folder_of(const std::string& path) { return path.substr(0, path.rfind('/')); }

DesktopEntry read_entry(const std::string& path) {
    std::vector<uint8_t> file;
    read_file(path, file);
    return DesktopEntry({file.begin(), file.end()});
}

// Our own entry. Empty if somebody else has put something there, and that may also be a link.
DesktopEntry read_ours(const std::string& data) {
    std::error_code unknown;
    const std::string path = entry_in(data);
    DesktopEntry entry(fs::is_regular_file(fs::symlink_status(fs::u8path(path), unknown)) ? read_entry(path) : DesktopEntry({}));
    return entry.get(kMark).empty() ? DesktopEntry({}) : entry;
}

bool is_free(const std::string& path) {
    std::error_code unknown;
    return fs::symlink_status(fs::u8path(path), unknown).type() == fs::file_type::not_found;
}

bool is_hidden(const DesktopEntry& entry) { return entry.is("NoDisplay") || entry.is("Hidden"); }

bool is_same_file(const std::string& one, const std::string& other) {
    std::error_code unknown;
    return fs::equivalent(fs::u8path(one), fs::u8path(other), unknown);
}

bool is_newer(const std::string& version, const std::string& than) {
    Version one = {}, other = {};
    return read_version(version, one) && (!read_version(than, other) || one > other);
}

// Whether the entry starts this file, whatever stands before and behind it, and by whatever way it leads there.
bool starts(const DesktopEntry& entry, const std::string& image) {
    const std::vector<std::string> words = entry.command();
    return std::any_of(words.begin(), words.end(), [&](const std::string& word) {
        return word.find(image) != word.npos || (word[0] == '/' && is_same_file(word, image));
    });
}

// Whether the list has this file already, because another program or the player has put it there.
bool is_there_without_us(const AppList::Request& request) {
    constexpr uintmax_t kMost = 1024 * 1024;  // bytes of an entry
    const std::string ours = entry_in(request.data);
    std::error_code problem, unknown;
    for (fs::directory_iterator file(fs::u8path(folder_of(ours)), problem), end; !problem && file != end; file.increment(problem)) {
        const std::string path = file->path().u8string();
        if (file->path().extension() != ".desktop" || path == ours || !file->is_regular_file(unknown) || file->file_size(unknown) > kMost) continue;
        const DesktopEntry entry = read_entry(path);
        if (starts(entry, request.image) && !is_hidden(entry)) return true;
    }
    return false;
}

// Only what has to change is written, and everything takes its place in one step.
bool put(const std::string& path, const std::vector<uint8_t>& contents, std::string& error) {
    std::vector<uint8_t> before;
    if (read_file(path, before) && before == contents) return true;
    return make_folder(folder_of(path), error) && write_soon(path, {contents.data(), contents.size()}, error);
}

// Writes our entry anew, with the words that lie in the AppImage. `before` is the one that was there, if there was one.
bool write_ours(const AppList::Request& request, const DesktopEntry& before, std::string& error) {
    const std::string picture = picture_in(request.data);
    std::vector<uint8_t> pixels;
    DesktopEntry entry = read_entry(request.inside + "/" + kName + ".desktop");
    if (entry.get("Name").empty() || !read_file(request.inside + "/" + kName + ".png", pixels)) return error = "the AppImage has no entry for it", false;
    if (!DesktopEntry::can_start(request.image) || !DesktopEntry::can_start(picture)) return error = "an entry cannot name its place", false;
    entry.start(request.image);
    if (request.unpacks) entry.set("Exec", entry.get("Exec") + " --appimage-extract-and-run");
    if (starts(before, request.image)) entry.set("Exec", before.get("Exec"));  // The player may have written more there
    entry.set(kMark, request.version);
    const bool is_new = is_free(picture);
    if (is_new || before.get("Icon") == picture) {  // Otherwise somebody else has put it there, and it stays. The desktop finds it by its name
        entry.set("Icon", picture);
        if (!put(picture, pixels, error)) return false;
    }
    if (put(entry_in(request.data), {entry.text().begin(), entry.text().end()}, error)) return true;
    if (is_new) remove_file(picture);
    return false;
}

void remove_ours(const AppList::Request& request, const DesktopEntry& ours) {
    const std::string picture = picture_in(request.data);
    remove_file(entry_in(request.data));
    if (ours.get("Icon") == picture) remove_file(picture);
}

// Flatpak and Snap give a program folders of its own, in which no desktop looks.
bool is_in_sandbox() {
    std::error_code unknown;
    return !environment("SNAP").empty() || fs::exists("/.flatpak-info", unknown);
}

// Empty if there is none, and so is that of an AppImage that takes its own home with it, a folder with its name beside it.
std::string data_folder(const std::string& image) {
    const std::string given = environment("XDG_DATA_HOME"), home = home_folder();
    const std::string data = !given.empty() && given[0] == '/' ? given : home.empty() ? std::string() : home + "/.local/share";
    return data.compare(0, image.size() + 1, image + ".") == 0 ? std::string() : data;
}

}  // namespace

AppList::Request AppList::request_of(const Options& options) {
    const std::string tried = environment("BEYOND_APP_LIST"), image = app_image();
    const bool by_player = options.plain && options.at_home && std::string_view(version()) != "dev" && environment("RECOMPLAUNCHER").empty();
    const std::string data = !tried.empty() ? tried : by_player && !image.empty() && !is_in_sandbox() ? data_folder(image) : std::string();
    if (data.empty() || image.empty()) return {};
    return {image, environment("APPDIR"), data, version(), options.app_list, !is_image_mounted()};
}

AppList::Result AppList::apply(const Request& request) {
    const DesktopEntry ours = read_ours(request.data);
    const std::string by = ours.get(kMark);
    std::error_code unknown;
    const bool is_ours = !by.empty(), is_this = starts(ours, request.image);
    const bool is_other = is_ours && !is_this && fs::exists(fs::u8path(ours.get("TryExec")), unknown);  // a file that is still there
    if (!is_ours && !is_free(entry_in(request.data))) return {false, "Somebody else has put a file with the name of our entry into the list of apps."};
    if (is_ours && !request.wanted) {
        remove_ours(request, ours);
        return {true, is_free(entry_in(request.data)) ? "The game is no longer in the list of apps." : "The game cannot be taken out of the list of apps."};
    }
    if (is_ours && is_hidden(ours)) return {true, {}};  // by the player, in another way
    if (is_this && by == request.version) return {true, {}};
    if (is_other && !is_newer(request.version, by)) return {true, {}};
    if (!is_this && is_there_without_us(request)) {
        if (is_ours && !is_other) remove_ours(request, ours);  // It leads nowhere
        return {is_other, "Another entry in the list of apps starts the game already."};
    }
    if (!request.wanted) return {true, {}};
    std::string error;
    if (write_ours(request, ours, error)) return {true, "The game is in the list of apps now."};
    return {false, "The game cannot be put into the list of apps: " + error};
}

struct AppList::Work {
    Request request;
    Result result;
    std::atomic<bool> done{false};
};

int AppList::run(void* argument) {
    const std::unique_ptr<std::shared_ptr<Work>> work(static_cast<std::shared_ptr<Work>*>(argument));
    (*work)->result = apply((*work)->request);
    (*work)->done = true;
    return 0;
}

// GNOME and KDE find the entry of a window by what the window calls itself, and StartupWMClass says that. But on Wayland KDE only finds its picture if
// that is the name of the entry's file. Other entries for the game have other names, so that is only right with ours.
void AppList::open(Request request) {
    request_ = std::move(request);
    if (!request_.image.empty() && !read_ours(request_.data).text().empty()) set_environment("SDL_VIDEO_WAYLAND_WMCLASS", kName);
}

void AppList::start() { is_due_ = !request_.image.empty(); }

void AppList::work(AppListTalk& talk, bool at_once) {
    if (const std::optional<bool> wanted = std::exchange(talk.wanted, {})) {
        request_.wanted = *wanted;
        start();
    }
    if (!work_ && std::exchange(is_due_, false)) begin();
    if (!work_ || (!work_->done && !at_once) || !end()) return;
    talk.can = talk.can || work_->result.can;
    work_.reset();
}

void AppList::begin() {
    work_ = std::make_shared<Work>();
    work_->request = request_;
    auto* const shared = new std::shared_ptr<Work>(work_);
    SDL_Thread* const thread = SDL_CreateThread(run, "list of apps", shared);
    if (!thread) run(shared);
    SDL_DetachThread(thread);
}

// Whether the thread is ready, soon or already. An entry can lead to a disk in the network that is not there. Then it takes minutes, and the thread
// goes on without us or ends with the program.
bool AppList::end() {
    constexpr double kPatience = 1;  // seconds
    for (const double end = Clock::now() + kPatience; !work_->done && Clock::now() < end;) Clock::sleep(0.002);
    if (work_->done && !work_->result.said.empty()) log_line("%s", work_->result.said.c_str());
    return work_->done;
}

// What the player has chosen last still happens.
void AppList::stop() {
    if (work_ && end()) work_.reset();
    if (!work_ && is_due_) begin(), end();
    work_.reset();
    request_ = {};
    is_due_ = false;
}

}  // namespace beyond
