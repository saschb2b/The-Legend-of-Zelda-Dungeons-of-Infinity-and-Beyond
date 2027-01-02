// The files that the game sees. They are looked for in four places, one after the other:
// - the save folder, which takes everything that is written
// - the pack with what our version adds, but only those that it has for this (`file` in docs/ADDITIONS.md)
// - the game folder
// - the package zeldadoi.port, if it lies in the game folder: the original game in one file, as its author published it. It is a ZIP,
//   and the game's files lie in it in assets/, not compressed. They are read right out of it, nobody has to unpack them.
//
// The game was made for Windows. So names may use \ or /, and the case of letters does not matter, also where the system
// itself sees a difference. Names are relative to the two folders and cannot lead out of them.
//
// A slow card takes a second for every file that somebody waits for, and the game writes some of them three times at once. So what it changes is only
// noted, for the game it is there from then on, and settle() brings it to the disk once a step. What a full card does not take stays noted.
//
// The players are worth more than everything else. What the disk had of them last stays in memory: if their file goes while somebody plays, the game still
// has it and the next save brings it back. And a file that is there but cannot be read is never written over.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/archive.h"
#include "core/bytes.h"
#include "system/real_files.h"

namespace beyond {

struct Pixels;

class Files {
public:
    const Archive& pack() const { return pack_; }
    static constexpr const char *kPackage = "zeldadoi.port", *kPlayers = "Users";

    Files();
    ~Files();
    Files(const Files&) = delete;
    Files& operator=(const Files&) = delete;

    // Makes the save folder if it is not there. False with a reason if one of the folders or the package in it cannot be used.
    // In an Android app the game folder may lie in the assets, for example "game". The system does not list their names, so
    // they have to stand in a file beyond-files.txt in this folder, one in each line. Then only these are found.
    bool open(const std::string& game_folder, const std::string& save_folder, std::string& error);
    // Looks into this package instead of one in the game folder, for bytes that come from elsewhere. `read` gives them (core/archive.h)
    // and has to work as long as this object. False with a reason if the package is damaged.
    bool add_package(uint64_t size, Archive::Read read, std::string& error);
    // The files with these names in the pack are there from now on. Its bytes have to stay until the next call. Without names there are none
    // any more. False with a reason if the pack is damaged or has no such file.
    bool set_added(Bytes pack, const std::vector<std::string>& names, std::string& error);
    bool set_added(uint64_t size, Archive::Read read, const std::vector<std::string>& names, std::string& error);
    // After the compiled game has read its pictures and controller tables, only the sound groups
    // may still come from the download. In particular, use the player's settings or the defaults.
    void only_sound_groups() { sounds_only_ = true; }
    // Private to this device, beside the save folder. 0 unsupported, 1 manual, 2 the desktop can open it.
    int custom_mode() const;
    bool open_custom(bool stream = false) const;
    // The stream worker gets its own copy of the path. Only ordinary files inside Custom/OBS may change.
    static bool write_stream(const std::string& saves, std::string_view name, std::string_view text);
    // Names relative to Custom, never part of the ordinary search. Scanning creates only the named folders.
    std::vector<std::string> list_custom(std::string_view folder) const;
    bool read_custom(std::string_view relative, std::vector<uint8_t>& out, size_t limit) const;
    // For checking a track before playing it. At most limit bytes and no files larger than 16 MiB.
    bool read_custom_prefix(std::string_view relative, std::vector<uint8_t>& out, size_t limit) const;
    bool read_custom_sheet(std::string_view relative, Pixels& picture) const;

    // A prepared JSON file from the pack. Empty contents if this pack has none for that name.
    bool read_level(std::string_view name, std::vector<uint8_t>& contents, std::string& error) const;
    // In the browser the saves come from a database, which takes a moment. Nothing may be read or written before.
    bool ready() const;
    // The other way round it takes a moment, too. This does not wait any longer for more changes, and says whether the database has them all.
    static bool all_stored();

    // From now on the game reads this instead of the file with this name.
    void set_stand_in(std::string_view name, std::string contents);

    bool exists(std::string_view name) const;
    bool folder_exists(std::string_view name) const;
    // False if there is no such file, or if it is damaged. Then the log says so.
    bool read(std::string_view name, std::vector<uint8_t>& contents) const;
    // For large files, which should be in memory only once: how many bytes a file has, and all of them to a place with room for
    // just as many. Both give false if there is no such file, reading also if its size is another one by now.
    bool find_size(std::string_view name, size_t& size) const;
    bool read(std::string_view name, uint8_t* to, size_t size) const;
    // The crc32 of a file if that is known without reading it. So it is for those in the package.
    bool find_checksum(std::string_view name, uint32_t& checksum) const;
    // For a file that takes too long at once: gives any part of it, for as long as this object is open and the file is there. Nobody compares
    // the checksum then. Empty if there is no such file, or if it is one that has to be unpacked.
    Archive::Read find_parts(std::string_view name) const;

