// Files by their real path, for everything that does not belong to the game.
#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"

struct SDL_RWops;

namespace beyond {

// The folder that the program lies in, with a / at its end. Empty if the system does not say, as in an Android app, where a path
// without a folder leads to its assets.
std::string program_folder();

// Makes a folder and those around it if they are not there. False with a reason if that did not work.
bool make_folder(const std::string& path, std::string& error);

// How many bytes are still free on the disk with this folder. A very large number if the system does not say.
uint64_t free_space(const std::string& folder);

// Whether there is a file with this path, and how large it is. 0 if there is none.
uint64_t file_size(const std::string& path);
void remove_file(const std::string& path);
// Takes the place of an older file, in one step where the system can do that. False with a reason if there is no such file or somebody holds
// one of them, then both are as they were.
bool rename_file(const std::string& from, const std::string& to, std::string& error);
// On the Switch, Wii U, 3DS and Vita, a rename on the card can refuse a name that is taken. There the older file is called TO.before for a moment.
#if defined(__SWITCH__) || defined(__WIIU__) || defined(__3DS__) || defined(__vita__)
constexpr bool kRenamesInSteps = true;
#else
constexpr bool kRenamesInSteps = false;
#endif
bool rename_in_steps(const std::string& from, const std::string& to, std::string& error);
// If the power went in that moment, this brings the files in a folder, perhaps also in those `below` it, to one of its two ends: the old
// contents or the new.
void end_renames(const std::string& folder, bool below);

// The last name of a path. On Windows a name need not be a text, such as one that was cut off within a sign, and asking the path itself would end the program.
std::string last_name(const std::filesystem::path& path);

// The names of the files in a folder that end with this, sorted. None if there is no such folder.
std::vector<std::string> files_in(const std::string& folder, std::string_view end);

bool read_file(const std::string& path, std::vector<uint8_t>& contents);
// The contents are complete on the disk before they take the place of an older file. False with a reason if that did not work,
// then the older file is as it was.
bool write_file(const std::string& path, Bytes contents, std::string& error);
// The same without waiting for the disk, for what may be as it was before when the power has gone. Nobody ever finds half of it: the contents are
// sent there before they get their name.
bool write_soon(const std::string& path, Bytes contents, std::string& error);
// Whether such a reason says that the disk has no room left.
bool says_full(const std::string& reason);
// Waits until the disk has the names in this folder as they are now. It can take half a minute until it gets them by itself.
void keep_names(const std::string& folder);

// For a file that can be loaded again: iOS copies whatever an app has into the player's iCloud, but not this then. Elsewhere it does nothing.
void leave_out_of_backups(const std::string& path);

// For what a test leaves behind: writes from the beginning, without a care for an older file and without waiting for the disk.
bool write_quickly(const std::string& path, Bytes contents, std::string& error);
// The same for more than fits into memory. The path can also be a pipe. nullptr with a reason if it cannot be opened.
FILE* open_to_write(const std::string& path, std::string& error);

// A file that stays open, to read pieces of it from any place.
class FileReader {
public:
    FileReader() = default;
    ~FileReader() { close(); }
    FileReader(const FileReader&) = delete;
    FileReader& operator=(const FileReader&) = delete;

    // Finds the assets of an Android app too. False if there is no such file.
    bool open(const std::string& path);
    void close();
    uint64_t size() const { return size_; }
    // Copies `count` bytes that begin at `at`. False if not all of them are there.
    bool read(uint64_t at, uint8_t* to, size_t count);

private:
    SDL_RWops* file_ = nullptr;
    uint64_t size_ = 0;
    uint64_t at_ = 0;  // where the file stands
};

// Writes a file from its beginning to its end. Before finish() it is called PATH.new. So an older file stays as it was if anything
// goes wrong or finish() never comes, and the unfinished one disappears with its writer.
class FileWriter {
public:
    FileWriter() = default;
    ~FileWriter() { give_up(); }
    FileWriter(const FileWriter&) = delete;
    FileWriter& operator=(const FileWriter&) = delete;

    // These give false with a reason if they did not work. Then only open() can go on.
    bool open(const std::string& path, std::string& error);
    // Large blocks go to the disk, however small the pieces are.
    bool write(Bytes contents, std::string& error);
    // Waits until everything is on the disk. Only then the file gets its name.
    bool finish(std::string& error);
    // Only sends it there first (write_soon()).
    bool finish_soon(std::string& error);

private:
    bool take_name(bool is_ready, std::string& error);
    void give_up();
    void hurry();

    FILE* file_ = nullptr;
    std::string path_, fresh_path_;
    std::unique_ptr<char[]> buffer_;
    uint64_t size_ = 0;                 // written so far
    uint64_t asked_ = 0, waited_ = 0;   // as much of it is on its way to the disk, and as much has arrived there
};

// Only one program at a time can hold a folder, or a file. It lets go by itself when it ends, however that happens.
class FolderLock {
public:
    FolderLock() = default;
    ~FolderLock() { let_go(); }
    FolderLock(const FolderLock&) = delete;
    FolderLock& operator=(const FolderLock&) = delete;

    // False if another program holds it. Where the system cannot tell, nobody does.
    bool take(const std::string& folder);
    bool take_file(const std::string& file);  // which has to be there, and stays as it is
    void let_go();

private:
    bool hold(const std::string& path, const std::string& sign);

    intptr_t handle_ = -1;
};

}  // namespace beyond
