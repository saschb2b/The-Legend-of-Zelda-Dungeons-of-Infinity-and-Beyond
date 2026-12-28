// What the statistics send and keep, and when, without a network and a file: app/statistics_queue.h and statistics_words.h.
#include <string>
#include <vector>

#include "app/statistics_queue.h"
#include "app/statistics_words.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using End = StatisticsQueue::End;
using Problem = Download::Problem;

constexpr double kDate = 1798200000;  // when `now` is 0
const std::string kGood = R"({"size":1,"processed":1,"errors":0,"details":[],"cache":"abc.DEF-1_2"})";
const std::string kBegin = R"({"type":"event","payload":{"website":"dc9e84a7-e431-499d-b892-8a64882aa8dd","hostname":"dungeons-of-infinity-and-beyond.saschb2b.com")";
const std::string kDevice = R"("title":"Mali-G31, ROCKNIX","tag":"3.0.0","browser":"Mali-G31","os":"ROCKNIX","device":"handheld","screen":"640x480","language":"en")";

StatisticsQueue make() { return StatisticsQueue({"3.0.0", "Mali-G31", "ROCKNIX", "handheld", "640x480", "en", "Somebody/1.0"}); }

std::string view(const std::string& place, int time) {
    return kBegin + R"(,"url":")" + place + R"(?view=low",)" + kDevice + R"(,"timestamp":)" + std::to_string(static_cast<int64_t>(kDate) + time) + "}}";
}

// Whether a message is due after the time that nothing has to move.
bool is_due(StatisticsQueue& queue, double now) { return queue.is_due(now, true), queue.is_due(now + StatisticsQueue::kCalm, true); }

int count(const std::string& text, const std::string& part) {
    int found = 0;
    for (size_t at = 0; (at = text.find(part, at)) != text.npos; at += part.size()) found++;
    return found;
}

void check_answer() {
    const StatisticsQueue::Event stay = {"/floor/00-forest", "pace", R"({"fps":30})"}, end = {"/floor/00-forest", "cut", R"({"minutes":5})"};
    StatisticsQueue queue = make();
    queue.add({"/title", "", ""}, "low", 5);
    queue.set_will(stay, end, "low", 9);
    check(!is_due(queue, 10) && !queue.is_worth_a_last_try(), "nothing goes before an answer");
    check(count(queue.file(10, kDate + 10), "\n") == 3, "but it waits for one");
    queue.answer(false);
    queue.add({"/title", "", ""}, "low", 11);
    queue.set_will(stay, end, "low", 12);
    check(!is_due(queue, 20), "nothing goes after a No");
    check_same(queue.file(20, kDate), "", "and nothing is kept");
    queue.answer(true);
    check(!is_due(queue, 30), "what was before a No is gone");
    queue.add({"/title", "", ""}, "low", 31);
    check(is_due(queue, 40), "it goes after a Yes");
    queue.answer(false);
    check(!is_due(queue, 50) && queue.file(50, kDate).empty(), "a later No takes everything away");

    // The very first start: an adventure before the question, and a program that is ended in the middle of it.
    StatisticsQueue first = make();
    first.add({"/title", "install", R"({"problem":"none"})"}, "", 3);
    first.add({"/floor/00-forest", "", ""}, "low", 8);
    first.set_will(stay, end, "low", 300);
    const std::string kept = first.file(300, kDate + 300);
    StatisticsQueue yes = make(), no = make();
    yes.read(kept, End::kCut), no.read(kept, End::kCut);
    check(!is_due(yes, 1) && count(yes.file(2, kDate), "\n") == 4, "the next start waits for the answer as well");
    yes.answer(true), no.answer(false);
    check(is_due(yes, 5), "and sends what the first one has left");
    const std::string sent = yes.take(6, kDate).json;
    check(count(sent, R"("type":"event")") == 4 && count(sent, "install") == 1 && count(sent, R"("name":"cut")") == 1, "all of it: " + sent);
    check(!is_due(no, 5) && no.file(6, kDate).empty(), "or deletes it");
}

