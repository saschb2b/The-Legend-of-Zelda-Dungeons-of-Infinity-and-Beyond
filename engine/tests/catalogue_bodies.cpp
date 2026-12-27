// All bodies that the view builds (catalogue/bodies.h). Each has a name, and what a machine can see of it is right (catalogue/judge.h): it stands on its
// ground, keeps to its drawing, is closed on every side, has no pattern drawn out to stripes, and no more faces than one can see. What is not so yet is in
// known_bodies.h, which only gets shorter. `test_catalogue_bodies tell [WORD ...]` prints the numbers of all bodies, or of those with such a name.
#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "catalogue/judge.h"
#include "known_bodies.h"
#include "system_checks.h"

using namespace beyond;

namespace {

std::set<std::string> words_of(const char* text) {
    std::set<std::string> words;
    for (const char* at = text; *at;) {
        const size_t length = std::strcspn(at, " ");
        if (length) words.emplace(at, length);
        at += length + (at[length] == ' ');
    }
    return words;
}

bool is_name(const std::string& name) {
    const size_t slash = name.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 == name.size()) return false;
    return std::all_of(name.begin(), name.end(), [](char letter) { return (letter >= 'a' && letter <= 'z') || letter == '-' || letter == '/'; }) && name.find('/', slash + 1) == std::string::npos;
}

// The worst of all states that a name has
std::map<std::string, Judgement> judge_all(const std::vector<Body>& bodies) {
    std::map<std::string, Judgement> all;
    std::set<std::string> keys;
    for (const Body& body : bodies) {
        const std::string what = body.name + (body.state.empty() ? "" : ", " + body.state);
        check(keys.insert(body.key + ", " + body.state).second, "no other body is called \"" + body.key + "\" and has the state \"" + body.state + "\"");
        check(!body.name.empty(), "\"" + body.key + "\" has a name in catalogue/names.cpp");
        check(is_name(body.name), "\"" + body.name + "\" says where one meets it, and what it is, like \"castle/blue-throne\"");
        Built fine, simple, whole;
        body.build(true, fine);
        body.build(false, simple);
        build_whole(body, true, whole);
        fine.gather(), simple.gather(), whole.gather();
        check(fine.faces() > 0 && simple.faces() > 0, "there is something to see of " + what);
        check(simple.faces() <= fine.faces(), what + " has no more faces in the smallest quality");
        const Judgement found = judge(body, whole, fine);
        Judgement& worst = all[body.name];
        for (const Rule& rule : kRuleTable) worst.*rule.number = std::max(worst.*rule.number, found.*rule.number);
    }
    return all;
}

// Not all compilers agree on the last digits of a number, and one pixel more or less counts in small pictures. So what is close to a limit is neither right
// nor wrong.
void test_rules(const std::map<std::string, Judgement>& all) {
    constexpr double kClose = 0.15;
    for (int i = 0; i < kRules; i++) {
        const Rule& rule = kRuleTable[i];
        std::set<std::string> known = words_of(kKnown[i]);
        for (const auto& [name, found] : all) {
            const bool is_known = known.erase(name) > 0;
            const double much = found.*rule.number / rule.most;
            char number[32];
            snprintf(number, sizeof number, " (%.1f)", found.*rule.number);
            check(is_known || much <= 1 + kClose, name + ": " + rule.wrong + number);
            check(!is_known || much > 1 - kClose, name + " is right now. `tools/beyond.py bodies --mended` takes it off known_bodies.h: " + rule.wrong);
        }
        for (const std::string& name : known) check(false, "there is no " + name + " any more, but known_bodies.h has it");
    }
}

int tell(const std::map<std::string, Judgement>& all, int count, char** words) {
    printf("%-32s %7s %7s %7s %7s %7s %7s\n", "", "shows", "open", "hovers", "beside", "smeared", "crowded");
    for (const auto& [name, found] : all) {
        if (count && std::none_of(words, words + count, [&, &name = name](const char* word) { return name.find(word) != std::string::npos; })) continue;
        printf("%-32s %7.1f %7.1f %7.2f %7.2f %7.1f %7.2f\n", name.c_str(), found.shows, found.open, found.hovers, found.beside, found.smeared, found.crowded);
    }
    return 0;
}

}  // namespace

int main(int count, char** words) {
    const std::map<std::string, Judgement> all = judge_all(all_bodies());
    if (count > 1 && !std::strcmp(words[1], "tell")) return tell(all, count - 2, words + 2);
    test_rules(all);
    return result();
}
