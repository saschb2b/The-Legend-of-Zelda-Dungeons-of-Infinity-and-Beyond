// Which language a device speaks: system_languages() of system/platform.h, and system/handheld_language.h.
#include "system/handheld_language.h"

#include <cstdlib>

#include "system/platform.h"
#include "system/real_files.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr const char* kSettings = "<?xml version=\"1.0\"?>\n<config>\n\t<bool name=\"ShowHelpPrompts\" value=\"true\" />\n\t<string name=\"Language\" value=\"br\" />\n"
                                  "\t<string name=\"ThemeSet\" value=\"es-theme-nes-box\" />\n</config>\n";

void check_files() {
    check_same(std::string(language_of_muos("Portuguese (BR)\n")), "pt-BR", "muOS in Brazil");
    check_same(std::string(language_of_muos("French")), "fr", "muOS in French");
    check_same(std::string(language_of_muos("Klingon")), "", "a language that nobody knows");
    check_same(language_of_emulation_station(kSettings), "pt-BR", "ArkOS in Brazil");
    check_same(language_of_emulation_station("<config>\n<string name=\"Language\" value=\"de\" />"), "de", "ArkOS in German");
    check_same(language_of_emulation_station("<config>\n<string name=\"Language\" />\n<string name=\"ThemeSet\" value=\"x\" />"), "", "no language");
    check_same(language_of_emulation_station("<string name=\"Language\" value=\"d"), "", "half a file");
    check_same(language_of_emulation_station(""), "", "no file");
}

#if defined(__linux__) && !defined(__ANDROID__)
void check_environment(const char* all, const char* language, const char* list, const std::string& should_be) {
    set_environment("LC_ALL", all);
    set_environment("LC_MESSAGES", "");
    set_environment("LANG", language);
    set_environment("LANGUAGE", list);
    std::string is;
    for (const std::string& name : system_languages()) is += (is.empty() ? "" : " ") + name;
    check_same(is, should_be, std::string("LC_ALL=") + all + " LANG=" + language + " LANGUAGE=" + list);
}

void check_linux(const std::string& home) {
    set_environment("CFW_NAME", "");
    check_environment("", "", "", "");
    check_same(system_language(), "", "no language");
    check_environment("", "C.UTF-8", "fr", "");
    check_environment("", "de_DE.UTF-8", "", "de_DE.UTF-8");
    check_environment("es_MX.UTF-8", "de_DE.UTF-8", "", "es_MX.UTF-8");
    check_same(system_language(), "es", "the language alone");
    check_environment("", "de_DE.UTF-8", "fr:en", "fr en de_DE.UTF-8");

    set_environment("HOME", home);
    check_environment("", "", "", "");  // no handheld, so nobody looks for that file
    set_environment("CFW_NAME", "ArkOS");
    check_environment("", "", "", "pt-BR");
    check_same(system_language(), "pt", "that of ArkOS alone");
    check_environment("", "en_US.UTF-8", "", "pt-BR en_US.UTF-8");
    check_environment("", "fr_FR.UTF-8", "", "fr_FR.UTF-8");
}
#endif

}  // namespace

int main() {
    check_files();
#if defined(__linux__) && !defined(__ANDROID__)
    char folder[] = "/tmp/beyond-language-XXXXXX";
    if (!mkdtemp(folder)) return 1;
    const std::string home = folder, inside = home + "/.emulationstation", file = inside + "/es_settings.cfg";
    std::string error;
    FILE* const out = make_folder(inside, error) ? fopen(file.c_str(), "w") : nullptr;
    check(out != nullptr, "a place for the file");
    if (out) {
        fputs(kSettings, out);
        fclose(out);
        check_linux(home);
        remove(file.c_str());
    }
    remove(inside.c_str());
    remove(folder);
#endif
    return result();
}
