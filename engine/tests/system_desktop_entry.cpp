// Entries in the list of apps of a Linux desktop: what they say, and the paths that they can name (system/desktop_entry.h).
#include "system/desktop_entry.h"

#include "tests/system_checks.h"

using namespace beyond;

namespace {

std::string joined(const std::vector<std::string>& words) {
    std::string text;
    for (const std::string& word : words) text += "<" + word + ">";
    return text;
}

// How others write what they start, and what is meant.
void check_command(const std::string& exec, const std::string& words) {
    check_same(joined(DesktopEntry("[Desktop Entry]\nExec=" + exec + "\n").command()), words, "the words of " + exec);
}

// A path that we write, as it stands in the file then, and as it is read again.
void check_path(const std::string& path, const std::string& exec, const std::string& try_exec) {
    DesktopEntry entry("[Desktop Entry]\nExec=AppRun\n");
    check(DesktopEntry::can_start(path), "an entry can start " + path);
    entry.start(path);
    check_same(entry.text(), "[Desktop Entry]\nExec=" + exec + "\nTryExec=" + try_exec + "\n", "the entry that starts " + path);
    check_same(joined(entry.command()), "<" + path + ">", "what that starts");
    check_same(entry.get("TryExec"), path, "the file that has to be there");
}

}  // namespace

int main() {
    const std::string text = "# a remark, Exec=no\n\n[Desktop Entry]\nName=One\nName[de]=Eins\nExec = one  \r\nComment=a\\sb\\nc\\\\d\\e\nHidden=true\nNoDisplay=false\n\n"
                             "[Desktop Action new]\nName=Two\nExec=two\nIcon=two\n";
    DesktopEntry entry(text);
    check_same(entry.get("Name"), "One", "a value");
    check_same(entry.get("Name[de]"), "Eins", "one in a language");
    check_same(entry.get("Exec"), "one", "one with spaces around it");
    check_same(entry.get("Comment"), "a b\nc\\d\\e", "one with letters that stand for others");
    check_same(entry.get("Icon"), "", "one of an action is none of the app");
    check(entry.is("Hidden") && !entry.is("NoDisplay") && !entry.is("Terminal"), "yes, no, and nothing");
    entry.set("Name", "Three");
    entry.set("Icon", " a\tb ");
    check_same(entry.text(), "# a remark, Exec=no\n\n[Desktop Entry]\nName=Three\nName[de]=Eins\nExec = one  \r\nComment=a\\sb\\nc\\\\d\\e\nHidden=true\nNoDisplay=false\n\n"
                             "Icon=\\sa\\tb\\s\n[Desktop Action new]\nName=Two\nExec=two\nIcon=two\n", "everything else stays when two values are written");
    check_same(entry.get("Icon"), " a\tb ", "and is read again as it was meant");
    DesktopEntry open_end("[Desktop Entry]\nName=One");
    open_end.set("Name", "Two");
    open_end.set("Icon", "one");
    check_same(open_end.text(), "[Desktop Entry]\nName=Two\nIcon=one\n", "one without an end of its last line");
    for (const char* const nothing : {"", "\n", "=", "[", "[Desktop Entry]", "Name=One", "[Something]\nName=One\n"}) {
        check(DesktopEntry(nothing).get("Name").empty() && DesktopEntry(nothing).command().empty(), std::string("nothing in \"") + nothing + "\"");
    }

    check_command("one", "<one>");
    check_command("  one   two\\tthree ", "<one><two><three>");
    check_command("\"/a b/one\" %U", "</a b/one><%U>");
    check_command("env A=1 \"B=2 3\" /one --window", "<env><A=1><B=2 3></one><--window>");
    check_command("\"/a\\\\\\\\b\\\\$c\\\\\"d\\\\`e\"", "</a\\b$c\"d`e>");  // as the specification wants it: \\\\ is one backslash
    check_command("/a\\\\ b '/c \"d' \"\"", "</a b></c \"d><>");             // as a shell has it, which many desktops also read
    check_command("/100%% \"50%%\"", "</100%><50%>");
    check_command("\"/one", "</one>");
    check_command("/one\\\\", "</one\\>");

    check_path("/home/one/Game.AppImage", "\"/home/one/Game.AppImage\"", "/home/one/Game.AppImage");
    const std::string plain = "/a b/\xc3\xa4\xf0\x9f\x90\x89 'c' (1) & more;#~*?<>|";
    check_path(plain, "\"" + plain + "\"", plain);
    check_path("/a\"b`c$d\\e", "\"/a\\\\\"b\\\\`c\\\\$d\\\\\\\\e\"", "/a\"b`c$d\\\\e");
    check_path("/\\n/at its end ", "\"/\\\\\\\\n/at its end \"", "/\\\\n/at its end\\s");
    for (const char* const path : {"", "one", "./one", "/50%", "/a=b", "/a\nb", "/a\tb", "/a\x7f", "/latin-\xe4", "/cut-\xf0\x9f"}) {
        check(!DesktopEntry::can_start(path), std::string("no entry can start \"") + path + "\"");
    }
    return result();
}
