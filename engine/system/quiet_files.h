// Small texts beside the players that have to last, and for which nobody waits: a thread packs each of them, brings it to the disk and gives it its
// name when it is complete there. A slow card takes a fifth of a second for that, in which the game takes its steps and its sound goes on.
//
// The game sees at once what it has written. A disk that does not take it keeps the one before, and only the log says so. If the program is killed or the
// power goes, one finds the text before that or the new one, never half of it.
//
// Where there is no thread, as in the browser, Files writes them with all the others.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct SDL_Thread;

namespace beyond {

class Files;

class QuietFiles {
public:
    explicit QuietFiles(Files& files);
    ~QuietFiles();  // when all is done that send() has sent
    QuietFiles(const QuietFiles&) = delete;
    QuietFiles& operator=(const QuietFiles&) = delete;

    // The names are plain ones, without a folder. In a save folder that is sealed nothing changes.
    void write(std::string_view name, std::string text);
    void remove(std::string_view name);
    // Unpacked captions outside savedata. These have no in-game reader and go straight to the worker.
    void stream(const std::string& name, std::string text);
    // The same as soon as the disk has the players as the game wrote them last. Until then the game still finds it.
    void remove_after_players(std::string_view name);
    // Empty if there is no such text, or none that is whole.
    std::string read(std::string_view name) const;

    // At the end of every step, after Files::settle(): what the game has written since the last time sets off.
    void send();
    // Until the disk has all of it, or takes too long.
    void wait();

    // How the bytes of such a file begin, for whoever makes one by hand.
    static std::vector<uint8_t> pack(const std::string& text);
    static bool unpack(const std::vector<uint8_t>& file, std::string& text);

private:
    using Text = std::shared_ptr<const std::string>;  // none for a file that is gone
    struct Change {
        std::string name;
        Text text;
        bool waits = false;  // for the players
        bool is_sent = false;
    };
    struct Work;

    void change(std::string_view name, Text text, bool waits);
    void start(const std::string& name, const Text& text, bool stream = false);

    Files& files_;
    std::vector<Change> changes_;  // the last one of each name
    std::unique_ptr<Work> work_;   // what the thread knows, too
};

}  // namespace beyond
