// The anonymous statistics (../../docs/STATISTICS.md): takes what the scripts tell and what the program knows itself, asks StatisticsQueue what to do,
// and does it, with Download and one small file beside the options.
//
// The game never waits for it. On most systems a program has to be started for a message, so that only happens while a page is open.
#pragma once

#include <string>

#include "app/statistics_queue.h"
#include "library/pace.h"
#include "library/program.h"
#include "system/download.h"

namespace beyond {

struct Options;

class Statistics {
public:
    // Our own Umami.
    static constexpr const char* kAddress = "https://umami.saschb2b.com/api/batch";
    static constexpr const char* kFile = "statistics.txt";

    // Where this start sends to. Empty if it sends nothing and does not ask either: only a player who has opened a release is counted, so no
    // option of a test may be there, and in the browser it has to be our own page. BEYOND_STATISTICS in the environment names a server instead,
    // for tests. DO_NOT_TRACK there keeps everything away.
    static std::string address_of(const Options& options);

    struct Request {
        std::string address;
        std::string file;  // where the rest waits for a later start. Empty to keep nothing
        StatisticsQueue::Sender sender;
        StatisticsQueue::End before = StatisticsQueue::End::kGood;  // how the start before has ended
    };

    ~Statistics() { stop(); }

    void start(Request request);
    // Whether the player has to be asked.
    bool can() const { return !request_.address.empty(); }

    // In every turn of the program's loop, between the steps and their picture. `view` is the quality in which the game is shown, in the words of the
    // options, and `now` are the seconds with which Pace counts.
    void work(AboutProgram& about, const std::string& view, double now);
    // Something that the scripts cannot know.
    void add(const StatisticsTalk::Event& event, double now) { queue_.add(event, view_, now); }
    // The program leaves the display, and may never come back.
    void rest(AboutProgram& about, double now);
    // The game ends.
    void end(AboutProgram& about, double now);
    // Everything is closed. What still has to be said goes on its way, or into the file.
    void stop();

private:
    void hear(AboutProgram& about, double now);
    void leave(Pace& pace, double now);
    void write_will(const Pace& pace, double now);
    void send(double now);
    void take_answer(double now);
    void keep(double now);
    double date() const;

    Request request_;
    StatisticsQueue queue_{{}};
    Download download_;
    std::string said_;          // by the server, so far
    std::string place_, view_;  // where the player is, and how it is shown
    std::string update_;        // the state of the new version when we last looked
    double kept_at_ = -1;
    double last_ = 0;           // the latest `now`
    bool sends_ = false, changed_ = false, arrived_ = false;
};

}  // namespace beyond
