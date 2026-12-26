// Linux and macOS have no library for this that is there everywhere. But they have a program: curl or wget. It runs beside ours,
// unseen, and what it loads comes through a pipe. A full pipe makes it wait, and with it the server.
#include <SDL_platform.h>

#if (defined(__linux__) && !defined(__ANDROID__)) || defined(__MACOSX__)

#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/prctl.h>
#endif

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "core/log.h"
#include "system/connection.h"
#include "system/own_program.h"

extern char** environ;

namespace beyond {

namespace {

using Problem = Download::Problem;

// The programs in the order in which they are tried. Those called wget understand different things.
enum Loader { kCurl, kWget, kBusyBoxWget, kOldBusyBoxWget, kLoaders };
constexpr bool is_small(Loader loader) { return loader >= kBusyBoxWget; }

constexpr const char* kPatience = "30";  // seconds without a byte until nobody answers any more. Download itself wants more than that (patience.h)
constexpr int kNotStarted = 127;  // what a child ends with that could not become the other program, or that lacks a library

std::vector<std::string> command_of(Loader loader, const Request& request) {
    const std::string place = std::to_string(request.from);
    const Download::Message& message = request.message;
    if (loader == kCurl) {  // writes what the server says in front of the bytes
        std::vector<std::string> command = {"curl", "--disable", "--silent", "--show-error", "--globoff", "--include", "--location",
                                            "--suppress-connect-headers", "--max-redirs", "8", "--proto-redir", "=https",
                                            "--connect-timeout", "20", "--speed-limit", "1", "--speed-time", kPatience, "--url", request.address};
        if (request.from > 0) command.insert(command.end(), {"--range", place + "-"});
        if (!request.checked) command.push_back("--insecure");
        // By itself it would ask the server first whether it may send more than a little, and wait for the answer.
        if (request.sends()) command.insert(command.end(), {"--user-agent", message.agent, "--header", Request::kKind, "--header", "Expect:", "--data-binary", "@-"});
        if (!message.header.empty()) command.insert(command.end(), {"--header", message.header});
        return command;
    }
    // The others write it among their messages. BusyBox can only begin at 0, and -T for its patience makes some versions crash, so only Download's
    // own ends it. Many of them take any certificate, and not all of them say so. So none ever counts as a proof, and those that look at it need not.
    if (loader == kOldBusyBoxWget) return {"wget", "-S", "-O", "-", request.address};
    if (loader == kBusyBoxWget) return {"wget", "-S", "-O", "-", "--no-check-certificate", request.address};
    std::vector<std::string> command = {"wget", "--no-verbose", "--server-response", "--output-document=-", "--tries=1", "--max-redirect=8",
                                        std::string("--timeout=") + kPatience, "--start-pos=" + place, request.address};
    command.push_back(request.checked ? "--check-certificate" : "--no-check-certificate");  // said in both cases: a player may have settings for it
    if (request.sends()) command.insert(command.end(), {"--user-agent=" + message.agent, std::string("--header=") + Request::kKind, "--post-file=/dev/stdin"});
    if (!message.header.empty()) command.push_back("--header=" + message.header);
    return command;
}

bool say(const std::string& messages, const char* text) { return messages.find(text) != std::string::npos; }

// Whether a loader ended because it is not there or is not the one that was meant.
bool is_missing(int code, const std::string& messages) {
    return code == 126 || code == kNotStarted || code == 2 || say(messages, "unrecognized option") || say(messages, "invalid option");
}

// What an exit code means, and for BusyBox, which has only one, its message.
Problem problem_of(Loader loader, int code, const std::string& messages) {
    if (code == 0) return Problem::kNone;
    if (loader == kCurl) return problem_of_curl(code);
    if (loader == kWget && code == 5) return Problem::kCertificate;
    if (say(messages, "unable to resolve") || say(messages, "bad address")) return Problem::kNoNetwork;
    if (say(messages, "redirections") || say(messages, "server returned error") || code == 8) return Problem::kNotThere;
    return Problem::kNoAnswer;
}

// A program with this name that execvp would find. Empty if there is none.
std::string find_program(const char* name) {
    const char* const places = getenv("PATH");
    std::string_view rest = places ? places : "";
    while (!rest.empty()) {
        const std::string_view place = rest.substr(0, rest.find(':'));
        const std::string path = std::string(place) + "/" + name;
        if (access(path.c_str(), X_OK) == 0) return path;
        rest.remove_prefix(std::min(place.size() + 1, rest.size()));
    }
    return {};
}

// The texts for execvp, which wants pointers that end with nullptr.
std::vector<char*> pointers_to(std::vector<std::string>& texts) {
    std::vector<char*> pointers;
    for (std::string& text : texts) pointers.push_back(text.data());
    pointers.push_back(nullptr);
    return pointers;
}

// The environment of the other program. The game may have been started with libraries of its own, which are not made for that.
std::vector<std::string> environment_for_others(bool with_libraries) {
    std::vector<std::string> variables;
    for (char** one = environ; one && *one; one++) {
        const bool libraries = strncmp(*one, "LD_LIBRARY_PATH=", 16) == 0 || strncmp(*one, "LD_PRELOAD=", 11) == 0;
        if (!libraries || with_libraries) variables.emplace_back(*one);
    }
    return variables;
}

// What the other program reads: this text, or nothing. In a file without a name, because everybody on this computer can read a command line.
int open_input(const std::string& text) {
    if (text.empty()) return ::open("/dev/null", O_RDONLY);
    FILE* const file = tmpfile();
    if (!file) return -1;
    const bool good = fwrite(text.data(), 1, text.size(), file) == text.size() && fflush(file) == 0 && fseek(file, 0, SEEK_SET) == 0;
    const int copy = good ? dup(fileno(file)) : -1;
    fclose(file);
    return copy;
}

// A pipe of which we read one end without ever waiting.
bool open_pipe(int (&ends)[2]) {
    if (pipe(ends) != 0) return false;
    fcntl(ends[0], F_SETFL, O_NONBLOCK);
#if defined(F_SETPIPE_SZ)
    fcntl(ends[1], F_SETPIPE_SZ, 1024 * 1024);  // otherwise 64 KB for each time that somebody looks
#endif
    return true;
}

}  // namespace

struct Download::Connection::System {
    ~System() { end_child(); }

