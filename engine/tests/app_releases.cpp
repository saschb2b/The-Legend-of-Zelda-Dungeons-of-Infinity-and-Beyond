// The list of releases: which of them count, what is taken from them, and their notes in the letters that the game has.
//
//     test_app_releases             all checks
//     test_app_releases LIST 2.2.1  the notes since this version, out of a real answer of GitHub
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "app/plain_text.h"
#include "app/releases.h"
#include "system/real_files.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

void check_text(const std::string& markdown, const std::string& wanted) { check_same(plain_text(markdown), wanted, "the text of " + markdown); }

void check_texts() {
    check_text("", "");
    check_text("Plain words.\n", "Plain words.");
    check_text("### What's changed\n\n- One\n- Two\n  * Three\n+ Four\n12. Five\n3) Six", "### What's changed\n\n- One\n- Two\n- Three\n- Four\n- Five\n- Six");
    check_text("# One\n## Two\n### Three\n###### Six\n####### Seven", "## One\n## Two\n### Three\n### Six\n####### Seven");
    check_text("<h2 align=\"center\">A title</h2>\n<h4>Small</h4>\n<hr>\n<h7>", "## A title\n### Small");
    check_text("<details markdown>\n<summary><b>Menus</b> (2)</summary>\n\n- One\n\n</details>\nText", "### Menus (2)\n\n- One\n\nText");
    check_text("## Closed ##\r\nLine\r\n\r\n\r\n\r\nNext", "## Closed\nLine\n\nNext");
    check_text("> A quote\n> > in a quote\n- [x] done\n- [ ] open", "A quote\nin a quote\n- done\n- open");
    check_text("## ![A badge](https://a.b)\n- ![Another](https://a.b)\n- One<br>and more", "- One\nand more");
    check_text("- 3 hearts\n-5 degrees\n1.5 seconds\n#5 is fixed\n2026. A year", "- 3 hearts\n-5 degrees\n1.5 seconds\n#5 is fixed\n2026. A year");
    check_text("[Play](https://a.b/c) or [choose (one)](https://a.b/c_(d)#e).", "Play or choose (one).");
    check_text("[text][name], [WIP] and a [bracket", "text, [WIP] and a [bracket");
    check_text("Before\n\n![A picture](https://a.b/c.png)\n\nAfter ![x][y] it", "Before\n\nAfter it");
    check_text("[![A badge](https://a.b/c.svg)](https://a.b) stays away", "stays away");
    check_text("**Options \u2192 About \u2192 Updates** and *this* or ***that*** and __those__", "Options -> About -> Updates and this or that and those");
    check_text("snake_case_name, _slanted_, 2 * 3 * 4, 5*6, ~~gone~~ and ~5", "snake_case_name, slanted, 2 * 3 * 4, 5*6, gone and ~5");
    check_text("`code *stays* [as](it) is` and ``a ` b``", "code *stays* [as](it) is and a ` b");
    check_text("```\n# no heading\n  - no list\n```\nText", "# no heading\n- no list\nText");
    check_text("One\n\n---\n\nTwo\n===\n***\nThree", "One\n\nTwo\nThree");
    check_text("| A | B |\n| --- | :-: |\n| 1 | 2 |", "| A | B |\n| 1 | 2 |");
    check_text("<table>\n<tr>\n<td><a href=\"x\"><img src=\"y\" width=\"640\"></a></td>\n<td>v1.8.0</td>\n</tr>\n</table>\nText<br>more", "v1.8.0\nText\nmore");
    check_text("<https://a.b/c> 3 < 5 &amp; 7 > 6 &lt;b&gt; &unknown;", "https://a.b/c 3 < 5 & 7 > 6 <b> &unknown;");
    check_text("Seen <!-- not\nseen --> again <!-- and never", "Seen again");
    check_text("\\*no stars\\* \\# \\q", "*no stars* # \\q");
    check_text("\u201CQuotes\u201D \u2018and\u2019 \u2013 dashes \u2014 dots\u2026 5\u00D76 A\u00A0\u00B7\u00A0B", "\"Quotes\" 'and' - dashes - dots... 5\u00D76 A - B");
    check_text("Jos\u00E9, \u00C5sa, stra\u00DFe \U0001F389 party \xFF\xC3", "Jos\u00E9, \u00C5sa, stra\u00DFe party");
    check_text("\u2022 One\n\u2022 Two", "- One\n- Two");
    const std::string brackets(100000, '[');
    check_text(brackets, brackets);
    check(plain_text(std::string(1999, '[')).size() == 1999, "many brackets in a line");
    for (int c = 0; c < 256; c++) {
        for (const char d : plain_text(std::string("a") + static_cast<char>(c) + "b" + static_cast<char>(c))) {
            check((d >= ' ' && d <= '~') || d == '\n', "only letters that are there, after " + std::to_string(c));
        }
    }
}

