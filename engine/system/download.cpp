#include "system/download.h"

#include <algorithm>
#include <charconv>

#include "core/log.h"
#include "system/clock.h"
#include "system/connection.h"

namespace beyond {

namespace {

bool begins_with(std::string_view text, std::string_view beginning) { return text.substr(0, beginning.size()) == beginning; }

// The number at the beginning of a text, 0 if there is none.
uint64_t number_in(std::string_view text) {
    text.remove_prefix(std::min(text.find_first_not_of(' '), text.size()));
    uint64_t number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

// The value of a line if it has this name, whatever the case of its letters.
bool has_name(std::string_view line, std::string_view name, std::string_view& value) {
    if (line.size() <= name.size() || line[name.size()] != ':') return false;
    const auto small = [](char letter) { return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + 32) : letter; };
    if (!std::equal(name.begin(), name.end(), line.begin(), [&](char wanted, char letter) { return wanted == small(letter); })) return false;
    value = line.substr(name.size() + 1);
    value.remove_prefix(std::min(value.find_first_not_of(' '), value.size()));
    return true;
}

}  // namespace

bool can_be_loaded(const std::string& address) {
    if (begins_with(address, "https://")) return true;
    if (!begins_with(address, "http://")) return false;
    const std::string_view rest = std::string_view(address).substr(7);
    const std::string_view server = rest.substr(0, rest.find_first_of("/?#"));
    const std::string_view name = server.substr(0, server.find(':'));
    return (name == "localhost" || name == "127.0.0.1") && server.find('@') == server.npos;  // before an @ stands a user, not a server
}

#if defined(BEYOND_OFFLINE)
// No network backend is linked. Even an explicit request fails before opening a connection.
Download::Connection::Connection() = default;
Download::Connection::~Connection() = default;
void Download::Connection::start(const Request&) {
    ended = true;
    problem = Problem::kNoWay;
}
size_t Download::Connection::read(uint8_t*, size_t) { return 0; }
#endif

#if defined(BEYOND_XBOX) || defined(BEYOND_OFFLINE)
bool can_send() { return false; }
#elif !((defined(__linux__) && !defined(__ANDROID__)) || defined(__MACOSX__))
bool can_send() { return true; }
#endif

// --- What the server says -----------------------------------------------------------------------------------------------------------

void Answer::read_line(std::string_view line) {
    std::string_view value;
    if (begins_with(line, "HTTP/")) {
        const bool left = leaves_https;
        *this = {};
        leaves_https = left;
        status = static_cast<int>(number_in(line.substr(std::min(line.find(' '), line.size()))));
    } else if (has_name(line, "content-length", value)) {
        read_length(value);
    } else if (has_name(line, "content-range", value)) {
        read_range(value);
    } else if (status >= 300 && status < 400 && has_name(line, "location", value) && begins_with(value, "http://")) {
        leaves_https = true;
    }
}

void Answer::read_length(std::string_view length) {
    if (status != 206) size = number_in(length);
}

// "bytes 100-199/200", or a * instead of the 200.
void Answer::read_range(std::string_view range) {
    if (status != 206 || !begins_with(range, "bytes ")) return;
    first = number_in(range.substr(6));
    size = number_in(range.substr(std::min(range.find('/'), range.size() - 1) + 1));
}

Download::Problem problem_of_curl(int code) {
    using Problem = Download::Problem;
    switch (code) {
        case 0: return Problem::kNone;
        case 5: case 6: return Problem::kNoNetwork;
        case 7: case 28: case 35: case 52: return Problem::kNoAnswer;
        case 1: case 3: case 47: return Problem::kNotThere;
        case 51: case 58: case 60: case 77: case 83: case 91: return Problem::kCertificate;
        default: return Problem::kBrokenOff;
    }
}

// --- The download -------------------------------------------------------------------------------------------------------------------

Download::Download() = default;
Download::~Download() = default;

void Download::start(const std::string& address, uint64_t from, Proof proof) { begin({address, from, proof == Proof::kCertificate, {}}); }
void Download::send(const std::string& address, const Message& message) { begin({address, 0, true, message}); }

void Download::begin(const Request& request) {
    stop();
    from_ = request.from;
    at_ = size_ = 0;
    status_ = 0;
    answered_ = false;
    problem_ = Problem::kNone;
    if (!can_be_loaded(request.address)) {
        log_line("%s is not loaded, because it is not https", request.address.c_str());
        problem_ = Problem::kNotThere;
        return;
    }
    running_ = true;
    patience_.begin(Clock::now());
    connection_ = std::make_unique<Connection>();
    connection_->proven = request.checked;
    connection_->start(request);
}

void Download::stop() {
    running_ = false;
    connection_.reset();
}

bool Download::proven() const { return connection_ && connection_->proven; }

void Download::end(Problem problem) {
    problem_ = problem;
    running_ = false;
}

// Whether what comes is a part of the file.
bool Download::check_answer() {
    const Answer& answer = connection_->answer;
    status_ = answer.status;
    if ((answer.status == 200 || answer.status == 206) && answer.first <= from_ && !answer.leaves_https) {
        answered_ = true;
        at_ = answer.first;
        size_ = answer.size;
        return true;
    }
    if (answer.leaves_https) log_line("the server leads away from https");
    else log_line("the server answers with %d", answer.status);
    end(Problem::kNotThere);
    return false;
}

Bytes Download::take(size_t most) {
    constexpr int kPieces = 32;  // that one call leaves out at most, so that it never takes long
    piece_.resize(most);
    for (int i = 0; running_ && i < kPieces; i++) {
        const size_t count = connection_->read(piece_.data(), most);
        const bool said = connection_->answer.status != 0 && (count > 0 || connection_->ended);
        if (said && !answered_ && !check_answer()) break;
        const size_t known = static_cast<size_t>(std::min<uint64_t>(count, from_ > at_ ? from_ - at_ : 0));
        at_ += count;
        if (connection_->ended) {
            Problem problem = connection_->problem;
            if (!answered_ && (problem == Problem::kNone || problem == Problem::kBrokenOff)) problem = Problem::kNoAnswer;
            if (answered_ && (problem == Problem::kNoAnswer || (problem == Problem::kNone && at_ < size_))) problem = Problem::kBrokenOff;
            end(problem);
        } else if (!patience_.lasts(count, Clock::now())) {
            log_line("nobody waits any longer for this server, it sends next to nothing");
            connection_.reset();
            end(answered_ ? Problem::kBrokenOff : Problem::kNoAnswer);
        }
        if (known < count) return {piece_.data() + known, count - known};
        if (count == 0) break;
    }
    return {};
}

}  // namespace beyond
