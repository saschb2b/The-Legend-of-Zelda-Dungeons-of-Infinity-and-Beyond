// Tries what the first page says and does in every case, without a network, a file or a window.
#include <functional>
#include <vector>

#include "app/first_start.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Problem = Download::Problem;
using Failure = FirstStart::Failure;

constexpr uint64_t kMega = 1024 * 1024, kAll = 44 * kMega;
const Texts kTexts;

// Every text that the page can show, for the letters it needs.
void check_text(const std::string& text) {
    for (const char letter : text) check(letter >= ' ' && letter <= '~', "a letter that the page does not have in: " + text);
}

// `detail` with what a button does.
void check_page(const FirstStart& start, const std::string& line, const std::string& detail, const std::string& when) {
    const FirstStart::Page page = start.page();
    const std::string below = page.detail + (page.detail.empty() || page.does.empty() ? "" : " ") + page.does;
    check_same(page.line, line, when);
    check_same(below, detail, when);
    check(page.does.empty() || page.stands, "a button does something only when the page stands: " + when);
    check_text(page.line + below);
}

void check_good_way() {
    FirstStart start(kTexts, {"/data", false});
    check(start.next(5) == FirstStart::kBegin, "it begins by itself");
    check(start.next(5) == FirstStart::kNothing && start.next(1000) == FirstStart::kNothing, "once");
    check_page(start, "Loading the original game", "", "before anybody knows anything");
    start.arrived(0, kAll);
    check_page(start, "Loading the original game", "0 of 44 MB", "at the beginning");
    start.arrived(11 * kMega, kAll);
    check_page(start, "Loading the original game", "11 of 44 MB", "on the way");
    check(start.page().progress == 0.25 && !start.page().stands, "a quarter");
    start.pressed(7);
    check(start.next(8) == FirstStart::kNothing, "a button changes nothing on the way");
    start.arrived(kAll, kAll);
    check(start.page().progress == 1, "everything");
    check_page(start, "Loading the original game", "44 of 44 MB", "at the end");
}

void check_breaks() {
    FirstStart start(kTexts, {"/data", false});
    double now = 0;
    start.next(now);
    start.arrived(2 * kMega, kAll);
    // Three times by itself
    for (const double pause : {1.0, 2.0, 4.0}) {
        start.broke_off(Problem::kBrokenOff, now);
        check_page(start, "Loading the original game", "Waiting for the server", "after a break");
        check(!start.page().stands && start.next(now + pause - 0.01) == FirstStart::kNothing, "a pause");
        now += pause;
        check(start.next(now) == FirstStart::kContinue, "goes on by itself after a pause");
    }
    start.broke_off(Problem::kBrokenOff, now);
    check_page(start, "The connection broke off.", "Any button goes on from 2 MB.", "after the third");
    check(start.page().stands, "the page stands");
    check(start.next(now + 9) == FirstStart::kNothing && start.next(now + 10) == FirstStart::kContinue, "later it tries again by itself");
    check_page(start, "The connection broke off.", "Any button goes on from 2 MB.", "and says nothing of it");
    start.pressed(now + 10);
    check_page(start, "The connection broke off.", "Any button goes on from 2 MB.", "a button during that changes nothing");
    start.broke_off(Problem::kNoNetwork, now + 11);
    check_page(start, "There is no network.", "Connect this device. Any button tries again.", "the reason changes");
    start.pressed(now + 12);
    check_page(start, "Loading the original game", "Trying again", "after a button");
    check(start.next(now + 12.5) == FirstStart::kNothing && start.next(now + 12.6) == FirstStart::kContinue, "it goes on at once");
    start.broke_off(Problem::kNoNetwork, now + 12.7);
    check(start.page().stands, "and says at once if that did not help");
    start.pressed(now + 13);
    start.next(now + 14);
    start.arrived(2 * kMega, kAll);
    check(start.page().detail == "Trying again", "nothing new has come");
    start.arrived(2 * kMega + 1, kAll);
    check_page(start, "Loading the original game", "2 of 44 MB", "something has come");

    // A connection that breaks again and again but brings something each time never bothers anybody
    uint64_t count = 3 * kMega + 1;
    start.arrived(count, kAll);
    for (int i = 0; i < 30; i++) {
        now += 100;
        start.broke_off(Problem::kBrokenOff, now);
        check(!start.page().stands && start.next(now + 1) == FirstStart::kContinue, "a poor connection");
        start.arrived(count += kMega, kAll);
    }
    // One that brings nothing does
    for (int i = 0; i < 4; i++) {
        now += 100;
        start.broke_off(Problem::kNoAnswer, now);
        start.next(now + 50);
        start.arrived(count += 10, kAll);
        check(!start.page().stands, "something has come, but it is little");
    }
    start.broke_off(Problem::kNoAnswer, now);
    check_page(start, "The server does not answer.", "Any button tries again.", "a very poor connection");
}

