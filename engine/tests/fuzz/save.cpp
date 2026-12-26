// The file Users and options.ini as somebody else may have written them: library/ini.cpp, core/base64.cpp, core/unzip.cpp, script/json.cpp.
#include "core/base64.h"
#include "core/zip.h"
#include "library/ini.h"
#include "script/json.h"
#include "tests/fuzz/values.h"

namespace beyond {

namespace {

// As the game takes the players out of the file.
void read_players(const std::string& text) {
    constexpr size_t kMost = 1 << 22;
    std::vector<uint8_t> content;
    if (!unzip_at_most(view(from_base64(text)), content, kMost) || content.empty()) return;
    content.push_back(0);
    Memory memory;
    Value players;
    std::string error;
    size_t most = 20000;
    if (read_json(memory, *make_text(reinterpret_cast<const char*>(content.data())), players, error)) look_at(players, most);
}

}  // namespace

void fuzz_save(Bytes all) {
    Pieces in(all);
    const int change = in.byte() % 4;
    std::string_view file = in.text(in.left());
    while (file.substr(0, 6) == "\xEF\xBB\xBF\xEF\xBB\xBF") file.remove_prefix(3);  // each reading takes one such mark away, which is all right
    Ini ini, twice;
    ini.read(file);
    must(!ini.changed(), "reading changes nothing");
    twice.read(ini.text());
    must(twice.text() == ini.text(), "a file that nobody changes stays as it is, but for the ends of its lines");
    for (const char* const section : {"UserData", "AHS", "Display", ""}) {
        for (const char* const key : {"data", "index", "HD2D", ""}) {
            const std::string *const value = ini.find(section, key), *const same = twice.find(section, key);
            must((value == nullptr) == (same == nullptr) && (!value || *value == *same), "it says the same when it is read again");
            if (value) read_players(*value);
        }
    }
    switch (change) {
        case 0: ini.set("UserData", "data", "a \"b\" = c;"); break;
        case 1: ini.set("New", "key", "value"); break;
        case 2: ini.remove("UserData", "data"); break;
        default: ini.remove_section("UserData"); break;
    }
    Ini after;
    after.read(ini.text());
    if (change == 1) must(after.find("New", "key") && *after.find("New", "key") == "value", "what was set is in the file");
    if (change == 2) must(!after.find("UserData", "data") || file.find("data") != file.rfind("data"), "what was removed is not");
}

}  // namespace beyond
