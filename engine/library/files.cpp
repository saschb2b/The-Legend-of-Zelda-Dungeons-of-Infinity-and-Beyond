// Files, folders and their names. Text files are read as a whole when they are opened and written as a whole when they are closed.
#include <algorithm>
#include <string>

#include "core/format.h"
#include "core/log.h"
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

// Answers whether it worked. If not the player can find out why.
Value answer(Call& call, bool done, const std::string& error) {
    if (!done) log_line("%s of %s: %s", call.name(), std::string(call.text(0)).c_str(), error.c_str());
    return done ? 1 : 0;
}

Value file_exists(Call& call) { return call.engine().files.exists(call.text(0)) ? 1 : 0; }
Value directory_exists(Call& call) { return call.engine().files.folder_exists(call.text(0)) ? 1 : 0; }
Value file_delete(Call& call) {
    std::string error;
    return answer(call, call.engine().files.remove(call.text(0), error), error);
}
Value file_rename(Call& call) {
    std::string error;
    return answer(call, call.engine().files.rename(call.text(0), call.text(1), error), error);
}
Value file_copy(Call& call) {
    std::string error;
    return answer(call, call.engine().files.copy(call.text(0), call.text(1), error), error);
}

// NovaSave_Trouble(), for the pages that say what is saved: why the players are not on the disk as the game wrote them last. "" if they are,
// "full" if there is no room for them, otherwise "refused". It is known in the picture after the step that has written them.
Value save_trouble(Call& call) {
    const Files::Trouble trouble = call.engine().files.trouble();
    if (trouble == Files::Trouble::kNone) return "";
    return trouble == Files::Trouble::kFull ? "full" : "refused";
}

// Player files never join the ordinary search, even in the middle of a file_find_first loop.
Value custom_mode(Call& call) { return call.engine().files.custom_mode(); }
Value custom_open(Call& call) { return !call.engine().options.hidden && call.engine().files.open_custom(); }
// These settings and counts belong to the computer, even if an adventure arrives from another player.
Value stream_on(Call& call) { return call.engine().stream.on(); }
Value stream_failed(Call& call) { return call.engine().stream.failed(); }
Value stream_enable(Call& call) {
    auto& engine = call.engine();
    engine.stream.enable(engine.files, engine.quiet_files, call.yes(0));
    return {};
}
Value stream_open(Call& call) { return !call.engine().options.hidden && call.engine().files.open_custom(true); }
Value stream_begin(Call& call) {
    call.engine().stream.begin(call.yes(0));
    return {};
}
Value stream_clear(Call& call) {
    call.engine().stream.clear(call.engine().quiet_files);
    return {};
}
Value stream_changed(Call& call) {
    return call.engine().stream.changed(call.whole(0), call.whole(1), call.yes(2), call.real(3), call.engine().texts.language());
}
Value stream_attempts(Call& call) { return call.engine().stream.attempts(); }
Value stream_deepest(Call& call) { return call.engine().stream.deepest(); }
Value stream_show(Call& call) {
    StreamOverlay::Lines lines;
    for (int i = 0; i < call.count(); ++i) lines[static_cast<size_t>(i)] = call.text(i).view();
    call.engine().stream.show(call.engine().quiet_files, lines);
    return {};
}

Value custom_list(Call& call) {
    const Ref<Array> found = call.memory().make_array();
    for (const std::string& name : call.engine().files.list_custom(call.text(0))) found->values.emplace_back(name);
    return found;
}

// --- Searching -------------------------------------------------------------------------------------------------------

// The names come without their folder, "" when there are no more.
Value file_find_next(Call& call) {
    std::vector<std::string>& search = call.engine().data.search;
    if (search.empty()) return "";
    const std::string name = std::move(search.back());
    search.pop_back();
    return name;
}
Value file_find_first(Call& call) {
    constexpr int kFolders = 16;  // fa_directory. The other attributes only mean something on Windows
    std::vector<std::string>& search = call.engine().data.search;
    search = call.engine().files.find(call.text(0), (call.whole(1) & kFolders) != 0);
    std::reverse(search.begin(), search.end());
    return file_find_next(call);
}
Value file_find_close(Call& call) {
    call.engine().data.search.clear();
    return {};
}

// --- Text files ------------------------------------------------------------------------------------------------------

// nullptr if the file is not open. Measured: that is no error, a script can go on writing to a file that it has closed.
TextFile* find_text_file(Call& call) { return call.engine().data.text_files.find(call.whole(0)); }
bool read_text(Call& call, TextFile& file) {
    std::vector<uint8_t> contents;
    if (!call.engine().files.read(file.name, contents)) return false;
    file.text.assign(contents.begin(), contents.end());
    return true;
}

// -1 without such a file.
Value file_text_open_read(Call& call) {
    TextFile file;
    file.name = call.text(0).view();
    return read_text(call, file) ? call.engine().data.text_files.add(std::move(file)) : -1;
}
template <bool kAppends>
Value file_text_open(Call& call) {
    TextFile file;
    file.name = call.text(0).view();
    file.writes = true;
    if (kAppends) read_text(call, file);
    return call.engine().data.text_files.add(std::move(file));
}
Value file_text_close(Call& call) {
    TextFile* const file = find_text_file(call);
    if (!file) return 0;
    const TextFile closed = std::move(*file);
    call.engine().data.text_files.remove(call.whole(0));
    std::string error;
    const Bytes contents = {reinterpret_cast<const uint8_t*>(closed.text.data()), closed.text.size()};
    if (!closed.writes || call.engine().files.write(closed.name, contents, error)) return 1;
    log_line("%s cannot be written: %s", closed.name.c_str(), error.c_str());
    return 0;
}

