#include "system/handheld_language.h"

#include <cstdint>
#include <utility>

#include "system/platform.h"
#include "system/real_files.h"

namespace beyond {

namespace {

constexpr const char* kOfMuos = "/opt/muos/config/settings/general/language";
constexpr const char* kOfEmulationStation = "/.emulationstation/es_settings.cfg";  // in the home folder

constexpr std::pair<std::string_view, std::string_view> kNamesOfMuos[] = {
    {"Arabic", "ar"}, {"Bulgarian", "bg"}, {"Catalan", "ca"}, {"Chinese (Simplified)", "zh-CN"}, {"Chinese (Traditional)", "zh-TW"}, {"Croatian", "hr"},
    {"Czech", "cs"}, {"Danish", "da"}, {"Dutch", "nl"}, {"English", "en"}, {"English (American)", "en-US"}, {"Finnish", "fi"}, {"French", "fr"},
    {"German", "de"}, {"Greek", "el"}, {"Hebrew", "he"}, {"Hindi", "hi"}, {"Hungarian", "hu"}, {"Irish", "ga"}, {"Italian", "it"}, {"Japanese", "ja"},
    {"Korean", "ko"}, {"Maltese", "mt"}, {"Norwegian Bokmål", "nb"}, {"Persian", "fa"}, {"Polish", "pl"}, {"Portuguese (BR)", "pt-BR"},
    {"Portuguese (PT)", "pt-PT"}, {"Romanian", "ro"}, {"Russian", "ru"}, {"Serbian", "sr"}, {"Slovak", "sk"}, {"Slovenian", "sl"}, {"Spanish", "es"},
    {"Swedish", "sv"}, {"Turkish", "tr"}, {"Ukrainian", "uk"}, {"Valencian", "ca"}, {"Vietnamese", "vi"},
};

std::string text_of(const std::string& path) {
    std::vector<uint8_t> file;
    return read_file(path, file) ? std::string(file.begin(), file.end()) : std::string();
}

}  // namespace

std::string_view language_of_muos(std::string_view name) {
    name = name.substr(0, name.find_first_of("\r\n"));
    for (const auto& [theirs, code] : kNamesOfMuos) {
        if (theirs == name) return code;
    }
    return {};
}

std::string language_of_emulation_station(std::string_view settings) {
    const size_t line = settings.find("name=\"Language\"");
    if (line == std::string_view::npos) return {};
    constexpr std::string_view kValue = "value=\"";
    const size_t begin = settings.find(kValue, line), end = settings.find('"', begin + kValue.size());
    if (begin == std::string_view::npos || end == std::string_view::npos || begin > settings.find('>', line)) return {};
    const std::string_view name = settings.substr(begin + kValue.size(), end - begin - kValue.size());
    // Its translators have named two folders after the country
    return name == "br" ? "pt-BR" : name == "ua" ? "uk" : std::string(name);
}

void add_handheld_language(std::vector<std::string>& names) {
    if (environment("CFW_NAME").empty()) return;  // our start script hands it on
    std::string chosen(language_of_muos(text_of(kOfMuos)));
    // ArkOS speaks English to every program, whatever somebody has chosen in its menu
    const bool is_silent = names.empty() || names.front().compare(0, 2, "en") == 0;
    if (chosen.empty() && is_silent) chosen = language_of_emulation_station(text_of(environment("HOME") + kOfEmulationStation));
    if (!chosen.empty()) names.insert(names.begin(), chosen);
}

}  // namespace beyond