    Request request;
    int attempt = -1;  // two for each loader: without and with the environment's libraries
    pid_t child = 0;
    int code = 0;                   // of its end
    int bytes = -1, messages = -1;  // our ends of its pipes
    bool reads_head = false;        // the bytes begin with what the server says
    std::string head;               // the part of that which is no whole line yet
    std::string line, words;        // of the messages: the last line so far, and all lines that are not the server's
    std::vector<uint8_t> early;     // bytes that came together with the head
    size_t taken = 0;               // of these

    Loader loader() const { return static_cast<Loader>(attempt / 2); }

    bool try_next(Answer& said);
    bool run(std::vector<std::string> command, bool with_libraries);
    void end_child();
    void look_after_child();
    void read_head(Answer& said);
    size_t read_bytes(uint8_t* to, size_t most);
    void read_messages(Answer& said);
};

// Starts the next loader. False if there is none left.
bool Download::Connection::System::try_next(Answer& said) {
    end_child();
    said = {};
    head.clear(), line.clear(), words.clear(), early.clear();
    taken = 0;
    const bool has_libraries = getenv("LD_LIBRARY_PATH") || getenv("LD_PRELOAD");
    attempt += has_libraries || attempt % 2 != 0 ? 1 : 2;
    if (request.sends() && loader() == kCurl && find_program("curl").empty()) attempt = kWget * 2;  // a last message has nobody who would hear of that
    if (attempt >= (request.sends() ? kBusyBoxWget : kLoaders) * 2) return false;  // the small ones can neither send nor prove anything
    reads_head = loader() == kCurl;
    return run(command_of(loader(), request), attempt % 2 == 1);
}

bool Download::Connection::System::run(std::vector<std::string> command, bool with_libraries) {
    std::vector<std::string> variables = environment_for_others(with_libraries);
    const std::vector<char*> arguments = pointers_to(command), environment = pointers_to(variables);
    int out[2] = {-1, -1}, talk[2] = {-1, -1};
    const int nothing = ::open("/dev/null", O_WRONLY), in = open_input(request.message.json);
    const bool good = nothing >= 0 && in >= 0 && open_pipe(out) && open_pipe(talk);
    keep_files_to_ourselves();
    [[maybe_unused]] const pid_t parent = getpid();
    child = good ? fork() : -1;
    if (child == 0) {
        // Nothing here may ask for memory: another thread of ours could have been in the middle of that.
#if defined(__linux__)
        if (!request.message.is_last) {
            prctl(PR_SET_PDEATHSIG, SIGKILL);  // it ends with us, however that happens. Elsewhere its next byte finds no reader
            if (getppid() != parent) _exit(kNotStarted);
        }
#endif
        dup2(in, 0);
        dup2(request.message.is_last ? nothing : out[1], 1);  // a loader that finds nobody who listens gives up
        dup2(request.message.is_last ? nothing : talk[1], 2);
        signal(SIGPIPE, SIG_DFL);
        environ = const_cast<char**>(environment.data());
        execvp(arguments[0], arguments.data());
        _exit(kNotStarted);
    }
    bytes = out[0], messages = talk[0];
    for (const int file : {nothing, in, out[1], talk[1]}) {
        if (file >= 0) ::close(file);
    }
    return child > 0;
}

void Download::Connection::System::end_child() {
    if (child > 0 && !request.message.is_last) {
        kill(child, SIGKILL);
        waitpid(child, nullptr, 0);
    }
    child = 0;
    for (int* const file : {&bytes, &messages}) {
        if (*file >= 0) ::close(*file);
        *file = -1;
    }
}

void Download::Connection::System::look_after_child() {
    int status = 0;
    if (child <= 0 || waitpid(child, &status, WNOHANG) != child) return;
    child = 0;
    code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// What the server says in front of the bytes. An empty line ends it, but more of it follows if it leads to another address.
void Download::Connection::System::read_head(Answer& said) {
    char piece[4096];
    for (ssize_t count; reads_head && (count = ::read(bytes, piece, sizeof piece)) > 0;) {
        head.append(piece, static_cast<size_t>(count));
        for (size_t end; reads_head && (end = head.find('\n')) != head.npos;) {
            const std::string one = head.substr(0, end > 0 && head[end - 1] == '\r' ? end - 1 : end);
            head.erase(0, end + 1);
            if (!one.empty()) said.read_line(one);
            else reads_head = said.status < 200 || (said.status >= 300 && said.status < 400);
        }
        if (!reads_head) early.assign(head.begin(), head.end());
    }
}

size_t Download::Connection::System::read_bytes(uint8_t* to, size_t most) {
    if (reads_head) return 0;
    if (taken < early.size()) {
        const size_t count = std::min(most, early.size() - taken);
        memcpy(to, early.data() + taken, count);
        taken += count;
        return count;
    }
    const ssize_t count = ::read(bytes, to, most);
    return count > 0 ? static_cast<size_t>(count) : 0;
}

// The lines that repeat what the server says begin with a space.
void Download::Connection::System::read_messages(Answer& said) {
    char piece[1024];
    for (ssize_t count; (count = ::read(messages, piece, sizeof piece)) > 0;) {
        for (const char letter : std::string_view(piece, static_cast<size_t>(count))) {
            if (letter != '\n' && letter != '\r') {
                line += letter;
                continue;
            }
            const size_t begin = line.find_first_not_of(' ');
            if (begin != line.npos && begin > 0) said.read_line(std::string_view(line).substr(begin));
            if (begin == 0 && words.size() < 1000) words += (words.empty() ? "" : " | ") + line;
            line.clear();
        }
    }
}

Download::Connection::Connection() : system(std::make_shared<System>()) {}
Download::Connection::~Connection() = default;

// Where the systems have the certificates that everybody trusts. Whoever has others says so in the environment.
static bool has_certificates() {
#if defined(__APPLE__)
    return true;
#else
    for (const char* name : {"CURL_CA_BUNDLE", "SSL_CERT_FILE", "SSL_CERT_DIR"}) {
        if (getenv(name)) return true;
    }
    for (const char* path : {"/etc/ssl/certs", "/etc/ssl/cert.pem", "/etc/ssl/cacert.pem", "/etc/ssl/ca-bundle.pem", "/etc/pki/tls/certs"}) {
        if (access(path, R_OK) == 0) return true;
    }
    return false;
#endif
}

bool can_send() {
    if (!has_certificates()) return false;
    if (!find_program("curl").empty()) return true;
    char real[PATH_MAX];
    const std::string wget = find_program("wget");
    return !wget.empty() && realpath(wget.c_str(), real) && !strstr(real, "busybox") && !strstr(real, "toybox");
}

void Download::Connection::start(const Request& request) {
    system->request = request;
    if (system->try_next(answer)) return;
    ended = true;
    problem = Problem::kNoWay;
}

size_t Download::Connection::read(uint8_t* to, size_t most) {
    System& own = *system;
    if (ended) return 0;
    own.look_after_child();  // first, because nothing can come any more after its end
    own.read_head(answer);
    const size_t count = own.read_bytes(to, most);
    own.read_messages(answer);  // last, because everything that was said before the bytes is there now
    // This one leaves out what comes before `from` by itself if the server does not.
    if (own.loader() == kWget && answer.status == 200) answer.first = own.request.from;
    if (is_small(own.loader())) proven = false;
    if (count > 0 || own.child > 0) return count;

    if (answer.status == 0 && is_missing(own.code, own.words)) {
        if (own.try_next(answer)) return 0;
        problem = Problem::kNoWay;
    } else {
        problem = problem_of(own.loader(), own.code, own.words);
        if (problem != Problem::kNone) log_line("%s", own.words.c_str());
    }
    ended = true;
    return 0;
}

}  // namespace beyond

#endif
