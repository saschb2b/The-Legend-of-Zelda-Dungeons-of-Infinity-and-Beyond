// What the log keeps to itself: core/log.h.
#include "core/log.h"

#include <cstdio>
#include <string>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

void check_home() {
    const auto is = [](const char* text, const char* home, const char* should_be, const char* what) {
        check_same(without_home(text, home), should_be, what);
    };
    is("in /home/link/.local/share/beyond", "/home/link", "in ~/.local/share/beyond", "the home folder");
    is("in /run/media/link/STICK/beyond", "/home/link", "in /run/media/~/STICK/beyond", "a stick");
    is("/media/link: Permission denied, \"/media/link\", /media/link", "/home/link", "/media/~: Permission denied, \"/media/~\", /media/~", "the end of a path");
    is("/home/link", "/home/link/", "~", "nothing else");
    is("C:\\Users\\Link\\AppData C:\\Users\\Link\\x", "C:\\Users\\Link", "~\\AppData ~\\x", "Windows");
    is("c:\\users\\LINK/log.txt, D:/Link/x", "C:\\Users\\Link", "~/log.txt, D:/~/x", "Windows, written in another way");
    is("/home/linked/x /home/zelda-link/x link", "/home/link", "/home/linked/x /home/zelda-link/x link", "others, and a word that is no path");
    is("/home/link.old, /media/link_2, /mnt/home/link/x", "/home/link", "~.old, /media/~_2, /mnt/home/~/x", "names that begin so, and a copy");
    is("in /roms/ports", "", "in /roms/ports", "nobody has one");
    is("in /roms/ports", "/", "in /roms/ports", "the top of all");
}

void check_lines() {
    FILE* const file = tmpfile();
    check(file != nullptr, "a file for the log");
    if (!file) return;
    const std::string home = "/home/link", path = "/home/link/" + std::string(2000, 'x');
    log_file() = file;
    log_line("%s is not there", path.c_str());
    log_home() = &home;
    log_line("%s is not there: %d", path.c_str(), 5);
    log_line("/media/link/x");
    log_line("%s", std::string(499, 'y').c_str());
    log_line("%s", std::string(500, 'z').c_str());
    log_home() = nullptr;
    log_file() = nullptr;
    rewind(file);
    std::string said(10000, 0);
    said.resize(fread(said.data(), 1, said.size(), file));
    fclose(file);
    const std::string short_lines = "/media/~/x\n" + std::string(499, 'y') + "\n" + std::string(500, 'z') + "\n";
    check_same(said, path + " is not there\n~" + path.substr(home.size()) + " is not there: 5\n" + short_lines, "what stands in the log");
}

}  // namespace

int main() {
    check_home();
    check_lines();
    return result();
}
