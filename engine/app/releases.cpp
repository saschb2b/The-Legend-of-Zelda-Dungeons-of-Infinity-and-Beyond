#include "app/releases.h"

#include <algorithm>
#include <utility>

#include "app/plain_text.h"
#include "script/array.h"
#include "script/json.h"
#include "script/struct.h"

namespace beyond {

namespace {

constexpr std::pair<int, const char*> kStages[] = {{-2, "-beta."}, {-1, "-rc."}};

// Takes the word away from the beginning of the text, if it is there.
bool take(std::string_view& text, std::string_view word) {
    if (text.substr(0, word.size()) != word) return false;
    text.remove_prefix(word.size());
    return true;
}

// Takes a number away from there. -1 if there is none, or one with more digits than anybody needs.
int take_number(std::string_view& text) {
    const size_t digits = std::min(text.find_first_not_of("0123456789"), text.size());
    if (digits == 0 || digits > 6 || (digits > 1 && text[0] == '0')) return -1;
    int number = 0;
    for (const char digit : text.substr(0, digits)) number = number * 10 + (digit - '0');
    text.remove_prefix(digits);
    return number;
}

std::string text_in(Struct& from, std::string_view name) {
    const Value value = from.get(name);
    const Text* const text = value.text();
    return text ? std::string(text->view()) : std::string();
}

bool is_true(Struct& from, std::string_view name) {
    const Value value = from.get(name);
    return value.kind() == Kind::kBool && value.real() != 0;
}

bool read_file_of_release(Struct& from, ReleaseFile& file) {
    constexpr std::string_view kKind = "sha256:";
    const Value size = from.get("size");
    file.name = text_in(from, "name");
    file.address = text_in(from, "browser_download_url");
    file.checksum = text_in(from, "digest");
    if (file.name.empty() || file.checksum.size() != kKind.size() + 64 || file.checksum.compare(0, kKind.size(), kKind) != 0) return false;
    file.checksum.erase(0, kKind.size());
    if (text_in(from, "state") != "uploaded" || size.kind() != Kind::kReal || !(size.real() >= 1 && size.real() < 1e12)) return false;
    file.size = static_cast<uint64_t>(size.real());
    return true;
}

bool read_release(Struct& from, Release& release) {
    const std::string tag = text_in(from, "tag_name");
    if (is_true(from, "draft") || tag.empty() || tag[0] != 'v' || !read_version(tag.substr(1), release.version)) return false;
    release.preview = is_true(from, "prerelease") || is_preview(release.version);
    release.page = text_in(from, "html_url");
    release.notes = text_in(from, "body");
    const Value files = from.get("assets");
    for (const Value& one : files.array() ? files.array()->values : std::vector<Value>()) {
        ReleaseFile file;
        if (one.structure() && read_file_of_release(*one.structure(), file)) release.files.push_back(std::move(file));
    }
    return true;
}

}  // namespace

bool read_version(std::string_view text, Version& version) {
    version = {};
    for (size_t i = 0; i < 3; i++) {
        if (i > 0 && !take(text, ".")) return false;
        version[i] = take_number(text);
        if (version[i] < 0) return false;
    }
    if (text.empty()) return true;
    for (const auto& [stage, word] : kStages) {
        if (!take(text, word)) continue;
        version[3] = stage;
        version[4] = take_number(text);
        return version[4] >= 0 && text.empty();
    }
    return false;
}

std::string text_of(const Version& version) {
    std::string text = std::to_string(version[0]) + "." + std::to_string(version[1]) + "." + std::to_string(version[2]);
    for (const auto& [stage, word] : kStages) {
        if (version[3] == stage) text += word + std::to_string(version[4]);
    }
    return text;
}

bool is_preview(const Version& version) { return version[3] != 0; }

const ReleaseFile* Release::find(std::string_view name) const {
    const auto file = std::find_if(files.begin(), files.end(), [name](const ReleaseFile& one) { return one.name == name; });
    return file == files.end() ? nullptr : &*file;
}

bool Release::is_for(const Version* installed) const { return !preview || (installed && is_preview(*installed)); }

bool read_releases(std::string_view json, std::vector<Release>& releases) {
    releases.clear();
    Memory memory;
    Value list;
    std::string error;
    if (!read_json(memory, *make_text(json), list, error) || !list.array()) return false;
    for (const Value& one : list.array()->values) {
        Release release;
        if (one.structure() && read_release(*one.structure(), release)) releases.push_back(std::move(release));
    }
    std::stable_sort(releases.begin(), releases.end(), [](const Release& a, const Release& b) { return a.version > b.version; });
    return true;
}

std::string notes_between(const std::vector<Release>& releases, const Version* installed, const Version& available) {
    constexpr size_t kMost = 60000;
    std::string notes;
    for (const Release& release : releases) {
        if (release.version > available || !release.is_for(installed)) continue;
        if (installed ? release.version <= *installed : release.version != available) continue;
        const std::string text = plain_text(release.notes);
        if (text.empty()) continue;
        if (!notes.empty()) notes += "\n\n";
        notes += "# " + text_of(release.version) + "\n" + text;
        if (notes.size() <= kMost) continue;
        notes.resize(kMost);
        notes.resize(notes.rfind('\n'));
        break;
    }
    return notes;
}

}  // namespace beyond
