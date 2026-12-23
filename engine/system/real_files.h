// Files by their real path, for everything that does not belong to the game.
#pragma once

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"

struct SDL_RWops;

namespace beyond {

// The folder that the program lies in, with a / at its end. Empty if the system does not say, as in an Android app, where a path
// without a folder leads to its assets.
std::string program_folder();

// Makes a folder and those around it if they are not there. False with a reason if that did not work.
bool make_folder(const std::string& path, std::string& error);

bool read_file(const std::string& path, std::vector<uint8_t>& contents);
// The contents are complete on the disk before they take the place of an older file. False with a reason if that did not work,
// then the older file is as it was.
bool write_file(const std::string& path, Bytes contents, std::string& error);

// A file that stays open, to read pieces of it from any place.
class FileReader {
public:
    FileReader() = default;
    ~FileReader();
    FileReader(const FileReader&) = delete;
    FileReader& operator=(const FileReader&) = delete;

    // Finds the assets of an Android app too. False if there is no such file.
    bool open(const std::string& path);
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

private:
    void give_up();
    void hurry();

    FILE* file_ = nullptr;
    std::string path_, fresh_path_;
    std::unique_ptr<char[]> buffer_;
    uint64_t size_ = 0;                 // written so far
    uint64_t asked_ = 0, waited_ = 0;   // as much of it is on its way to the disk, and as much has arrived there
};

}  // namespace beyond