void check_message() {
    StatisticsQueue queue = make();
    queue.answer(true);
    queue.add({"/floor/03-prison", "", ""}, "low", 100);
    queue.add({"/floor/03-prison", "boss", R"({"won":true})"}, "low", 100.2);
    check(!queue.is_due(101, false) && !queue.is_due(102, true) && !queue.is_due(102.1, true), "not while something moves, and not at once");
    check(!queue.is_due(102.2, false) && !queue.is_due(103, true), "a page that was closed again");
    check(queue.is_due(103.5, true), "on a page");
    const Download::Message message = queue.take(104, kDate + 104);
    const std::string boss = kBegin + R"(,"url":"/floor/03-prison?view=low",)" + kDevice + R"(,"name":"boss","data":{"won":true},"timestamp":1798200101}})";
    check_same(message.json, "[" + view("/floor/03-prison", 100) + "," + boss + "]", "two events in one second keep their order");
    check_same(message.agent, "Somebody/1.0", "who sends it");
    check_same(message.header, "", "nothing is known of the server yet");
    check(!is_due(queue, 110) && !queue.is_worth_a_last_try() && queue.file(110, kDate).empty(), "it is on its way");

    queue.add({"/tent", "", ""}, "", 111);
    queue.heard(Problem::kNone, 200, kGood, 112);
    check(!is_due(queue, 115) && queue.is_worth_a_last_try(), "the next one waits, but not at the end");
    check(is_due(queue, 133), "for a while");
    check_same(queue.take(134, 5000).header, "x-umami-cache: abc.DEF-1_2", "and belongs to the same visit");
    queue.heard(Problem::kNone, 200, kGood, 135);
    queue.add({"/title", "", ""}, "low", 200);
    check(is_due(queue, 200) && count(queue.take(201, 5000).json, "timestamp") == 0, "a device with a wrong date says no time");
}

void check_troubles() {
    const auto after = [](Problem problem, int status, const std::string& answer) {
        StatisticsQueue queue = make();
        queue.answer(true);
        queue.add({"/title", "", ""}, "low", 0);
        queue.take(1, kDate);
        queue.heard(problem, status, answer, 2);
        return queue;
    };
    StatisticsQueue lost = after(Problem::kNoNetwork, 0, "");
    check(!is_due(lost, 100) && !lost.is_worth_a_last_try() && count(lost.file(3, kDate + 3), "\n") == 1, "without a network it waits");
    for (int i = 1; i < StatisticsQueue::kTries; i++) {
        const double now = 2 + i * (StatisticsQueue::kLater + 1);
        check(is_due(lost, now), "and tries again");
        lost.take(now, kDate);
        lost.heard(Problem::kNoAnswer, 0, "", now);
    }
    check(!is_due(lost, 1e6) && !lost.file(3, kDate).empty(), "but not for ever");
    check(!after(Problem::kNotThere, 502, "").file(3, kDate).empty(), "a server that is out of order");
    check(after(Problem::kNotThere, 400, "").file(3, kDate).empty(), "a server that does not want it");
    check(after(Problem::kNone, 200, R"({"beep":"boop"})").file(3, kDate).empty(), "a server that takes us for a robot");
    StatisticsQueue mute = after(Problem::kNoWay, 0, "");
    check(!is_due(mute, 1e6) && !mute.file(3, kDate).empty(), "a device that cannot send");
}

void check_file() {
    StatisticsQueue before = make();
    before.answer(true);
    for (int i = 0; i < 70; i++) before.add({"/floor/" + std::to_string(i), "", ""}, "low", i * 10);
    const std::string file = before.file(1000, kDate + 1000);
    check(count(file, "\n") == static_cast<int>(StatisticsQueue::kMost) && count(file, "/floor/9?") == 0 && count(file, "/floor/10?") == 1, "the oldest go first");
    check_same(file.substr(0, file.find('\n')), view("/floor/10", 100), "one line of it");

    StatisticsQueue next = make();
    next.read(file.substr(0, file.size() - 200) + "\n[]\nnonsense\n" + kBegin + "}\n" + kBegin + "\x01}}\n", End::kGood);
    next.answer(true);
    next.add({"/title", "", ""}, "low", 1);
    check(is_due(next, 5), "what is left of a file");
    const Download::Message old = next.take(6, kDate);
    check(count(old.json, R"("type":"event")") == static_cast<int>(StatisticsQueue::kMost) - 1 && count(old.json, "/title") == 0, "goes alone, without what is damaged");
    next.heard(Problem::kNone, 200, kGood, 7);
    check(is_due(next, 8), "then that of this start");
    const Download::Message now = next.take(9, kDate);
    check(count(now.json, "/title") == 1 && now.header.empty(), "which is another visit");
}

