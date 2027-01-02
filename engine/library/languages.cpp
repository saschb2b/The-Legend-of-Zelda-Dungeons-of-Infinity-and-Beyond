#include "library/languages.h"

#include <algorithm>
#include <utility>

#include "core/archive.h"
#include "core/log.h"
#include "core/text.h"
#include "language/choice.h"
#include "language/po_file.h"
#include "library/ini.h"
#include "system/platform.h"
#include "system/real_files.h"

namespace beyond {

namespace {

constexpr std::string_view kEnd = ".po", kPacked = "text/";
// Made by tools/additions.py: "fr Français", a tab and who has translated it, so that nobody has to read all of them for their names.
constexpr const char* kList = "text/languages.txt";

bool read_packed(Archive& archive, const std::string& name, std::string& text) {
    std::string error;
    const ArchiveEntry* const entry = archive.find(name);
    std::vector<uint8_t> contents;
    if (!entry || !archive.read(*entry, contents, error)) return false;
    text.assign(contents.begin(), contents.end());
    return true;
}

// Whether a file with this name can be one of a language. It becomes a path and stands in options.ini.
bool is_code(std::string_view code) {
    return !code.empty() && code.size() < 20 && std::all_of(code.begin(), code.end(), [](char sign) {
        return (sign >= 'a' && sign <= 'z') || (sign >= 'A' && sign <= 'Z') || (sign >= '0' && sign <= '9') || sign == '-';
    });
}

// É comes between E and F.
std::string sorted_as(std::string_view name) {
    std::string plain;
    for (size_t at = 0; at < name.size();) {
        const uint32_t letter = plain_letter(read_character(name, at));
        plain += letter > 0 ? static_cast<char>(letter) : '~';
    }
    return plain;
}

}  // namespace

void Languages::open(Bytes pack, const std::string& save_folder) {
    pack_ = pack;
    pack_size_ = 0;
    pack_read_ = {};
    saves_ = save_folder;
    folder_ = save_folder.empty() ? "" : save_folder + "/texts";
}

void Languages::open(uint64_t size, Archive::Read read, const std::string& save_folder) {
    pack_ = {};
    pack_size_ = size;
    pack_read_ = std::move(read);
    saves_ = save_folder;
    folder_ = save_folder.empty() ? "" : save_folder + "/texts";
}

bool Languages::read_pack(const std::string& name, std::string& text) const {
    Archive archive;
    std::string error;
    if (pack_read_) {
        if (!pack_size_ || !archive.open(pack_size_, pack_read_, error)) return false;
    } else if (pack_.size == 0 || !archive.open(pack_, error)) {
        return false;
    }
    return read_packed(archive, name, text);
}

std::vector<Languages::Language> Languages::all() const {
    std::vector<Language> found = {{"en", "English", "", true}};
    const auto add = [&found](Language language) {
        const auto same = std::find_if(found.begin(), found.end(), [&language](const Language& one) { return one.code == language.code; });
        if (same == found.end()) return found.push_back(std::move(language));
        if (language.name != language.code) same->name = std::move(language.name);
        if (!language.by.empty()) same->by = std::move(language.by);
    };
    std::string list;
    read_pack(kList, list);
    for (size_t at = 0; at < list.size();) {
        const size_t end = std::min(list.find('\n', at), list.size()), space = list.find(' ', at), tab = std::min(list.find('\t', at), end);
        if (space < tab) add({list.substr(at, space - at), list.substr(space + 1, tab - space - 1), list.substr(std::min(tab + 1, end), end - std::min(tab + 1, end)), true});
        at = end + 1;
    }
    for (const std::string& name : files_in(folder_, kEnd)) {
        const std::string code = name.substr(0, name.size() - kEnd.size());
        std::vector<uint8_t> file;
        if (!is_code(code) || !read_file(folder_ + "/" + name, file)) continue;
        std::vector<std::string> troubles;
        const PoFile read = PoFile::read({reinterpret_cast<const char*>(file.data()), file.size()}, troubles);
        const std::string_view own_name = read.field("X-Language-Name");
        add({code, own_name.empty() ? code : std::string(own_name), std::string(read.field("X-Translators")), false});
    }
    std::sort(found.begin(), found.end(), [](const Language& a, const Language& b) { return sorted_as(a.name) < sorted_as(b.name); });
    return found;
}

void Languages::begin(const std::string& asked, bool asks_device) {
    std::vector<std::string> wanted, there;
    std::vector<uint8_t> file;
    Ini settings;
    if (read_file(saves_ + "/" + kSettings, file)) settings.read({reinterpret_cast<const char*>(file.data()), file.size()});
    const std::string* const chosen = settings.find(kSection, kKey);
    if (!asked.empty()) wanted = {asked};
    else if (chosen && !chosen->empty()) wanted = {*chosen};
    else if (asks_device) wanted = system_languages();
    for (const Language& language : all()) there.push_back(language.code);
    const std::string best = choose_language(wanted, there);
    speak(best.empty() ? "en" : best);
}

bool Languages::find(std::string_view code, std::string& text) const {
    std::vector<uint8_t> file;
    if (!is_code(code)) return false;
    const std::string name = std::string(code) + std::string(kEnd);
    if (folder_.empty() || !read_file(folder_ + "/" + name, file)) return read_pack(std::string(kPacked) + name, text);
    text.assign(file.begin(), file.end());
    return true;
}

bool Languages::speak(const std::string& code) {
    std::string file;
    const bool is_there = find(code, file);
    if (!is_there && code != "en") return false;
    if (!is_there) return texts.speak_english(), true;
    for (const std::string& trouble : texts.speak(code, file)) log_line("%s%s:%s", code.c_str(), std::string(kEnd).c_str(), trouble.c_str());
    return true;
}

}  // namespace beyond
