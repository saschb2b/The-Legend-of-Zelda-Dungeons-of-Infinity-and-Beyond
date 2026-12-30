// Tries what the page of the updates says and does in every case, without a network, a file or a window.
#include <string>
#include <vector>

#include "app/updates.h"
#include "language/keys.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Way = UpdateSteps::Way;
using Problem = Download::Problem;

const UpdateSteps::Platform kPc = {Way::kReplaces, "PC.zip", "Game"}, kHandheld = {Way::kReplaces, "Handheld.zip", "folder/game"},
                            kPhone = {Way::kOpensPage, "game.apk", ""}, kWebsite = {Way::kReloads, "", ""},
                            kLaunched = {Way::kLauncher, "PC.zip", "Game"}, kStore = {Way::kOpensPage, "game.apk", "", text::menus_updates_says_side_store};

std::string release(const std::string& tag, const std::vector<std::string>& files, const std::string& more = {}) {
    std::string text = R"({"tag_name":")" + tag + R"(","html_url":"https://a.b/)" + tag + R"(","body":"- What is new in )" + tag + "\"" + more + R"(,"assets":[)";
    for (const std::string& name : files) {
        if (text.back() != '[') text += ",";
        text += R"({"name":")" + name + R"(","state":"uploaded","size":100000,"digest":"sha256:)" + std::string(64, 'a') + R"(","browser_download_url":"https://a.b/)" + tag + "/" + name + "\"}";
    }
    return text + "]}";
}

const std::string kList = "[" + release("v2.5.0", {"game.apk", "PC.zip", "Handheld.zip"}, R"(,"prerelease":true)") + "," +
                          release("v2.4.1", {"game.apk"}) + "," + release("v2.4.0", {"PC.zip", "Handheld.zip"}) + "," +
                          release("v2.3.1", {"PC.zip", "game.apk"}) + "," + release("v2.3.0", {"PC.zip"}) + "]";

void check_state(const UpdateSteps& steps, const std::string& state, const std::string& message, const std::string& when) {
    check_same(steps.state().state, state, when);
    check_same(Texts::english(steps.state().message), message, when);
}

// Asked and answered.
UpdateSteps checked(const std::string& installed, const UpdateSteps::Platform& platform, const std::string& list = kList) {
    UpdateSteps steps(installed, platform);
    steps.ask("check");
    check(steps.next(0) == UpdateSteps::kLoadList && steps.next(0) == UpdateSteps::kNothing, "it loads the list once");
    check_state(steps, "checking", "Looking for a new version...", "while it looks");
    steps.listed(list);
    return steps;
}

void check_replacement() {
    Updates::Request request{"2.3.0", "https://a.b/releases", "game", kPc};
    check(request.can_replace(), "a PC can replace its program before asking for a list");
    request.platform = kHandheld;
    check(request.can_replace(), "a handheld can replace its program too");
    for (const auto& platform : {kWebsite, kPhone, kStore, kLaunched}) {
        request.platform = platform;
        check(!request.can_replace(), "a page, a store or a launcher brings the new program");
    }
    request.platform = kPc;
    request.program.clear();
    check(!request.can_replace(), "there is no program to replace");
    request.program = "game";
    request.address.clear();
    check(!request.can_replace(), "updates are disabled");
}

void check_choice() {
    UpdateSteps pc = checked("2.3.0", kPc);
    check_state(pc, "available", "", "a new version");
    check_same(pc.state().available, "2.4.0", "the newest with a file for this device");
    check_same(pc.state().notes, "# 2.4.0\n- What is new in v2.4.0\n\n# 2.3.1\n- What is new in v2.3.1", "notes");
    check_same(pc.file().address, "https://a.b/v2.4.0/PC.zip", "its file");

    UpdateSteps handheld = checked("2.3.0", kHandheld);
    check_same(handheld.file().address, "https://a.b/v2.4.0/Handheld.zip", "a handheld has a file of its own");
    check_same(checked("2.4.0", kHandheld).state().state, "current", "the version before has none, and this one is installed");

    UpdateSteps phone = checked("2.3.0", kPhone);
    check_state(phone, "available", "Its page opens in your browser.", "a phone");
    check_same(phone.state().available, "2.4.1", "a phone has its own newest");
    phone.ask("install");
    check(phone.next(0) == UpdateSteps::kOpenPage, "it opens the page");
    check_same(phone.page(), "https://a.b/v2.4.1", "of that version");
    check_same(phone.state().state, "available", "and stays");

    check_state(checked("2.3.0", kStore), "available", "SideStore or AltStore brings it.", "a system on which somebody else brings it");

    UpdateSteps website = checked("2.3.0", kWebsite);
    check_state(website, "available", "", "a website has everything of a release");
    check_same(website.state().available, "2.4.1", "a website has everything of a release");
    website.ask("install");
    check_state(website, "ready", "The game starts again with the new version.", "there is nothing to load");
    check(website.next(0) == UpdateSteps::kNothing && !website.restarts(), "there is nothing to load");
    website.ask("restart");
    check(website.restarts(), "the page is loaded again");

    UpdateSteps launched("2.3.0", kLaunched);
    check_same(launched.state().state, "idle", "somebody else brings new versions, and nobody has asked");
    for (const char* action : {"check", "check", "install", "restart"}) {
        launched.ask(action);
        check_state(launched, "elsewhere", "RecompLauncher keeps this game up to date.", action);
        check(launched.next(9) == UpdateSteps::kNothing && !launched.restarts(), "and nothing happens");
    }
    launched.ask("cancel");
    check_same(launched.state().state, "idle", "the page is left");

    for (const char* newest : {"2.4.0", "2.4.7", "3.0.0"}) check_state(checked(newest, kPc), "current", "You have the newest version.", newest);
    check_same(checked("dev", kPc).state().notes, "# 2.4.0\n- What is new in v2.4.0", "a build without a number only gets the newest notes");
    check_state(checked("2.3.0", kPc, "[]"), "current", "You have the newest version.", "no releases at all");
    check_state(checked("2.3.0", kPc, "<html>Welcome</html>"), "error", "The list of versions cannot be read right now. Please try again later.", "no list");
}