void check_problems() {
    FirstStart local(kTexts, {"/data", false});
    local.next(1);
    local.wait_for_package();
    check_page(local, "The pictures and sounds are missing.", "Put zeldadoi.zip from PortMaster into /data. Any button tries again.", "offline");
    check(local.next(1000) == FirstStart::kNothing, "no automatic retries");
    local.pressed(1000);
    check(local.next(1001) == FirstStart::kBegin, "look for the package again");
    local.wait_for_package(true);
    check_page(local, "zeldadoi.zip is damaged or another version.", "Put zeldadoi.zip from PortMaster into /data. Any button tries again.", "bad package");

    const auto after = [](const std::function<void(FirstStart&)>& happens, FirstStart::Words words = {"/data", false}) {
        FirstStart start(kTexts, words);
        start.next(0);
        happens(start);
        return start;
    };
    // As it goes when nothing ever comes: three tries, then the page says it
    const auto broken = [&](Problem problem, FirstStart::Words words = {"/data", false}) {
        return after([&](FirstStart& start) {
            for (double now = 0; !start.page().stands; now += 100) {
                start.broke_off(problem, now);
                if (!start.page().stands) check(start.next(now + 50) == FirstStart::kBegin, "begins anew if nothing has come");
            }
        }, words);
    };
    check_page(broken(Problem::kNoNetwork), "There is no network.", "Connect this device. Any button tries again.", "no network");
    check_page(broken(Problem::kNoAnswer), "The server does not answer.", "Any button tries again.", "no answer");
    check_page(broken(Problem::kNotThere), "The server does not have the game at the moment.", "Any button tries again.", "404");
    check_page(broken(Problem::kNoNetwork, {"/data", true}), "There is no network.", "Connect this device. A tap tries again.", "on a phone");
    check_page(broken(Problem::kBrokenOff), "The connection broke off.", "Any button tries again.", "broken off before anything came");
    FirstStart no_way = broken(Problem::kNoWay);
    check_page(no_way, "This device cannot load the game by itself.", "Put zeldadoi.zip from PortMaster into /data. Any button goes on.", "no curl");
    check(no_way.next(1e9) == FirstStart::kNothing, "that does not change by itself");

    FirstStart start = after([](FirstStart& it) { it.failed(Failure::kNoSpace, 0, "", 37 * kMega); });
    check_page(start, "There is no space left.", "The game needs 100 MB, 37 are free. Any button tries again.", "a full disk");
    check(start.next(1e9) == FirstStart::kNothing, "it waits for the player");
    start.pressed(1e9);
    check(start.next(1e9 + 1) == FirstStart::kBegin, "and begins anew then");
    start = after([](FirstStart& it) { it.failed(Failure::kNoWriting, 0, "Permission denied"); });
    check_page(start, "The game cannot be stored.", "/data: Permission denied. Any button tries again.", "a folder that nobody may write to");

    start = after([](FirstStart& it) {
        it.arrived(5 * kMega, kAll);
        it.failed(Failure::kWrongFile, 0);
    });
    check_page(start, "What came is not the right file.", "Any button loads it again.", "another file");
    start.pressed(1);
    check(start.next(2) == FirstStart::kBegin && start.page().progress == 0, "from its first byte on");

    start = after([](FirstStart& it) { it.failed(Failure::kBusy, 10); });
    check_page(start, "Another window is loading the game.", "This one goes on when it is there.", "two programs");
    check(start.next(10.5) == FirstStart::kNothing && start.next(11) == FirstStart::kBegin, "it looks again every second");
}

