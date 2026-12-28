#include "language/po_file.h"

#include <algorithm>
#include <charconv>

namespace beyond {

namespace {

bool begins(std::string_view text, std::string_view with) { return text.substr(0, with.size()) == with; }

std::string_view trim(std::string_view text) {
    constexpr std::string_view kSpaces = " \t\r";
    const size_t first = text.find_first_not_of(kSpaces);
    return first == std::string_view::npos ? std::string_view() : text.substr(first, text.find_last_not_of(kSpaces) + 1 - first);
}

// Puts the text between two " behind `to`. False if it is none.
bool add_quoted(std::string& to, std::string_view quoted) {
    if (quoted.size() < 2 || quoted.front() != '"' || quoted.back() != '"') return false;
    quoted = quoted.substr(1, quoted.size() - 2);
    for (size_t at = 0; at < quoted.size(); at++) {
        const char sign = quoted[at];
        if (sign == '"') return false;
        if (sign != '\\') {
            to += sign;
            continue;
        }
        if (++at == quoted.size()) return false;
        switch (quoted[at]) {
            case 'n': to += '\n'; break;
            case 't': to += '\t'; break;
            case '"': case '\\': to += quoted[at]; break;
            default: to += '\\', to += quoted[at];
        }
    }
    return true;
}

// The entries one after the other, as the lines come.
class Reading {
public:
    Reading(PoFile& file, std::vector<std::string>& troubles) : file_(file), troubles_(troubles) {}

    void line(std::string_view line, int number) {
        number_ = number;
        line = trim(line);
        if (line.empty()) return;
        if (line.front() == '#') {  // remarks stand before the entry that they belong to
            if (has_text_) close();
            return;
        }
        if (line.front() == '"') {
            if (!field_ || !add_quoted(*field_, line)) wrong("this text belongs to nothing or does not end");
            return;
        }
        const size_t end = std::min(line.find_first_of(" \t\""), line.size());
        open(line.substr(0, end));
        if (!field_ || !add_quoted(*field_, trim(line.substr(end)))) wrong("expected msgctxt, msgid or msgstr and a text between two \"");
    }

    void close() {
        if (has_text_ && has_key_) file_.entries.push_back(std::move(entry_));
        else if (has_text_ && file_.entries.empty() && file_.header.empty()) file_.header = entry_.texts.front();
        else if (has_text_) troubles_.push_back(std::to_string(entry_.line) + ": a text without its key, msgctxt");
        entry_ = {};
        source_.clear();
        field_ = nullptr;
        has_key_ = has_text_ = false;
    }

private:
    void wrong(const char* why) {
        troubles_.push_back(std::to_string(number_) + ": " + why);
        ignored_.clear();
        field_ = &ignored_;
    }

    void open(std::string_view name) {
        field_ = nullptr;
        if (name == "msgctxt" || (name == "msgid" && has_text_)) close();
        if (entry_.line == 0) entry_.line = number_;
        if (name == "msgctxt") {
            has_key_ = true;
            field_ = &entry_.key;
        } else if (name == "msgid") {
            field_ = &source_;
        } else if (name == "msgid_plural") {
            ignored_.clear();
            field_ = &ignored_;
        } else if (begins(name, "msgstr")) {
            size_t form = 0;
            name.remove_prefix(6);
            constexpr size_t kMostForms = 8;
            if (!name.empty()) {
                const auto read = std::from_chars(name.data() + 1, name.data() + name.size(), form);
                if (name.front() != '[' || read.ec != std::errc() || form >= kMostForms) return;
            }
            if (entry_.texts.size() <= form) entry_.texts.resize(form + 1);
            has_text_ = true;
            field_ = &entry_.texts[form];
        }
    }

    PoFile& file_;
    std::vector<std::string>& troubles_;
    PoFile::Entry entry_;
    std::string source_, ignored_;  // which this program does not need
    std::string* field_ = nullptr;  // that lines with only a text belong to
    bool has_key_ = false, has_text_ = false;
    int number_ = 0;
};

}  // namespace

PoFile PoFile::read(std::string_view text, std::vector<std::string>& troubles) {
    PoFile file;
    Reading reading(file, troubles);
    if (begins(text, "\xEF\xBB\xBF")) text.remove_prefix(3);  // some editors put a mark before the first line
    for (int number = 1; !text.empty(); number++) {
        const std::string_view line = text.substr(0, text.find('\n'));
        text.remove_prefix(std::min(line.size() + 1, text.size()));
        reading.line(line, number);
    }
    reading.close();
    return file;
}

std::string_view PoFile::field(std::string_view name) const {
    for (std::string_view rest = header; !rest.empty();) {
        const std::string_view line = rest.substr(0, rest.find('\n'));
        rest.remove_prefix(std::min(line.size() + 1, rest.size()));
        if (begins(line, name) && line.size() > name.size() && line[name.size()] == ':') return trim(line.substr(name.size() + 1));
    }
    return {};
}

}  // namespace beyond
