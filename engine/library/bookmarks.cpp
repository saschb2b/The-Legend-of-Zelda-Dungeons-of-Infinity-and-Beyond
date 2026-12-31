#include "library/bookmarks.h"

#include "core/log.h"
#include "core/zip.h"
#include "library/engine.h"
#include "library/library.h"
#include "library/whole_state.h"
#include "net/packets.h"

namespace beyond {
namespace {

using Block = WholeState::Block;
constexpr size_t kMaxCard = 1024 * 1024;
constexpr size_t kHeader = 16;
constexpr uint32_t kFormat = 0x31445641;  // AVD1

std::string name(Call& call) {
    const auto player = call.whole(0);
    if (player < 0 || player >= 5) return {};
    return (call.yes(1) ? "room-" : "pause-") + std::to_string(player);
}

void word(Block& file, uint32_t value) {
    for (int i = 0; i < 4; ++i) file.push_back(static_cast<uint8_t>(value >> (i * 8)));
}

// Script numbers and references into the large data files belong to one build. A different
// build can still use the ordinary save at the stairs or the tent.
std::string read_card(Engine& engine, const std::string& file, Block* game) {
    Block contents;
    size_t size = 0;
    if (file.empty() || !engine.files.find_size(file, size) || size <= kHeader || size > Packets::kLimit + kHeader + kMaxCard ||
        !engine.files.read(file, contents) || contents.size() != size) return {};
    const Bytes data{contents.data(), size};
    const size_t count = data.u32(8);
    if (data.u32(0) != kFormat || data.u32(4) != engine.bookmarks.rules || count > kMaxCard || !count || size <= kHeader + count ||
        data.u32(12) != crc32({data.data + kHeader, size - kHeader})) return {};
    if (game) game->assign(data.data + kHeader + count, data.data + size);
    return {reinterpret_cast<const char*>(data.data + kHeader), count};
}

Value read(Call& call) { return read_card(call.engine(), name(call), nullptr); }

Value save(Call& call) {
    auto& engine = call.engine();
    auto& book = engine.bookmarks;
    if (engine.files.is_sealed() || book.action != Bookmarks::Action::kNone) return false;
    book.file = name(call);
    book.card = std::string(call.text(2));
    if (book.file.empty() || book.card.empty() || book.card.size() > kMaxCard) return false;
    book.action = Bookmarks::Action::kSave;
    return true;
}

Value load(Call& call) {
    auto& engine = call.engine();
    auto& book = engine.bookmarks;
    if (engine.files.is_sealed() || book.action != Bookmarks::Action::kNone) return false;
    book.file = name(call);
    if (read_card(engine, book.file, &book.game).empty()) return false;
    book.local = call[2];
    book.consume = call.yes(3);
    book.action = Bookmarks::Action::kLoad;
    return true;
}

Value remove(Call& call) {
    auto& engine = call.engine();
    const auto file = name(call);
    if (engine.files.is_sealed() || file.empty()) return {};
    auto& book = engine.bookmarks;
    if (book.file == file && book.action == Bookmarks::Action::kSave) book.action = Bookmarks::Action::kNone;
    std::string error;
    if (engine.files.exists(file) && !engine.files.remove(file, error)) log_line("Adventure: %s", error.c_str());
    return {};
}

const Function functions[] = {
    {"NovaBook_Read", 2, 2, read},
    {"NovaBook_Save", 3, 3, save},
    {"NovaBook_Load", 4, 4, load},
    {"NovaBook_Remove", 2, 2, remove},
};

}  // namespace

bool Bookmarks::write(Engine& engine, std::string& error) {
    const auto state = WholeState::pack(engine, error);
    if (state.empty()) return false;
    Block bytes;
    bytes.reserve(kHeader + card.size() + state.size());
    word(bytes, kFormat);
    word(bytes, rules);
    word(bytes, static_cast<uint32_t>(card.size()));
    const auto sum = crc32({reinterpret_cast<const uint8_t*>(card.data()), card.size()});
    word(bytes, crc32({state.data(), state.size()}, sum));
    bytes.insert(bytes.end(), card.begin(), card.end());
    bytes.insert(bytes.end(), state.begin(), state.end());
    return engine.files.write(file, {bytes.data(), bytes.size()}, error) && engine.files.settle(error);
}

void add_bookmark_functions(Scripts& scripts) { scripts.add(functions); }

}  // namespace beyond