Value file_text_eof(Call& call) {
    const TextFile* const file = find_text_file(call);
    return !file || file->place >= file->text.size() ? 1 : 0;
}
// The rest of the line without its end, where the next reading goes on.
Value file_text_read_string(Call& call) {
    TextFile* const file = find_text_file(call);
    if (!file) return "";
    const std::string_view rest = std::string_view(file->text).substr(file->place);
    std::string_view line = rest.substr(0, rest.find('\n'));
    if (line.size() < rest.size() && !line.empty() && line.back() == '\r') line.remove_suffix(1);
    file->place += line.size();
    return line;
}
// The rest of the line with its end.
Value file_text_readln(Call& call) {
    TextFile* const file = find_text_file(call);
    if (!file) return "";
    const std::string_view rest = std::string_view(file->text).substr(file->place);
    const std::string_view line = rest.substr(0, std::min(rest.find('\n'), rest.size() - 1) + 1);
    file->place += line.size();
    return line;
}
Value file_text_read_real(Call& call) {
    TextFile* const file = find_text_file(call);
    if (!file) return 0;
    const std::string_view rest = std::string_view(file->text).substr(file->place);
    const std::string_view digits = "+-.0123456789eE";
    const size_t begin = std::min(rest.find_first_not_of(" \t\r\n"), rest.size()), end = std::min(rest.find_first_not_of(digits, begin), rest.size());
    bool found;
    const double number = leading_number(rest.substr(begin, end - begin), found);
    if (found) file->place += end;
    return number;
}

// Every line ends as on Windows, also those inside of a text.
Value file_text_write_string(Call& call) {
    TextFile* const file = find_text_file(call);
    if (!file) return {};
    for (const char letter : call.text(1).view()) {
        if (letter == '\n' && (file->text.empty() || file->text.back() != '\r')) file->text += '\r';
        file->text += letter;
    }
    return {};
}
// Six decimals and a space, so that numbers can follow each other.
Value file_text_write_real(Call& call) {
    if (TextFile* const file = find_text_file(call)) file->text += fixed_text(call.real(1), 0, 6) + ' ';
    return {};
}
Value file_text_writeln(Call& call) {
    if (TextFile* const file = find_text_file(call)) file->text += "\r\n";
    return {};
}

// --- Names -----------------------------------------------------------------------------------------------------------

// Where the last part of a name begins, behind the last / or \.
size_t last_part(std::string_view name) {
    const size_t slash = name.find_last_of("/\\");
    return slash == name.npos ? 0 : slash + 1;
}
Value filename_name(Call& call) {
    const std::string_view name = call.text(0);
    return name.substr(last_part(name));
}
Value filename_path(Call& call) {
    const std::string_view name = call.text(0);
    return name.substr(0, last_part(name));
}
Value filename_dir(Call& call) {
    const std::string_view name = call.text(0);
    const size_t begin = last_part(name);
    return name.substr(0, begin == 0 ? 0 : begin - 1);
}
Value filename_ext(Call& call) {
    const std::string_view name = call.text(0);
    return name.substr(std::min(name.rfind('.'), name.size()));
}
Value filename_change_ext(Call& call) {
    const std::string_view name = call.text(0);
    return std::string(name.substr(0, name.rfind('.'))).append(call.text(1).view());
}

const Function file_functions[] = {
    {"file_exists", 1, 1, file_exists},
    {"directory_exists", 1, 1, directory_exists},
    {"file_delete", 1, 1, file_delete},
    {"file_rename", 2, 2, file_rename},
    {"file_copy", 2, 2, file_copy},
    {"NovaSave_Trouble", 0, 0, save_trouble},
    {"NovaStream_On", 0, 0, stream_on},
    {"NovaStream_Failed", 0, 0, stream_failed},
    {"NovaStream_Enable", 1, 1, stream_enable},
    {"NovaStream_Open", 0, 0, stream_open},
    {"NovaStream_Begin", 1, 1, stream_begin},
    {"NovaStream_Clear", 0, 0, stream_clear},
    {"NovaStream_Changed", 4, 4, stream_changed},
    {"NovaStream_Attempts", 0, 0, stream_attempts},
    {"NovaStream_Deepest", 0, 0, stream_deepest},
    {"NovaStream_Show", 8, 8, stream_show},
    {"NovaCustom_Mode", 0, 0, custom_mode},
    {"NovaCustom_Open", 0, 0, custom_open},
    {"NovaCustom_List", 1, 1, custom_list},

    {"file_find_first", 2, 2, file_find_first},
    {"file_find_next", 0, 0, file_find_next},
    {"file_find_close", 0, 0, file_find_close},

    {"file_text_open_read", 1, 1, file_text_open_read},
    {"file_text_open_write", 1, 1, file_text_open<false>},
    {"file_text_open_append", 1, 1, file_text_open<true>},
    {"file_text_close", 1, 1, file_text_close},
    {"file_text_eof", 1, 1, file_text_eof},
    {"file_text_read_string", 1, 1, file_text_read_string},
    {"file_text_readln", 1, 1, file_text_readln},
    {"file_text_read_real", 1, 1, file_text_read_real},
    {"file_text_write_string", 2, 2, file_text_write_string},
    {"file_text_write_real", 2, 2, file_text_write_real},
    {"file_text_writeln", 1, 1, file_text_writeln},

    {"filename_name", 1, 1, filename_name},
    {"filename_path", 1, 1, filename_path},
    {"filename_dir", 1, 1, filename_dir},
    {"filename_ext", 1, 1, filename_ext},
    {"filename_change_ext", 2, 2, filename_change_ext},
};

}  // namespace

void add_file_functions(Scripts& scripts) { scripts.add(file_functions); }

}  // namespace beyond