    // These change the save folder. False with a reason if it did not work, then everything is as it was before.
    // Writing makes the folders that a name leads through. Files that exist are replaced.
    bool write(std::string_view name, Bytes contents, std::string& error);
    bool copy(std::string_view from, std::string_view to, std::string& error);
    bool rename(std::string_view from, std::string_view to, std::string& error);
    bool remove(std::string_view name, std::string& error);
    bool make_folder(std::string_view name, std::string& error);
    // From now on nothing changes there, but whoever writes hears that it did. For what must leave no trace.
    void seal(bool sealed) { is_sealed_ = sealed; }
    bool is_sealed() const { return is_sealed_ || guest_; }
    void set_guest(bool guest) { guest_ = guest; }
    bool guest() const { return guest_; }
    // Brings all of that but the folders, which are there already, to the disk, if it is not there like this. For the players it waits until they
    // cannot be lost any more, so whoever tells them that they are saved does it afterwards. All else may be as before if the power goes, but never
    // half of it. False with the reasons if something did not work. On the disk that file is as it was before then, but the game goes on with its
    // own, and it is tried again together with the next change.
    bool settle(std::string& error);
    // For the per-step call in App: on 3DS, pure top-level settings INI updates may finish on a background thread; everything else stays on settle().
    bool settle_quiet(std::string& error);
    // Called by QuietFiles when it writes or removes a top-level file directly in save_folder_.
    void note_external(std::string_view name);
    // The next settle() does so without one, too.
    void try_again() { is_new_ = true; }
    // Why the players are not on the disk as the game wrote them last. In the browser it can take a moment until that is known.
    enum class Trouble { kNone, kFull, kRefused };
    Trouble trouble() const;

    // The names of the files in one folder that a pattern like "data/*.csv" fits, without the folder. * stands for any number of
    // characters and ? for one. Sorted, the case of letters does not matter. With `folders` also the names of folders.
    std::vector<std::string> find(std::string_view pattern, bool folders) const;

    const std::string& game_folder() const { return game_folder_; }
    const std::string& save_folder() const { return save_folder_; }

private:
    // A name that comes from a list, because the system cannot be asked for it. That of a folder may be there too, with a / at its end.
    struct Listed {
        std::string name;
        int entry = -1;  // in the package or the pack, or -1 for a file in the game folder
    };
    // What the disk does not know yet of a file in the save folder.
    struct Change {
        std::string path;
        bool is_gone = false;
        std::vector<uint8_t> contents;
    };
    // Where a file is: at a path, perhaps with other contents in memory, or in an archive.
    struct Place {
        std::string path;
        const Archive* archive = nullptr;
        const ArchiveEntry* entry = nullptr;
        const std::vector<uint8_t>* noted = nullptr;
        bool found() const { return !path.empty() || entry; }
    };

    const std::string* stand_in(std::string_view name) const;
    const Change* find_change(const std::string& path) const;
    Change& change_of(const std::string& path);
    bool is_there(const std::string& path) const;
    bool are_players(const std::string& path) const;
    bool is_unread(const std::string& path) const;
    bool read_patiently(const std::string& path, std::vector<uint8_t>& contents) const;
    Place find_file(std::string_view name) const;
    template <typename To>
    bool unpack(const Place& place, To& to) const;
    std::string save_path(std::string_view name, std::string& error) const;

    std::string game_folder_, save_folder_;
    bool is_sealed_ = false, guest_ = false;
    bool sounds_only_ = false;
    bool looks_ = true;           // whether the system knows what is in the game folder
    std::vector<Listed> listed_;  // the game folder's files, only if it does not, then the package's
    Archive package_, pack_;
    std::vector<Listed> added_;   // files in the pack
    std::vector<std::pair<std::string, std::string>> stand_ins_;  // names in small letters, contents
    std::vector<Change> changes_;
    bool is_new_ = false;  // whether settle() has not seen the last of them
    mutable std::vector<uint8_t> players_;     // as the disk had them last
    mutable std::vector<std::string> unread_;  // files that the game wanted to read and could not
    Trouble trouble_ = Trouble::kNone;
#if defined(__3DS__)
    friend struct FilesTestAccess;
    struct SaveEntry {
        std::string name;
        bool is_dir = false;
        bool cached = false;
        bool external = false;  // touched directly in save_folder_ (QuietFiles), so check disk
        std::vector<uint8_t> contents;
    };
    struct PendingAsync {
        std::string name;
        std::string path;
        std::vector<uint8_t> contents;
        uint64_t generation = 0;
    };
    struct AsyncWriter;
    bool is_top_save(const std::string& path, std::string_view& name) const;
    SaveEntry* find_save_entry(std::string_view name) const;
    const PendingAsync* find_pending_async(std::string_view name) const;
    void drop_save_dir_cache() const;
    void note_save_file(std::string_view name) const;
    void cache_save_entry(std::string_view name, const std::vector<uint8_t>& contents) const;
    void invalidate_save_cache(std::string_view name) const;
    void note_save_dir(std::string_view name);
    void erase_save_entry(std::string_view name);
    bool can_defer_quiet() const;
    bool ensure_writer();
    bool reap_async(std::string& error);
    void flush_async() const;
    void stop_async();

    mutable std::vector<SaveEntry> save_dir_;
    mutable size_t cache_bytes_ = 0;
    mutable bool save_dir_known_ = false;
    std::vector<PendingAsync> pending_async_;
    uint64_t async_gen_ = 0;
    bool allow_async_thread_ = true;
    mutable std::unique_ptr<AsyncWriter> writer_;
#endif
};

}  // namespace beyond
