// What the scripts have made of a large file of the original, kept for the next start. The rooms are 47 MB of JSON: a slow handheld needs
// more than a second to get them from its memory card, and one more to read them. What comes of it takes 1 MB and a moment.
//
// The first line of such a file says what it was made of, and by which version. If that is another one now, or if anything is wrong with
// the file, it counts as missing, and the scripts make it again. So it can be deleted at any time.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core/log.h"
#include "core/zip.h"
#include "library/engine.h"
#include "library/library.h"
#include "script/packed.h"
#include "system/real_files.h"

namespace beyond {

namespace {

// Where that lies for one of the game's files, and the line that has to stand there. No path if nothing is to be kept.
struct Kept {
    std::string path, line;
};

Kept find_kept(Call& call) {
    const Engine& engine = call.engine();
    const std::string_view name = call.text(0);
    size_t size = 0;
    uint32_t checksum = 0;
    if (engine.options.keep.empty() || !engine.files.find_checksum(name, checksum) || !engine.files.find_size(name, size)) return {};
    const std::string own_name(name.substr(name.find_last_of("/\\") + 1));  // all of it if it is in no folder
    char made_of[100];
    snprintf(made_of, sizeof made_of, " in form %d, of %zu bytes with the checksum %08x\n", kPackedForm, size, checksum);
    return {engine.options.keep + "/" + own_name + ".cache", "beyond " + engine.about.version + made_of};
}

Bytes bytes_of(const std::vector<uint8_t>& bytes) { return {bytes.data(), bytes.size()}; }

// beyond_kept(file): the value that beyond_keep got for this file, undefined if there is none.
Value beyond_kept(Call& call) {
    const Kept kept = find_kept(call);
    std::vector<uint8_t> file, bytes;
    if (kept.path.empty() || !read_file(kept.path, file)) return {};
    const size_t begin = kept.line.size();
    if (file.size() < begin || memcmp(file.data(), kept.line.data(), begin) != 0 || !unzip(bytes_of(file).part(begin, file.size()), bytes)) return {};
    Value value;
    return read_packed(call.memory(), bytes_of(bytes), value) ? value : Value();
}

// beyond_keep(file, value): only for what json_parse has just made of this file. Nobody may have looked into it.
Value beyond_keep(Call& call) {
    const Kept kept = find_kept(call);
    if (kept.path.empty()) return {};
    const std::vector<uint8_t> bytes = write_packed(call[1], call.memory());
    if (bytes.empty()) return {};
    std::vector<uint8_t> file = zip(bytes_of(bytes), Packing::kQuick);
    file.insert(file.begin(), kept.line.begin(), kept.line.end());
    std::string error;
    if (write_quickly(kept.path, bytes_of(file), error)) return {};
    log_line("%s cannot be kept for the next start: %s", kept.path.c_str(), error.c_str());
    remove_file(kept.path);
    return {};
}

const Function kept_functions[] = {
    {"beyond_kept", 1, 1, beyond_kept},
    {"beyond_keep", 2, 2, beyond_keep},
};

}  // namespace

void add_kept_functions(Scripts& scripts) { scripts.add(kept_functions); }

}  // namespace beyond