// Two betas of 3.0.0, the second one not for every device, and a version that only GitHub calls a pre-release.
void check_previews() {
    const std::string more = R"(,"prerelease":true)";
    const std::string beta = release("v3.0.0-beta.2", {"PC.zip", "Handheld.zip", "game.apk"}, more);
    const std::string called = release("v2.9.0", {"PC.zip", "game.apk"}, more), old = release("v2.4.0", {"PC.zip", "Handheld.zip", "game.apk"});
    const std::string betas = "[" + release("v3.0.0-beta.10", {"PC.zip"}) + "," + beta + "," + called + "," + old + "]";
    const std::string all = "[" + release("v3.0.0", {"PC.zip", "Handheld.zip"}) + "," + betas.substr(1);

    for (const char* installed : {"2.3.0", "dev"}) {
        const UpdateSteps steps = checked(installed, kPc, betas);
        check_same(steps.state().available, "2.4.0", std::string("a preview is not for ") + installed);
        check(!steps.state().preview && steps.state().notes == "# 2.4.0\n- What is new in v2.4.0", "nor what it says");
        check_same(checked(installed, kPc, all).state().available, "3.0.0", std::string("the release is for ") + installed);
    }
    for (const char* installed : {"2.4.0", "3.0.0"}) check_state(checked(installed, kPc, betas), "current", "You have the newest version.", installed);

    const UpdateSteps next = checked("3.0.0-beta.2", kPc, betas);
    check_state(next, "available", "", "a beta gets the next one");
    check_same(next.state().available, "3.0.0-beta.10", "a beta gets the next one");
    check(next.state().preview && next.file().address == "https://a.b/v3.0.0-beta.10/PC.zip", "and the page can say what it is");
    check_same(next.state().notes, "# 3.0.0-beta.10\n- What is new in v3.0.0-beta.10", "what is new in the next one");
    const UpdateSteps last = checked("3.0.0-beta.2", kPc, all);
    check(last.state().available == "3.0.0" && !last.state().preview, "a beta gets the release");
    check_same(last.state().notes, "# 3.0.0\n- What is new in v3.0.0\n\n# 3.0.0-beta.10\n- What is new in v3.0.0-beta.10", "and reads all that it has missed");
    check_state(checked("3.0.0-rc.1", kPc, betas), "current", "You have the newest version.", "older ones are not for it");

    const UpdateSteps handheld = checked("3.0.0-beta.1", kHandheld, betas);
    check_same(handheld.file().address, "https://a.b/v3.0.0-beta.2/Handheld.zip", "a handheld gets the last one that has its file");
    check_same(checked("3.0.0-beta.2", kHandheld, betas).state().state, "current", "the tenth has no file for it");
    check_same(checked("2.9.0-rc.1", kPhone, "[" + called + "]").state().available, "2.9.0", "a phone, and what only GitHub calls so");
    check_same(checked("3.0.0-beta.2", kWebsite, betas).state().available, "3.0.0-beta.10", "a website with a beta");
    check_state(checked("2.4.0", kWebsite, betas), "current", "You have the newest version.", "a website without one");
}

