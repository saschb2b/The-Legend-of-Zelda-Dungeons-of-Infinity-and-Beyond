#include "app/releases.h"

#include <algorithm>

#include "app/plain_text.h"
#include "script/array.h"
#include "script/json.h"
#include "script/struct.h"

namespace beyond {

namespace {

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
    if (is_true(from, "draft") || is_true(from, "prerelease") || tag.empty() || tag[0] != 'v' || !read_version(tag.substr(1), release.version)) return false;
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
    size_t at = 0;
    for (size_t i = 0; i < version.size(); i++) {
        if (i > 0 && (at == text.size() || text[at++] != '.')) return false;
        const size_t begin = at;
        version[i] = 0;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9' && at < begin + 6) version[i] = version[i] * 10 + (text[at++] - '0');
        if (at == begin || (text[begin] == '0' && at > begin + 1)) return false;
    }
    return at == text.size();
}

std::string text_of(const Version& version) {
    return std::to_string(version[0]) + "." + std::to_string(version[1]) + "." + std::to_string(version[2]);
}

const ReleaseFile* Release::find(std::string_view name) const {
    const auto file = std::find_if(files.begin(), files.end(), [name](const ReleaseFile& one) { return one.name == name; });
    return file == files.end() ? nullptr : &*file;
}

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
        if (release.version > available || (installed ? release.version <= *installed : release.version != available)) continue;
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