void check_versions() {
    Version version = {};
    check(read_version("2.3.0", version) && version == Version{2, 3, 0}, "2.3.0");
    check(read_version("10.0.123", version) && version == Version{10, 0, 123} && text_of(version) == "10.0.123", "10.0.123");
    for (const char* text : {"", "dev", "2", "2.3", "2.3.", "2.3.0.1", "2.3.0-beta", " 2.3.0", "2.3.0 ", "v2.3.0", "2..0", "02.3.0", "2.3.00", "2.3.9999999999", "-1.2.3", "2.3.0-",
                             "2.3.0-beta.", "2.3.0-beta.x", "2.3.0-beta.1.2", "2.3.0-beta.1 ", "2.3.0-beta.01", "2.3.0-beta.-1", "2.3.0-beta1", "2.3.0beta.1", "2.3.0-beta.1-rc.1",
                             "2.3.0-Beta.1", "2.3.0-alpha.1", "2.3.0-rc", "2.3.0-rc1", "2.3.0-rc.1+5", "2.3-rc.1", "beta.1"}) {
        check(!read_version(text, version), std::string("no version: ") + text);
    }
    const char* const by_age[] = {"2.8.0", "2.9.9", "2.10.0", "2.99.99", "3.0.0-beta.1", "3.0.0-beta.2", "3.0.0-beta.10", "3.0.0-rc.1", "3.0.0-rc.2", "3.0.0", "3.0.1-beta.1", "3.0.1", "3.1.0-rc.1"};
    Version before = {};
    for (const std::string text : by_age) {
        check(read_version(text, version) && version > before, text + " is newer than " + text_of(before));
        check_same(text_of(version), text, "the same text again");
        check(is_preview(version) == (text.find('-') != text.npos), text + ": whether it has a stage");
        before = version;
    }
}

const std::string kSum = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

std::string file(const std::string& name, const std::string& more = {}, const std::string& digest = "\"sha256:" + kSum + "\"") {
    return R"({"name":")" + name + R"(","state":"uploaded","size":1234,"digest":)" + digest + R"(,"uploader":{"login":"x","id":1},"browser_download_url":"https://a.b/)" +
           name + "\"" + more + "}";
}

std::string release(const std::string& tag, const std::string& body, const std::string& files, const std::string& more = {}) {
    return R"({"tag_name":")" + tag + R"(","draft":false,"prerelease":false,"html_url":"https://a.b/)" + tag + R"(","body":)" + body + R"(,"assets":[)" + files + "]" + more + "}";
}