// The checksum of the game is known, so a certificate that is not valid is no reason to stop.
void check_certificate() {
    FirstStart start(kTexts, {"/data", false});
    check(start.needs_certificate() && start.next(0) == FirstStart::kBegin, "first the server has to prove who it is");
    start.broke_off(Problem::kCertificate, 1);
    check(!start.needs_certificate() && start.next(1) == FirstStart::kBegin, "then it need not, at once");
    check_page(start, "Loading the original game", "", "and the page says nothing");
    start.arrived(2 * kMega, kAll);
    start.broke_off(Problem::kBrokenOff, 2);
    check(start.next(3) == FirstStart::kContinue && !start.needs_certificate(), "also later");

    FirstStart other(kTexts, {"/data", false});
    other.next(0);
    other.arrived(2 * kMega, kAll);
    other.broke_off(Problem::kBrokenOff, 1);
    other.next(2);
    other.broke_off(Problem::kCertificate, 3);
    check(other.next(3) == FirstStart::kContinue, "from where it was");
    for (double now = 4; !other.page().stands; now += 100) {
        other.broke_off(Problem::kCertificate, now);
        if (!other.page().stands) other.next(now + 50);
    }
    check_page(other, "The server does not answer.", "Any button tries again.", "a loader that refuses it all the same");
}

void check_file() {
    FirstStart start(kTexts, {"/data", false});
    check(start.next(0) == FirstStart::kBegin, "a file that lies there already");
    start.takes(FirstStart::kFile);
    start.arrived(22 * kMega, kAll);
    check_page(start, "Unpacking the original game", "22 of 44 MB", "on the way");
    start.failed(Failure::kWrongFile, 3);
    check_page(start, "zeldadoi.zip is damaged or another version.", "Any button loads the game from the network.", "a wrong one");
    start.pressed(4);
    check(start.next(5) == FirstStart::kBegin, "then the network");
    start.takes(FirstStart::kNetwork);
    check_page(start, "Loading the original game", "Trying again", "from there");
}

// The page speaks another language from its next picture on, whatever it says at that moment.
void check_language() {
    Texts texts;
    FirstStart start(texts, {"/data", false});
    start.next(0);
    start.arrived(2 * kMega, kAll);
    start.failed(Failure::kNoWriting, 1, "Permission denied");
    const std::string french = "msgid \"\"\nmsgstr \"Language: fr\\n\"\n\n"
                               "msgctxt \"start.no_writing\"\nmsgid \"The game cannot be stored.\"\nmsgstr \"Le jeu ne peut pas être enregistré.\"\n\n"
                               "msgctxt \"start.no_writing.help\"\nmsgid \"{folder}: {reason}.\"\nmsgstr \"{reason} ({folder}).\"\n";
    check(texts.speak("fr", french).empty(), "a language without mistakes");
    const FirstStart::Page page = start.page();
    check_same(page.line, "Le jeu ne peut pas être enregistré.", "in French");
    check_same(page.detail, "Permission denied (/data).", "the values stand where the language wants them");
    check_same(page.does, "Any button tries again.", "what is not translated is English");
}

}  // namespace

int main() {
    check_good_way();
    check_breaks();
    check_problems();
    check_certificate();
    check_file();
    check_language();
    return result();
}
