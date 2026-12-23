#include <algorithm>
#include <cstdio>
#include <cstring>

#include "data/loader.h"

namespace beyond {

void Loader::wrong(const char* what, size_t at) {
    if (!good()) return;
    problem_ = "the game file is damaged: " + std::string(what) + " at byte " + std::to_string(at);
    if (!chunk_.name.empty()) problem_ += " in " + std::string(chunk_.name);
}

void Loader::find_chunks() {
    if (!file_.has(0, 8) || memcmp(file_.data, "FORM", 4) != 0) {
        problem_ = "this is not a GameMaker game file";
        return;
    }
    if (file_.u32(4) != file_.size - 8) {
        problem_ = "the game file has " + std::to_string(file_.size) + " bytes instead of " + std::to_string(uint64_t{file_.u32(4)} + 8);
        return;
    }
    for (size_t at = 8; at < file_.size;) {
        const size_t size = file_.u32(at + 4);
        if (!file_.has(at, 8) || !file_.has(at + 8, size)) return wrong("a chunk does not fit", at);
        chunks_.push_back({{reinterpret_cast<const char*>(file_.data + at), 4}, at + 8, at + 8 + size});
        at += 8 + size;
    }
}

Cursor Loader::enter(std::string_view name) {
    const auto found = std::find_if(chunks_.begin(), chunks_.end(), [name](const Chunk& chunk) { return chunk.name == name; });
    if (found != chunks_.end()) {
        chunk_ = *found;
    } else {
        chunk_ = {};
        if (good()) problem_ = "the game file has no part " + std::string(name);
    }
    return cursor(chunk_.begin);
}

size_t Loader::count(Cursor& in, size_t size) {
    const size_t count = in.bits();
    if (in.at <= chunk_.end && count <= (chunk_.end - in.at) / size) return count;
    wrong("a list does not fit", in.at - 4);
    return 0;
}

std::vector<uint32_t> Loader::pointers(size_t at) {
    Cursor in = cursor(at);
    std::vector<uint32_t> found(count(in, 4));
    for (uint32_t& pointer : found) pointer = in.bits();
    return found;
}

std::vector<int32_t> Loader::numbers(size_t at) {
    Cursor in = cursor(at);
    std::vector<int32_t> found(count(in, 4));
    for (int32_t& number : found) number = in.whole();
    return found;
}

std::vector<uint32_t> Loader::list(size_t at, size_t size) {
    std::vector<uint32_t> found = pointers(at);
    size_t free = chunk_.begin;  // where the next entry may begin
    for (const uint32_t pointer : found) {
        if (pointer < free || pointer > chunk_.end || chunk_.end - pointer < size) {
            wrong("a list has a wrong pointer", at);
            return {};
        }
        free = pointer + size;
    }
    return found;
}

std::string_view Loader::text(Cursor& in) {
    // The pointer leads to the characters. Their number stands before them, and a zero after them.
    const size_t at = in.bits();
    if (at == 0) return {};
    const size_t size = at >= 4 ? file_.u32(at - 4) : 0;
    if (at < 4 || !file_.has(at, size) || !file_.has(at + size, 1) || file_.data[at + size] != 0) {
        wrong("a text is missing", in.at - 4);
        return {};
    }
    return {reinterpret_cast<const char*>(file_.data + at), size};
}

void Loader::general() {
    Cursor in = enter("GEN8");
    const size_t begin = in.at;
    Game::General& general = game_.general;
    general.bytecode = in.in.u8(begin + 1);
    if (general.bytecode != 17 && good()) {
        problem_ = "the game file has scripts of the version " + std::to_string(general.bytecode) + " instead of 17";
    }
    in.at = begin + 12;
    general.last_instance = in.whole();
    in.at = begin + 40;
    general.name = text(in);
    for (uint32_t& part : general.version) part = in.bits();
    general.window_width = in.whole();
    general.window_height = in.whole();
    in.at = begin + 100;
    general.display_name = text(in);
    general.room_order = numbers(begin + 128);
    if (general.room_order.empty()) wrong("no room starts the game", begin + 128);
    in.at = begin + 132 + 4 * general.room_order.size() + 40;
    general.steps_per_second = in.real();
}

void Loader::sounds() {
    for (const size_t at : list(enter("SOND").at, 40)) {
        Cursor in = cursor(at);
        Game::Sound sound;
        sound.name = text(in);
        sound.flags = in.bits();
        sound.type = text(in);
        sound.file = text(in);
        sound.effects = in.bits();
        sound.volume = in.real();
        sound.pitch = in.real();
        sound.group = sound.file_group = in.whole();
        sound.data = in.whole();
        sound.seconds = in.real();
        game_.sounds.push_back(sound);
    }
    for (const size_t at : list(enter("AGRP").at, 4)) {
        Cursor in = cursor(at);
        game_.audio_groups.push_back(text(in));
    }
    for (const size_t at : list(enter("AUDO").at, 4)) {
        Cursor in = cursor(at);
        const size_t size = count(in, 1);
        game_.audio.push_back(file_.part(in.at, size));
    }
}

void Loader::objects() {
    for (const size_t at : list(enter("OBJT").at, 84)) {
        Cursor in = cursor(at);
        Game::Object object;
        object.name = text(in);
        object.sprite = in.whole();
        object.visible = in.yes();
        object.managed = in.yes();
        object.solid = in.yes();
        object.depth = in.whole();
        object.persistent = in.yes();
        object.parent = in.whole();
        object.mask = in.whole();
        object.physics = in.yes();
        in.skip(28);  // more about physics
        const size_t corners = count(in, 8);
        in.skip(12 + 8 * corners);
        int kind = 0;
        for (const size_t group : list(in.at, 4)) {
            for (const size_t event : list(group, 8)) {
                // An event could have several actions. Scripts are always a single one.
                const std::vector<uint32_t> actions = list(event + 4, 36);
                if (actions.size() != 1) {
                    wrong("an event has not one action", event);
                    break;
                }
                object.events.push_back({kind, cursor(event).whole(), cursor(actions[0] + 32).whole()});
            }
            ++kind;
        }
        game_.objects.push_back(std::move(object));
    }
}

void Loader::paths() {
    for (const size_t at : list(enter("PATH").at, 20)) {
        Cursor in = cursor(at);
        Game::Path path;
        path.name = text(in);
        path.smooth = in.yes();
        path.closed = in.yes();
        path.precision = in.whole();
        path.points.resize(count(in, 12));
        for (Game::Point& point : path.points) {
            point.x = in.real();
            point.y = in.real();
            point.speed = in.real();
        }
        game_.paths.push_back(std::move(path));
    }
}

bool Loader::run(std::string& error) {
    find_chunks();
    // One after the other, and none after a problem: the rest would only read more of a damaged file.
    using Part = void (Loader::*)();
    for (const Part part : {&Loader::general, &Loader::texture_items, &Loader::textures, &Loader::sprites, &Loader::tilesets,
                            &Loader::fonts, &Loader::shaders, &Loader::sounds, &Loader::objects, &Loader::rooms, &Loader::paths,
                            &Loader::sequences, &Loader::filters, &Loader::strings, &Loader::codes, &Loader::variables,
                            &Loader::functions, &Loader::scripts, &Loader::check_references}) {
        if (good()) (this->*part)();
    }
    if (good()) return true;
    error = problem_;
    return false;
}

bool load_game(std::vector<uint8_t> file, Game& game, std::string& error) {
    game = Game();
    game.file = std::move(file);
    return Loader(game).run(error);
}

bool load_game(const std::string& path, Game& game, std::string& error) {
    std::vector<uint8_t> file;
    FILE* stream = fopen(path.c_str(), "rb");
    bool complete = false;
    if (stream) {
        const long size = fseek(stream, 0, SEEK_END) == 0 ? ftell(stream) : 0;
        // Addresses in the file have 32 bits. Linux also opens folders, and says that they are far larger.
        if (size > 0 && size < 0x7FFFFFFF) {
            file.resize(static_cast<size_t>(size));
            rewind(stream);
            complete = fread(file.data(), 1, file.size(), stream) == file.size();
        }
        fclose(stream);
    }
    if (!complete) error = "cannot read it";
    if (complete && load_game(std::move(file), game, error)) return true;
    error = path + ": " + error;
    return false;
}

bool read_audio_group(Bytes file, std::vector<Bytes>& sounds, std::string& error) {
    sounds.clear();
    const size_t count = file.u32(16);
    const bool known = file.has(0, 20) && memcmp(file.data, "FORM", 4) == 0 && memcmp(file.data + 8, "AUDO", 4) == 0;
    bool good = known && file.u32(4) == file.size - 8 && file.u32(12) == file.size - 16 && count <= (file.size - 20) / 4;
    for (size_t i = 0; good && i < count; ++i) {
        const size_t at = file.u32(20 + 4 * i), size = file.u32(at);
        good = at >= 20 + 4 * count && file.has(at, 4) && file.has(at + 4, size);
        sounds.push_back(file.part(at + 4, size));
    }
    if (good) return true;
    error = known ? "the file with the sounds is damaged" : "this is not a GameMaker file with sounds";
    sounds.clear();
    return false;
}

}  // namespace beyond
