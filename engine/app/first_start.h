// What the page says and what is to be done while the original game comes: docs/PLATFORMS.md, "The first start".
//
// It only decides. It hears what has happened and when, and gives a page and what to do next. Networks, files and windows are the
// business of others (app/arrival.h), so every case can be tried without them. All times are seconds of any clock.
//
//     FirstStart start(texts, words);
//     // in every frame
//     switch (start.next(now)) { case FirstStart::kBegin: … }
//     start.arrived(16 << 20, 44 << 20);  or  start.broke_off(…)  or  start.failed(…)  or  start.pressed(now);
//     draw(start.page());
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "language/texts.h"
#include "system/download.h"

namespace beyond {

class FirstStart {
public:
    // What does not depend on what happens.
    struct Words {
        std::string folder;    // where the game goes
        bool fingers = false;  // whether the player has a touch screen and nothing else
    };
    struct Page {
        std::string line;       // what happens, or what is wrong
        std::string detail;     // how much of how much, or what helps
        double progress = 0;    // 0 to 1, below 0 without a bar
        bool stands = false;    // nothing goes on without the player, or only when something outside changes
        std::string does = {};  // what a button does then. It follows the detail, on a line of its own where both have no room in one
    };
    // Where the game comes from: PortMaster's server, or a package that lies there.
    enum Source { kNetwork, kFile };
    // Why it cannot be kept.
    enum class Failure {
        kNoSpace,     // the disk is full
        kNoWriting,   // the folder cannot be written to
        kWrongFile,   // everything came, but it is not the game
        kBusy,        // another program is doing the same just now
    };
    enum Do {
        kNothing,
        kBegin,     // load it from its first byte on
        kContinue,  // from where it stopped
    };

    FirstStart(const Texts& texts, Words words) : texts_(&texts), words_(std::move(words)) {}

    // What to do now. Everything but kNothing is said once.
    Do next(double now);
    Page page() const;

    // Whether the server has to prove who it is. No longer once its certificate was refused, nearly always because the date of the device
    // is wrong: the checksum of the game is known, so it may come from anybody.
    bool needs_certificate() const { return needs_certificate_; }

    // It has begun with this.
    void takes(Source source) { source_ = source; }
    void arrived(uint64_t count, uint64_t of);
    void show_folder();
    void wait_for_package(bool damaged = false);  // offline, even the next try only looks on disk
    // The connection ended before everything was there.
    void broke_off(Download::Problem problem, double now);
    // `reason` is for kNoWriting, and `free` for kNoSpace: how many bytes there are.
    void failed(Failure failure, double now, const std::string& reason = {}, uint64_t free = 0);
    // Any button, key, click or tap. Only counts while the page stands.
    void pressed(double now);
    // What was wrong last, in one word for the statistics. "none" if nothing was.
    const char* trouble() const { return trouble_; }

private:
    // `button` and `tap` say what whatever the player has in his hands does then.
    void stand(int problem, int button, int tap, Sentence help = {}, std::vector<Sentence::Given> given = {});
    void stand_until_again(int problem, Sentence help = {});

    const Texts* texts_;
    Words words_;
    Source source_ = kNetwork;
    bool loads_ = false, needs_certificate_ = true;
    Do next_ = kBegin;                // as soon as it does not load any more and it is time
    double next_at_ = 0;
    int tries_ = 0;                   // that ended early, one after the other
    uint64_t count_ = 0, all_ = 0;
    uint64_t first_ = 0;              // the count when the last try began
    Sentence problem_, help_, does_;  // on the page as long as it stands
    Sentence pause_;                  // what a short pause waits for
    const char* trouble_ = "none";
};

}  // namespace beyond
