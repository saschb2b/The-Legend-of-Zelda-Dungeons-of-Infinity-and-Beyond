// statistics.txt as another program may have left it, and the answers of the server: app/statistics_queue.cpp.
#include "app/statistics_queue.h"

#include "script/json.h"
#include "tests/fuzz/values.h"

namespace beyond {

namespace {

constexpr double kDate = 1.8e9;  // of the year 2027

StatisticsQueue make_queue() { return StatisticsQueue({"3.0.0", "Mali-G31", "ROCKNIX", "handheld", "640x480", "en", "Beyond/3.0.0"}); }

void look_at_message(const Download::Message& message) {
    Memory memory;
    Value value;
    std::string error;
    must(read_json(memory, *make_text(message.json), value, error), "what is sent is JSON");
    for (const std::string& line : {message.agent, message.header}) must(line.find_first_of("\r\n\"\\") == line.npos, "a header is one line of letters");
}

}  // namespace

void fuzz_statistics(Bytes all) {
    using End = StatisticsQueue::End;
    Pieces in(all);
    const int how = in.byte() % 4;
    const size_t answer_size = in.byte();
    const std::string_view answer = in.text(answer_size), file = in.text(in.left());
    StatisticsQueue queue = make_queue(), next = make_queue();
    queue.read(file, how % 2 != 0 ? End::kCrash : how == 2 ? End::kCut : End::kGood);
    must(!queue.is_due(1, true), "nothing is sent before a Yes");
    queue.answer(true);
    queue.add({"/floor/03-prison", "boss", "{\"won\":true}"}, "low", 1);
    for (int i = 1; i <= 3; i++) {
        const double now = i * 1000;
        queue.is_due(now, true);
        if (!queue.is_due(now + 1, true)) break;
        look_at_message(queue.take(now + 1, kDate));
        queue.heard(Download::Problem::kNone, 200, answer, now + 2);
        queue.add({"/village/store", "", ""}, "low", now + 3);
    }
    next.read(queue.file(5000, kDate), End::kGood);
    next.answer(true);
    next.is_due(1, true);
    if (next.is_due(2, true)) look_at_message(next.take(2, kDate));
    next.answer(false);
    must(next.file(3, kDate).empty() && !next.is_due(4000, true), "nothing is kept or sent after a No");
}

}  // namespace beyond
