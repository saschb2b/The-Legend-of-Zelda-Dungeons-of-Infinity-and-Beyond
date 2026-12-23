#include "library/ini.h"

#include <algorithm>

#include "core/format.h"
#include "core/log.h"
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

static std::string_view trimmed(std::string_view text) {
    const size_t first = text.find_first_not_of(" \t\r");
    return first == text.npos ? std::string_view() : text.substr(first, text.find_last_not_of(" \t\r") + 1 - first);
}

void Ini::read(std::string_view text) {
    before_.clear();
    sections_.clear();
    changed_ = false;
    std::vector<Line>* lines = &before_;
    if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);  // some editors begin a file with this mark
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view whole = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (!whole.empty() && whole.back() == '\r') whole.remove_suffix(1);

        const std::string_view line = trimmed(whole);
        const size_t equals = line.find('='), bracket = line.rfind(']');
        if (!line.empty() && line.front() == '[' && bracket != line.npos) {
            sections_.push_back({std::string(line.substr(1, bracket - 1)), std::string(whole), {}});
            lines = &sections_.back().lines;
        } else if (line.empty() || line.front() == '#' || line.front() == ';' || equals == line.npos) {
            lines->push_back({std::string(whole), {}, {}});
        } else {
            std::string_view value = trimmed(line.substr(equals + 1));
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"') value = value.substr(1, value.size() - 2);
            lines->push_back({std::string(whole), std::string(trimmed(line.substr(0, equals))), std::string(value)});
        }
    }
}

std::string Ini::text() const {
    std::string text;
    const auto add = [&text](const std::string& line) { text += line, text += "\r\n"; };
    for (const Line& line : before_) add(line.text);
    for (const Section& section : sections_) {
        add(section.title);
        for (const Line& line : section.lines) add(line.text);
    }
    return text;
}

const Ini::Section* Ini::find_section(std::string_view name) const {
    for (const Section& section : sections_) {
        if (section.name == name) return &section;
    }
    return nullptr;
}

const Ini::Line* Ini::Section::find(std::string_view key) const {
    for (const Line& line : lines) {
        if (!key.empty() && line.key == key) return &line;
    }
    return nullptr;
}

const std::string* Ini::find(std::string_view section, std::string_view key) const {
    const Section* const in = find_section(section);
    const Line* const line = in ? in->find(key) : nullptr;
    return line ? &line->value : nullptr;
}

void Ini::set(std::string_view section, std::string_view key, std::string_view value) {
    Section* in = find_section(section);
    if (!in) {
        const std::string name(section);
        sections_.push_back({name, "[" + name + "]", {}});
        in = &sections_.back();
        changed_ = true;
    }
    Line* line = in->find(key);
    if (line && line->value == value) return;
    if (!line) {
        // Remarks and empty lines at the end of a section usually belong to the next one.
        const auto last = std::find_if(in->lines.rbegin(), in->lines.rend(), [](const Line& other) { return !other.key.empty(); });
        line = &*in->lines.insert(last.base(), {{}, std::string(key), {}});
    }
    line->value = value;
    line->text = line->key + "=\"" + line->value + "\"";
    changed_ = true;
}

void Ini::remove(std::string_view section, std::string_view key) {
    Section* const in = find_section(section);
    const Line* const line = in ? in->find(key) : nullptr;
    if (!line) return;
    in->lines.erase(in->lines.begin() + (line - in->lines.data()));
    changed_ = true;
}

void Ini::remove_section(std::string_view section) {
    const Section* const found = find_section(section);
    if (!found) return;
    sections_.erase(sections_.begin() + (found - sections_.data()));
    changed_ = true;
}

// --- What scripts do with them ---------------------------------------------------------------------------------------

namespace {

// The ini that is open. Without one the script gets an error and works on an empty one.
Ini& ini(Call& call) {
    Data& data = call.engine().data;
    if (!data.ini_is_open) call.fail("no ini file is open");
    return data.ini;
}

// The file is only written if something is different. Gives the whole text.
Value ini_close(Call& call) {
    Data& data = call.engine().data;
    if (!data.ini_is_open) return "";
    const std::string text = data.ini.text();
    std::string error;
    if (data.ini.changed() && !call.engine().files.write(data.ini_name, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error)) {
        log_line("%s cannot be written: %s", data.ini_name.c_str(), error.c_str());
    }
    data.ini = Ini();
    data.ini_is_open = false;
    return text;
}
// A file that is not there is an empty one. One that is still open gets closed.
Value ini_open(Call& call) {
    ini_close(call);
    Data& data = call.engine().data;
    std::vector<uint8_t> contents;
    if (call.engine().files.read(call.text(0), contents)) data.ini.read({reinterpret_cast<const char*>(contents.data()), contents.size()});
    data.ini_name = call.text(0).view();
    data.ini_is_open = true;
    return {};
}

Value ini_section_exists(Call& call) { return ini(call).has_section(call.text(0)) ? 1 : 0; }
Value ini_key_exists(Call& call) { return ini(call).find(call.text(0), call.text(1)) ? 1 : 0; }
Value ini_read_string(Call& call) {
    const std::string* const value = ini(call).find(call.text(0), call.text(1));
    return value ? Value(*value) : Value(call.text(2).view());
}
// A value that is no number counts as 0, the third argument is only for a key that is not there.
Value ini_read_real(Call& call) {
    const std::string* const value = ini(call).find(call.text(0), call.text(1));
    bool found;
    return value ? leading_number(*value, found) : call.real(2);
}

Value ini_write_string(Call& call) {
    ini(call).set(call.text(0), call.text(1), call.text(2));
    return {};
}
Value ini_write_real(Call& call) {
    ini(call).set(call.text(0), call.text(1), fixed_text(call.real(2), 0, 6));
    return {};
}
Value ini_key_delete(Call& call) {
    ini(call).remove(call.text(0), call.text(1));
    return {};
}
Value ini_section_delete(Call& call) {
    ini(call).remove_section(call.text(0));
    return {};
}

const Function ini_functions[] = {
    {"ini_open", 1, 1, ini_open},
    {"ini_close", 0, 0, ini_close},
    {"ini_section_exists", 1, 1, ini_section_exists},
    {"ini_key_exists", 2, 2, ini_key_exists},
    {"ini_read_string", 3, 3, ini_read_string},
    {"ini_read_real", 3, 3, ini_read_real},
    {"ini_write_string", 3, 3, ini_write_string},
    {"ini_write_real", 3, 3, ini_write_real},
    {"ini_key_delete", 2, 2, ini_key_delete},
    {"ini_section_delete", 1, 1, ini_section_delete},
};

}  // namespace

void add_ini_functions(Scripts& scripts) { scripts.add(ini_functions); }

}  // namespace beyond