void check_good_way() {
    UpdateSteps steps = checked("2.3.0", kPc);
    steps.ask("install");
    check_state(steps, "downloading", "Loading the new version...", "it loads");
    check(steps.next(1) == UpdateSteps::kLoadFile && steps.next(1) == UpdateSteps::kNothing, "it loads once");
    steps.arrived(0);
    check_same(steps.state().percent, 0, "nothing yet");
    steps.arrived(99'999);
    check_same(steps.state().percent, 99, "nearly all");
    steps.arrived(100'000);
    check_same(steps.state().percent, 100, "all");
    for (const char* action : {"check", "install", "restart"}) steps.ask(action);
    check(steps.next(2) == UpdateSteps::kNothing && !steps.restarts(), "nothing disturbs it");
    steps.stored();
    check(steps.next(2) == UpdateSteps::kTry, "it tries the new program");
    steps.tried(true);
    check_state(steps, "ready", "The game starts again with the new version.", "ready");
    steps.ask("check");
    steps.ask("install");
    check(steps.next(3) == UpdateSteps::kNothing && !steps.restarts() && steps.state().state == "ready", "it stays ready");
    steps.ask("restart");
    check(steps.restarts(), "it starts again");
}

void check_other_ways() {
    UpdateSteps steps("2.3.0", kPc);
    check_state(steps, "idle", "", "at the beginning");
    for (const char* action : {"install", "restart", "cancel", "dance", ""}) steps.ask(action);
    check(steps.next(0) == UpdateSteps::kNothing && steps.state().state == "idle" && !steps.restarts(), "nothing to do yet");

    steps = checked("2.3.0", kPc);
    steps.ask("restart");
    check(!steps.restarts(), "nothing to restart with");
    steps.ask("install");
    steps.next(0);
    steps.ask("cancel");
    check_state(steps, "idle", "", "cancelled");
    check(steps.next(0) == UpdateSteps::kStop && steps.next(0) == UpdateSteps::kNothing, "and everything stops");
    check(steps.state().notes.empty() && steps.state().available.empty(), "nothing is left");
    steps.arrived(5);
    steps.stored();
    steps.tried(true);
    steps.listed(kList);
    check(steps.next(0) == UpdateSteps::kNothing && steps.state().state == "idle" && steps.state().percent == 0, "what comes too late does nothing");

    steps = checked("2.3.0", kPc);
    steps.ask("install");
    steps.next(0);
    steps.stored();
    steps.next(0);
    steps.tried(false);
    check_state(steps, "error", "The new version does not start on this device, so this one stays.", "a program for another device");
    steps.ask("restart");
    check(!steps.restarts(), "it does not start that");
    steps.ask("check");
    check(steps.next(0) == UpdateSteps::kLoadList, "looking again after an error");
}

void check_problems() {
    const std::pair<Problem, const char*> texts[] = {
        {Problem::kNoNetwork, "There is no network. Connect this device and try again."},
        {Problem::kNoAnswer, "The server does not answer. Please try again later."},
        {Problem::kNotThere, "The list of versions cannot be read right now. Please try again later."},
        {Problem::kCertificate, "The date of this device seems to be wrong. Set its clock and try again."},
        {Problem::kBrokenOff, "The connection broke off. Please try again."},
        {Problem::kNoWay, "This device cannot look for new versions by itself."},
    };
    for (const auto& [problem, text] : texts) {
        UpdateSteps steps("2.3.0", kPc);
        steps.ask("check");
        steps.next(0);
        steps.broke_off(problem, 1);
        check_state(steps, "error", text, "the list does not come");
        check(steps.next(100) == UpdateSteps::kNothing, "nobody tries again by himself");
    }

    // The file comes in parts. Three breaks in a row without anything new are too many.
    UpdateSteps steps = checked("2.3.0", kPc);
    steps.ask("install");
    steps.next(0);
    double now = 0;
    for (int part = 1; part <= 5; part++) {
        steps.arrived(static_cast<uint64_t>(part) * 10'000);
        steps.broke_off(Problem::kBrokenOff, now);
        check(steps.next(now) == UpdateSteps::kNothing, "a short pause");
        now += 1;
        check(steps.next(now) == UpdateSteps::kGoOn, "then it goes on");
    }
    check_same(steps.state().percent, 50, "half of it");
    uint64_t count = 50'000;
    for (const double pause : {3.0, 8.0}) {
        steps.arrived(count += 100);  // next to nothing does not count
        steps.broke_off(Problem::kNoAnswer, now);
        now += pause - 0.1;
        check(steps.next(now) == UpdateSteps::kNothing, "a longer pause");
        now += 0.1;
        check(steps.next(now) == UpdateSteps::kGoOn && steps.state().state == "downloading", "and once more");
    }
    steps.broke_off(Problem::kNoAnswer, now);
    check_state(steps, "error", "The server does not answer. Please try again later.", "it gives up");
    check(steps.next(now + 100) == UpdateSteps::kNothing && steps.state().percent == 0, "for good");

    steps = checked("2.3.0", kPc);
    steps.ask("install");
    steps.next(0);
    steps.broke_off(Problem::kNotThere, 0);
    check_state(steps, "error", "The server does not have the new version at the moment. Please try again later.", "the file is not there");

    steps = checked("2.3.0", kPc);
    steps.ask("install");
    steps.next(0);
    steps.arrived(500);
    steps.broke_off(Problem::kBrokenOff, 0);
    steps.ask("cancel");
    check(steps.next(0) == UpdateSteps::kStop && steps.next(100) == UpdateSteps::kNothing, "cancelled in a pause");
    steps.failed({text::menus_updates_says_no_space, {{value::folder, "/data"}}});
    check_state(steps, "error", "There is not enough space for the new version in /data.", "what others say");
}

}  // namespace

int main() {
    check_replacement();
    check_choice();
    check_previews();
    check_good_way();
    check_other_ways();
    check_problems();
    return result();
}