void check_will() {
    StatisticsQueue before = make();
    before.answer(true);
    before.add({"/title", "", ""}, "low", 1);
    before.set_will({"/floor/03-prison", "pace", R"({"fps":30})"}, {"/floor/03-prison", "cut", R"({"minutes":5})"}, "low", 300);
    const std::string file = before.file(300, kDate + 300);
    before.clear_will();
    check(count(before.file(300, kDate + 300), "\n") == 1, "a program that ends by itself leaves no will");
    const auto told = [&](End end) {
        StatisticsQueue next = make();
        next.read(file, end);
        next.answer(true);
        const std::string text = next.take(5, kDate).json;
        return std::to_string(count(text, R"("name":"pace")")) + std::to_string(count(text, R"("name":"cut")")) + std::to_string(count(text, R"("name":"crash")"));
    };
    check_same(told(End::kGood), "100", "an app that ended in the background");
    check_same(told(End::kCut), "110", "a program that was ended from outside");
    check_same(told(End::kCrash), "101", "a crash");
}

void check_words() {
    const std::vector<std::vector<std::string>> systems = {
        {"ROCKNIX 20250517", "ROCKNIX"}, {"Android 14", "Android"}, {"Windows 11 build 26100", "Windows"}, {"Windows 10 build 19045 in Wine", "Windows in Wine"},
        {"Chrome 131 on Windows", "Chrome on Windows"}, {"A browser", "A browser"}, {"macOS 15.1", "macOS"}, {"Ubuntu 24.04.1 LTS", "Ubuntu"}, {"muOS", "muOS"},
        {"Horizon 19.0.1 with Atmosphere", "Horizon"}, {"Samsung Internet 23 on Android", "Samsung Internet"}, {"Debian GNU/Linux 12 (bookworm)", "Debian GNU/Linux"}, {"3000", "other"}};
    for (const std::vector<std::string>& one : systems) check_same(system_without_numbers(one[0]), one[1], one[0]);
    const std::vector<std::vector<std::string>> chips = {
        {"Mali-G31", "Mali-G31"}, {"Adreno (TM) 650", "Adreno 650"}, {"NVIDIA GeForce RTX 3070 Laptop GPU/PCIe/SSE2", "GeForce RTX 3070"},
        {"Mesa Intel(R) UHD Graphics 620 (KBL GT2)", "UHD Graphics 620"}, {"AMD Radeon RX 6700 XT (radeonsi, navi22)", "Radeon RX 6700 XT"}};
    for (const std::vector<std::string>& one : chips) check_same(chip_in_short(one[0]), one[1], one[0]);
    check_same(view_in_short("High, automatic") + view_in_short("flat view") + view_in_short("Low"), "highflatlow", "the quality");

    Pace pace;
    double now = 0;
    const auto see = [&](int pictures, double each, const TimeSpent& spent = {}) {
        for (int i = 0; i < pictures; i++) pace.show("Floor 1", true), pace.shown(now += each, spent);
    };
    see(60, 1.0 / 60);
    check_same(describe_stay(pace.take_stay()), "", "only a moment");
    TimeSpent slow;
    slow.add(TimeSpent::kDrawing, 0.2);
    slow.add(TimeSpent::kDrawing, "shader relief", 0.19);
    see(1, 0.4), see(1200, 1.0 / 60), see(1, 0.22, slow), see(400, 1.0 / 30);
    check_same(describe_stay(pace.stay()), R"({"fps":50,"lowest":30,"longest":500,"loading":500,"minutes":1,"by":"shader relief"})", "a slow place");
    check(pace.take_stay().seconds > 30 && pace.stay().seconds == 0, "the next stay begins anew");
    pace.limit(true);
    see(400, 1.0 / 30);
    check_same(describe_stay(pace.take_stay()), "", "a place where the player wants fewer pictures");
    pace.shown(now += 1);
    check(pace.shows_page(), "a page");
}

}  // namespace

int main() {
    check_answer();
    check_message();
    check_troubles();
    check_file();
    check_will();
    check_words();
    return result();
}
