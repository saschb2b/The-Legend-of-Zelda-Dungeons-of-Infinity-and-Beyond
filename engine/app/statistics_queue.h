// What the anonymous statistics send, in which words, and when: ../../docs/STATISTICS.md.
//
// It only decides, as UpdateSteps does for new versions. It hears what has happened, what the player has answered and what the server says, and
// gives the text for the server and the one for the file in which the rest waits for a network. The network, the file and the clocks are the
// business of app/statistics.h. `now` are seconds of any clock that goes on evenly, `date` those since 1970, as the device believes.
//
//     StatisticsQueue queue(sender);
//     queue.read(file, end);                          // what earlier starts have left
//     queue.answer(true);                             // nothing is sent before, only kept, and nothing is even kept after a No
//     queue.add({"/floor/03-prison", "boss", "{\"won\":true}"}, "low", now);
//     if (queue.is_due(now, calm)) send(queue.take(now, date));
//     queue.heard(problem, status, answer, now);      // what has come of it
#pragma once

#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "library/program.h"
#include "system/download.h"

namespace beyond {

class StatisticsQueue {
public:
    using Event = StatisticsTalk::Event;
    // What every event of one start says.
    struct Sender {
        std::string version;               // "3.0.0"
        std::string chip, system, device;  // "Mali-G31", "ROCKNIX", "handheld"
        std::string screen, language;      // "640x480", "en"
        std::string agent;                 // the line "User-Agent"
    };
    // How the start before has ended. After the last two it could not say that itself.
    enum class End { kGood, kCut, kCrash };

    static constexpr size_t kMost = 60;     // events that wait. The oldest go first
    static constexpr double kCalm = 0.4;    // for so many seconds nothing has to move before anything is sent
    static constexpr double kBetween = 20;  // seconds until the next events go
    static constexpr double kLater = 600;   // and after a try that has failed
    static constexpr int kTries = 3;        // that may fail in one start

    explicit StatisticsQueue(Sender sender) : sender_(std::move(sender)) {}

    // The file that earlier starts have left.
    void read(std::string_view file, End end);
    // The file for the next start: what waits and is not on its way to the server, and the will. Empty if there is nothing to keep.
    std::string file(double now, double date) const;

    void answer(bool yes);
    // Something has happened, while the game was shown in this quality.
    void add(const Event& event, const std::string& view, double now);
    // Only for the file, in place of what was given before: how it went until now in the place where the player is, and that the program came to its
    // end there. The next start tells both if this one never says how it ends.
    void set_will(const Event& stay, const Event& end, const std::string& view, double now);
    void clear_will() { will_.clear(); }

    // Whether something has to be sent now. `calm` says that nobody would see a picture that comes late.
    bool is_due(double now, bool calm);
    // The same when the program ends or leaves the display. Then only a server that has answered in this start is worth it.
    bool is_worth_a_last_try() const { return works_ && under_way_ == 0 && !waiting_.empty(); }
    // The next message. What is in it counts as sent, until heard() says something else.
    Download::Message take(double now, double date);
    void heard(Download::Problem problem, int status, std::string_view answer, double now);

private:
    struct Waiting {
        Event event;
        std::string view;
        double moment = 0;
        std::string text;  // of an earlier start: the whole of it, and nothing in the others
    };

    std::string text_of(const Waiting& one, double now, double date) const;
    void forget(size_t count);

    Sender sender_;
    std::optional<bool> answer_;
    std::deque<Waiting> waiting_;
    size_t old_ = 0;        // so many of the first are from earlier starts,
    size_t under_way_ = 0;  // and so many of the first are on their way
    std::vector<Waiting> will_;  // none, or both
    double last_moment_ = 0;
    double calm_since_ = -1, next_at_ = 0;
    int failures_ = 0;
    bool works_ = false;  // the last message has arrived
    std::string token_;   // from the last answer: with it the server takes all events of a start for one visit
};

}  // namespace beyond
