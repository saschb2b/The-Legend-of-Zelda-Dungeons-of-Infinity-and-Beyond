// The files that the game sees: those of the player's game folder, which are only read, and those of the save folder, which come
// first and take everything that is written.
//
// The game was made for Windows. So names may use \ or /, and the case of letters does not matter, also where the system
// itself sees a difference. Names are relative to the two folders and cannot lead out of them.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/bytes.h"

namespace beyond {

class Files {
public:
    // The place for this app's own files that the system wants.
    static std::string default_save_folder();

    // Makes the save folder if it is not there. False with a reason if one of the folders cannot be used.
    // In an Android app the game folder may lie in the assets, for example "game". The system does not list their names, so
    // they have to stand in a file beyond-files.txt in this folder, one in each line. Then only these are found.
    bool open(const std::string& game_folder, const std::string& save_folder, std::string& error);
    // In the browser the saves come from a database, which takes a moment. Nothing may be read or written before.
    bool ready() const;

    // From now on the game reads this instead of the file with this name.
    void set_stand_in(std::string_view name, std::string contents);

    bool exists(std::string_view name) const;
    bool folder_exists(std::string_view name) const;
    bool read(std::string_view name, std::vector<uint8_t>& contents) const;

    // These change the save folder. False with a reason if it did not work, then everything is as it was before.
    // Writing makes the folders that a name leads through. Files that exist are replaced.
    bool write(std::string_view name, Bytes contents, std::string& error);
    bool copy(std::string_view from, std::string_view to, std::string& error);
    bool rename(std::string_view from, std::string_view to, std::string& error);
    bool remove(std::string_view name, std::string& error);
    bool make_folder(std::string_view name, std::string& error);

    // The names of the files in one folder that a pattern like "data/*.csv" fits, without the folder. * stands for any number of
    // characters and ? for one. Sorted, the case of letters does not matter. With `folders` also the names of folders.
    std::vector<std::string> find(std::string_view pattern, bool folders) const;

    const std::string& game_folder() const { return game_folder_; }
    const std::string& save_folder() const { return save_folder_; }

private:
    const std::string* stand_in(std::string_view name) const;
    std::string find_path(std::string_view name, bool folder) const;
    std::string save_path(std::string_view name, std::string& error) const;

    std::string game_folder_, save_folder_;
    std::vector<std::string> listed_;  // the names in game_folder_, only if they come from beyond-files.txt
    std::vector<std::pair<std::string, std::string>> stand_ins_;  // names in small letters, contents
};

// Files by their real path, for everything that does not belong to the game.
bool read_file(const std::string& path, std::vector<uint8_t>& contents);
// The contents are complete on the disk before they take the place of an older file. False with a reason if that did not work,
// then the older file is as it was.
bool write_file(const std::string& path, Bytes contents, std::string& error);

}  // namespace beyond
