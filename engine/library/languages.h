// The languages that the game has, and the one that it speaks. English is a part of the program. The others lie in the pack, text/fr.po, or in the folder
// `texts` beside the saves, where a translator tries a file out before anybody has built something with it. That one comes before ours of the same name.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/archive.h"
#include "core/bytes.h"
#include "language/texts.h"

namespace beyond {

class Languages {
public:
    struct Language {
        std::string code;  // "pt-BR"
        std::string name;  // as it calls itself: "Português (BR)"
        std::string by;    // who has translated the game, for the credits. Empty if its file does not say it
        bool ours;         // it comes with the game. The name of any other one is that of somebody's file
    };

    // Where they are. The bytes of the pack have to stay.
    void open(Bytes pack, const std::string& save_folder);
    void open(uint64_t size, Archive::Read read, const std::string& save_folder);
    // All that are there now, by their names.
    std::vector<Language> all() const;

    // The language of the start: `asked` if that is not empty, otherwise what the player has chosen the last time, otherwise the first one that the device
    // asks for and that is there. Without `asks_device` that one does not count: a test speaks English wherever it runs.
    void begin(const std::string& asked, bool asks_device);
    // From now on `texts` is in this language. False if it is not there, then nothing changes. The log hears of every text in its file that cannot be used.
    bool speak(const std::string& code);
    // Where the scripts keep what the player has chosen (scripts/NovaLanguage.gml).
    static constexpr const char *kSettings = "options.ini", *kSection = "Preferences", *kKey = "Language";

    Texts texts;

private:
    std::string own_file(std::string_view code) const;
    bool find(std::string_view code, std::string& file) const;
    bool read_pack(const std::string& name, std::string& text) const;

    Bytes pack_;
    uint64_t pack_size_ = 0;
    Archive::Read pack_read_;
    std::string folder_, saves_;
};

}  // namespace beyond