void check_lists() {
    std::vector<Release> releases;
    const std::string list = "[" + release("v2.4.0", "\"Four\"", file("one.zip") + "," + file("two.zip", R"(,"state":"starter")")) + "," +
                             release("v2.10.0", R"("## Ten\n\n- A \"quote\" \u2013 and a dash")", file("one.zip")) + "," +
                             release("v2.5.0", "null", file("old.zip", {}, "null") + "," + file("md5.zip", {}, "\"md5:12\"")) + "," +
                             release("v3.0.0-beta", "\"No\"", file("one.zip")) + "," + release("nightly", "\"No\"", file("one.zip")) + "," + release("4.0.0", "\"No\"", "") +
                             R"(, {"tag_name":"v9.0.0","draft":true}, 5, null, [], {}, {"tag_name":7}, {"tag_name":"v2.3.0","assets":7,"body":[]}])";
    check(read_releases(list, releases), "a list with odd entries");
    check_same<size_t>(releases.size(), 4, "releases that count");
    if (releases.size() != 4) return;
    check(releases[0].version == Version{2, 10, 0} && releases[1].version == Version{2, 5, 0} && releases[2].version == Version{2, 4, 0} &&
              releases[3].version == Version{2, 3, 0}, "the newest first");
    const ReleaseFile* const one = releases[0].find("one.zip");
    check(one && one->address == "https://a.b/one.zip" && one->size == 1234 && one->checksum == kSum, "a file");
    check(!releases[0].find("two.zip") && releases[1].files.empty(), "files without a checksum do not count");
    check(releases[2].files.size() == 2 || releases[2].files.size() == 1, "a name that comes twice");
    check(releases[0].page == "https://a.b/v2.10.0", "the page");

    const Version old = {2, 4, 0};
    check_same(notes_between(releases, &old, {2, 10, 0}), "# 2.10.0\n## Ten\n\n- A \"quote\" - and a dash", "the notes since 2.4.0");
    check_same(notes_between(releases, &old, {2, 5, 0}), "", "2.5.0 says nothing");
    check_same(notes_between(releases, nullptr, {2, 4, 0}), "# 2.4.0\nFour", "without a number");
    check_same(notes_between(releases, &old, {2, 4, 0}), "", "nothing new");
    releases[1].notes.clear();
    for (int i = 0; i < 9000; i++) releases[1].notes += "- A line with a number\n";
    const std::string notes = notes_between(releases, &old, {2, 10, 0});
    const std::string_view line = "\n- A line with a number";
    check(notes.size() <= 60000 && notes.size() > 59900 && notes.substr(notes.size() - line.size()) == line, "long notes end with a whole line");

    for (const char* wrong : {"", "{}", "null", "[", "<html>Please log in</html>", R"({"message":"API rate limit exceeded"})", "[1,2", "7"}) {
        check(!read_releases(wrong, releases) && releases.empty(), std::string("no list: ") + wrong);
    }
    check(read_releases("[]", releases) && releases.empty(), "an empty list");
}

// Betas, a release that only GitHub calls a pre-release, and the others. They come in the order of their days.
void check_previews() {
    std::vector<Release> releases;
    const std::string called = R"(,"prerelease":true})";
    const std::string list = "[" + release("v2.8.1", "\"A repair\"", "") + "," + release("v3.0.0", "\"All\"", "") + "," + release("v3.0.0-rc.1", "\"One\"", "") + "," +
                             release("v3.0.0-beta.10", "\"Ten\"", "") + "," + release("v3.0.0-beta.9", "\"Nine\"", "") + "," +
                             R"({"tag_name":"v2.9.0","body":"Called so")" + called + "," + release("v2.8.0", "\"Old\"", "") + "]";
    check(read_releases(list, releases) && releases.size() == 7, "all of them");
    if (releases.size() != 7) return;
    std::string order;
    for (const Release& one : releases) order += text_of(one.version) + (one.preview ? "* " : " ");
    check_same(order, "3.0.0 3.0.0-rc.1* 3.0.0-beta.10* 3.0.0-beta.9* 2.9.0* 2.8.1 2.8.0 ", "which are previews");

    const auto notes = [&releases](const char* installed, const char* available) {
        Version from = {}, to = {};
        const bool known = read_version(installed, from);
        read_version(available, to);
        return notes_between(releases, known ? &from : nullptr, to);
    };
    check_same(notes("2.8.0", "3.0.0"), "# 3.0.0\nAll\n\n# 2.8.1\nA repair", "who plays no preview reads nothing of them");
    check_same(notes("dev", "3.0.0"), "# 3.0.0\nAll", "without a number");
    check_same(notes("3.0.0-beta.9", "3.0.0"), "# 3.0.0\nAll\n\n# 3.0.0-rc.1\nOne\n\n# 3.0.0-beta.10\nTen", "from a beta to the release");
    check_same(notes("3.0.0-beta.9", "3.0.0-beta.10"), "# 3.0.0-beta.10\nTen", "from a beta to the next");
    check_same(notes("2.8.1-beta.1", "2.9.0"), "# 2.9.0\nCalled so\n\n# 2.8.1\nA repair", "what only GitHub calls so");
}

int show(const std::string& path, const std::string& installed) {
    std::vector<Release> releases;
    Version version = {};
    std::vector<uint8_t> list;
    if (!read_file(path, list) || !read_releases({reinterpret_cast<const char*>(list.data()), list.size()}, releases) || releases.empty()) return 1;
    const bool known = read_version(installed, version);
    printf("%s\n", notes_between(releases, known ? &version : nullptr, releases[0].version).c_str());
    return 0;
}

}  // namespace

int main(int count, char** arguments) {
    if (count == 3) return show(arguments[1], arguments[2]);
    check_texts();
    check_versions();
    check_lists();
    check_previews();
    return result();
}
