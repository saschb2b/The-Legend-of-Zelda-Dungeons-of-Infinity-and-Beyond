// Writes what the page of all bodies shows (tools/bodies.py): for each of them pictures from all sides, its shape for the viewer in the page, its drawing in
// the game, and what is known of it. All of that shows the game's drawings, so it stays on this computer.
//
// bodies GAME PACK FOLDER LIST SALT: what is known of all goes to the file LIST. What a file shows is in its name, so nothing is drawn twice, and two programs
// that have built the same body have the same pictures of it. SALT is another word whenever the pictures are drawn in another way.
//
// bodies GAME PACK FOLDER LIST SALT BEFORE NAME...: only those with such a name, in larger pictures, and each beside what it was before (round.cpp). In the
// file BEFORE are lines for them: a key, a state, the scripts of the two shapes that it had, and of the two that the game drew, with a tab between them. A state
// may have several.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <thread>

#include "catalogue/judge.h"
#include "catalogue/outline.h"
#include "catalogue/program/work.h"
#include "catalogue/shapes.h"
#include "catalogue/traces.h"
#include "system/real_files.h"
#include "view/flora.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/plants.h"
#include "view/props.h"

namespace beyond {

std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (const char letter : text) {
        if (letter == '"' || letter == '\\') out += '\\';
        out += letter;
    }
    return out + '"';
}
std::string number(double value) {
    char text[32];
    snprintf(text, sizeof text, "%.2f", value);
    return text;
}

bool write(Work& work, const std::string& path, const std::vector<uint8_t>& contents) {
    std::string error;
    if (write_soon(path, {contents.data(), contents.size()}, error)) return true;
    fprintf(stderr, "%s: %s\n", path.c_str(), error.c_str());
    work.failed++;
    return false;
}

const std::vector<int> kSightsOf[kLevels] = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, kBeside, kBesideDrawn, kBehindHim}, {1, kAround}};

double scale_of(const Work& work, const Extent& size) { return std::min(work.side * 0.86 / std::max(length(size.size()), 6.0), work.side * 7 / 144.0); }

Pixels strip_of(const Work& work, const Body& body, const Built& built, const Built& drawn, bool in_order, const Extent& size, const Paints& paints, const Pixels& drawing, Level level) {
    const std::vector<int>& sights = kSightsOf[static_cast<size_t>(level)];
    const int side = work.side;
    Portrait how;
    how.side = side;
    how.scale = scale_of(work, size);
    how.left = body.drawing.x, how.top = body.drawing.y;
    how.right = how.left + (body.drawing.wide ? body.drawing.wide : drawing.width), how.bottom = how.top + (body.drawing.tall ? body.drawing.tall : drawing.height);
    const int count = static_cast<int>(sights.size());
    Pixels strip{side * count, side, std::vector<uint8_t>(static_cast<size_t>(side * side * count) * 4)};
    for (int i = 0; i < count; i++) {
        const int sight = sights[static_cast<size_t>(i)];
        const Built& shown = sight == kAround || sight == kBesideDrawn ? drawn : built;
        how.in_order = sight == kAround && in_order && drawn.plants.empty();
        how.middle = (sight == kBesideDrawn ? extent_of(shown) : size).middle();
        take_portrait(shown, paints, how, sight_of(sight == kBesideDrawn ? kBeside : sight, body, built), strip, i * side, 0);
    }
    return strip;
}

std::vector<uint8_t> file_of(Pixels strip) {
    for (size_t i = 0; i < strip.rgba.size(); i++) strip.rgba[i] = i % 4 == 3 ? 255 : static_cast<uint8_t>(std::min((strip.rgba[i] + 2) / 4 * 4, 255));  // Colours that nobody can tell apart make the file larger.
    return write_png(strip);
}

namespace {

// The four colours of a plant, one number after the other
std::string shades(int colours, const Flora* flora) {
    const float(*const four)[3] = shades_of(colours, flora);
    std::string all = "[";
    for (int i = 0; i < kColoursOfPlant * 3; i++) all += (i ? "," : "") + number(static_cast<double>(four[i / 3][i % 3]));
    return all + "]";
}

Lines lines_of(const Pixels& drawing) {
    std::vector<uint32_t> colours;
    Lines out;
    out.width = drawing.width;
    for (size_t i = 0; i + 4 <= drawing.rgba.size(); i += 4) {
        const uint8_t* const at = &drawing.rgba[i];
        const uint32_t colour = at[3] < 128 ? 0 : 1u << 24 | static_cast<uint32_t>(at[0] << 16 | at[1] << 8 | at[2]);
        const auto found = std::find(colours.begin(), colours.end(), colour);
        out.at.push_back(static_cast<uint8_t>(colour ? std::min(found - colours.begin() + 1, std::ptrdiff_t{255}) : 0));
        if (colour && found == colours.end()) colours.push_back(colour);
    }
    out.colours = colours.size();
    return out;
}
// Whether the game draws the same thing twice, only in other colours: where the one has one of its colours, the other always has the same one. One of them may
// have a colour or two more. Fewer than three may be anything.
bool same_lines(const Lines& one, const Lines& other) {
    if (one.width != other.width || one.at.size() != other.at.size() || std::min(one.colours, other.colours) < 3) return false;
    std::set<std::pair<uint8_t, uint8_t>> pairs;
    const size_t most = std::max(one.colours, other.colours) * 5 / 4;
    for (size_t i = 0; i < one.at.size(); i++) {
        if (!one.at[i] != !other.at[i]) return false;
        if (one.at[i] && pairs.insert({one.at[i], other.at[i]}).second && pairs.size() > most) return false;
    }
    return true;
}

std::string tell(Work& work, size_t at) {
    const Body& body = work.bodies[at];
    Built built, simple, plain, rough;  // whole in both qualities, and as the game has it today in both
    std::vector<Traced> calls;
    std::vector<int> makers;
    work.turns.take(at, [&] {
        {
            Trace trace(built);
            build_whole(body, true, built);
            calls = trace.calls();
            makers = trace.makers();
        }
        build_whole(body, false, simple);
        body.build(true, plain);
        body.build(false, rough);
    });
    for (Built* const one : {&built, &simple, &plain, &rough}) one->gather();
    Pixels drawing, paints;
    {
        const std::lock_guard<std::mutex> lock(work.reads);
        drawing = work.sources.picture(body.drawing);
        paints = work.sources.paints(body.drawing);
    }
    const Extent size = extent_of(built);
    std::string told = "{\"key\":" + quoted(body.key) + ",\"name\":" + quoted(body.name) + ",\"state\":" + quoted(body.state) + ",\"place\":" + std::to_string(body.place);
    told += ",\"drawing\":[" + std::to_string(body.drawing.wide ? body.drawing.wide : drawing.width) + "," + std::to_string(body.drawing.tall ? body.drawing.tall : drawing.height) + "," +
            quoted(body.drawing.name) + "," + std::to_string(body.drawing.frame) + "]";
    // How the game is asked where it stands: by its tiles, those of each drawing behind their number of columns, or by an object or a sprite
    std::string tiles;
    const auto add_tiles = [&tiles](const GameDrawing& one) {
        if (one.tiles.empty()) return;
        tiles += (tiles.empty() ? "[" : ",[") + std::to_string(one.wide / kTile);
        for (const int tile : one.tiles) tiles += "," + std::to_string(tile);
        tiles += "]";
    };
    add_tiles(body.drawing);
    std::for_each(body.also.begin(), body.also.end(), add_tiles);
    if (!tiles.empty()) told += ",\"tiles\":[" + tiles + "]";
    if (!body.object.empty()) told += ",\"object\":" + quoted(body.object);
    else if (!body.drawing.name.empty()) told += ",\"sprite\":" + quoted(body.drawing.name);
    const size_t faces = built.faces();
    told += ",\"faces\":" + std::to_string(plain.faces()) + ",\"around\":" + std::to_string(faces) + ",\"behind\":" + std::to_string(built.behind.size() / 4) + ",\"leaves\":" + std::to_string(built.plants.size() / 4) + ",\"simple\":" + std::to_string(rough.faces());
    std::string ground = "[" + number(built.ground.at.z);
    for (const Vector& way : {built.ground.across, built.ground.along}) ground += "," + number(way.x) + "," + number(way.y) + "," + number(way.z);
    const std::string place = "\"at\":[" + number(body.drawing.x) + "," + number(body.drawing.y) + "],\"ground\":" + ground + "]";
    std::string tints;
    if (built.flora) {
        for (const Flora::Tint& tint : built.flora->tints) {
            if (tint.width > 0) tints += (tints.empty() ? "\"" : ",\"") + std::to_string(tint.colours) + "\":" + shades(tint.colours, built.flora);
        }
        told += ",\"tints\":{" + tints + "}";
    }
    told += "," + place;
    if (drawing.width) {
        const std::string name = Name().add(drawing).finish();
        told += ",\"picture\":\"" + name + "\"";
        write_once(work, "drawings/" + name + ".png", [&] { return write_png(drawing); });
        Lines lines = lines_of(drawing);
        const std::lock_guard<std::mutex> lock(work.names);
        work.lines[name] = std::move(lines);
    }
    if (faces) {
        told += ",\"sights\":" + std::to_string(kSightsOf[0].size()) + ",\"front\":" + number(side_of_front(body, built));
        told += ",\"least\":[" + number(size.least.x) + "," + number(size.least.y) + "," + number(size.least.z) + "],\"most\":[" + number(size.most.x) + "," + number(size.most.y) + "," + number(size.most.z) + "]";
        Extent room = size;  // with what the camera of the game gets, which may be higher
        if (plain.faces()) {
            const Extent shown = extent_of(plain);
            room.add(shown.least), room.add(shown.most);
        }
        told += ",\"scale\":" + number(scale_of(work, room));
        const Judgement seen = judge(body, built, plain);
        told += ",\"judged\":[";
        for (const Rule& rule : kRuleTable) told += (&rule == kRuleTable ? "" : ",") + number(seen.*rule.number);
        const Mesh near = measure(body, built, &plain, Level::kNear), far = measure(body, simple, &rough, Level::kFar);
        told += "],\"meshes\":[" + told_of(near, Level::kNear) + "," + told_of(far, Level::kFar) + "],\"fit\":" + number(fit_of(body, plain, drawing));
        const auto keep = [&](const Built& one, const std::vector<int>& by, const std::vector<uint16_t>& marks) {
            const std::vector<uint8_t> shape = shape_of(one, by, marks);
            const std::string form = Name().add(shape).add(paints).finish();
            write_once(work, "shapes/" + form + ".js", [&] { return script_of(form, shape, paints); });
            return form;
        };
        const bool in_order = knows_order(work, body);
        Name look_name;
        look_name.add(work.salt).add(work.colours).add(place).add(tints).add(paints).add(in_order ? "in order" : "by depth");
        for (const Built* const one : {&built, &simple, &plain, &rough}) look_name.add(one->seen).add(one->behind).add(one->plants);
        const std::string look = look_name.finish();
        told += ",\"look\":" + quoted(look) + ",\"shape\":" + quoted(keep(built, makers, near.marks));
        if (simple.faces()) told += ",\"low\":" + quoted(keep(simple, {}, far.marks));  // the same in the smallest quality, whose calls nobody has watched
        told += ",\"drawn\":[" + quoted(keep(plain, {}, {})) + "," + quoted(keep(rough, {}, {})) + "]";
        const Paints shown(paints);
        write_once(work, "pictures/" + look + ".png", [&] { return file_of(strip_of(work, body, built, plain, in_order, room, shown, drawing, Level::kNear)); });
        write_once(work, "pictures/" + look + "-low.png", [&] { return file_of(strip_of(work, body, simple, rough, in_order, room, shown, drawing, Level::kFar)); });
        if (work.is_round) {
            const Levels levels{built, simple, near, far, plain, rough, in_order, room};
            told += ",\"drafts\":" + drafts_of(work, levels);
            told += before_of(work, body, levels, shown, drawing);
        }
    }
    // Which matters it is made of, and how many faces of each
    std::vector<int> matters(32);
    for (const std::vector<Corner>* const corners : {&built.seen, &built.behind}) {
        for (size_t first = 0; first < corners->size(); first += 4) matters[(*corners)[first].colour >> 24 & 31]++;
    }
    told += ",\"matters\":[";
    for (size_t i = 0; i < matters.size(); i++) told += (i ? "," : "") + std::to_string(matters[i]);
    told += "],\"calls\":[";
    for (size_t i = 0; i < calls.size(); i++) {
        char text[96];
        snprintf(text, sizeof text, "%s[%d,\"%llx\",\"%llx\",%d,%d]", i ? "," : "", calls[i].by, static_cast<unsigned long long>(calls[i].function), static_cast<unsigned long long>(calls[i].from), calls[i].calls, calls[i].faces);
        told += text;
    }
    return told + "]}";
}

// Only those with one of these names. The area may be left out, and if none is called so, a part of the name will do. False if a word fits none.
bool pick(std::vector<Body>& bodies, const std::vector<std::string>& words) {
    std::set<std::string> picked;
    const auto name_of = [](const Body& body) { return body.name.empty() ? body.key : body.name; };
    for (const std::string& word : words) {
        const auto take = [&](auto&& fits) {
            bool any = false;
            for (const Body& body : bodies) {
                if (fits(name_of(body))) picked.insert(name_of(body)), any = true;
            }
            return any;
        };
        if (take([&](const std::string& name) { return name == word || name.substr(name.find('/') + 1) == word; })) continue;
        if (take([&](const std::string& name) { return name.find(word) != std::string::npos; })) continue;
        fprintf(stderr, "no body has \"%s\" in its name\n", word.c_str());
        return false;
    }
    bodies.erase(std::remove_if(bodies.begin(), bodies.end(), [&](const Body& body) { return !picked.count(name_of(body)); }), bodies.end());
    return true;
}

// What each body was before: a line with its key, its state and two files, near and far, and two more with what the game drew of it
bool read_before(Work& work, const char* path) {
    std::vector<uint8_t> contents;
    if (!read_file(path, contents)) return fprintf(stderr, "%s cannot be read\n", path), false;
    std::istringstream lines(std::string(contents.begin(), contents.end()));
    for (std::string line; std::getline(lines, line);) {
        std::array<std::string, 2 + kLevels * 2> words;
        std::istringstream parts(line);
        for (std::string& word : words) std::getline(parts, word, '\t');
        work.before[words[0] + "\t" + words[1]].push_back({words[2], words[3], words[4], words[5]});
    }
    return true;
}

}  // namespace

}  // namespace beyond

using namespace beyond;

int main(int count, char** words) {
    if (count != 6 && count < 8) return fprintf(stderr, "bodies GAME PACK FOLDER LIST SALT [BEFORE NAME...]\n"), 2;
    Work work;
    work.folder = words[3], work.salt = words[5], work.is_round = count > 6;
    if (work.is_round && !read_before(work, words[6])) return 1;
    if (work.is_round) work.side = 288, work.salt += " in a round";
    std::string error;
    if (!work.sources.open(words[1], words[2], error)) return fprintf(stderr, "%s\n", error.c_str()), 1;
    for (const char* const folder : {"", "/pictures", "/shapes", "/drawings"}) {
        if (!make_folder(work.folder + folder, error)) return fprintf(stderr, "%s\n", error.c_str()), 1;
    }
    // What everything shares: how the matters gleam, the colours of the plants, and the view's own paints
    std::string& colours = work.colours;
    colours = "\"surfaces\":[";
    for (const Surface& surface : kSurfaces) colours += (&surface == kSurfaces ? "[" : ",[") + number(surface.gloss) + "," + number(surface.sharp) + "," + number(surface.metal) + "]";
    colours += "],\"plants\":[";
    for (int plant = 0; plant < kPlantColours; plant++) colours += (plant ? "," : "") + shades(plant, nullptr);
    const std::string canvas = Name().add(painted_canvas()).finish();
    colours += "],\"paints\":\"" + canvas + "\"";
    write_once(work, "drawings/" + canvas + ".png", [] { return write_png(painted_canvas()); });
    work.bodies = all_bodies();
    if (work.is_round && !pick(work.bodies, {words + 7, words + count})) return 3;
    work.told.resize(work.bodies.size());
    std::vector<std::thread> threads;
    const unsigned helpers = std::max(std::thread::hardware_concurrency() / 2, 1u);
    for (unsigned i = 0; i < helpers; i++) {
        threads.emplace_back([&work] {
            for (size_t at = work.next++; at < work.bodies.size(); at = work.next++) work.told[at] = tell(work, at);
        });
    }
    for (std::thread& thread : threads) thread.join();
    std::string all = "{" + colours + ",\"shapes\":{";
    constexpr std::pair<const char*, PlantShape> kShapes[] = {{"BARK", PlantShape::kBark}, {"HOLLOW", PlantShape::kHollow}, {"BLOSSOM", PlantShape::kBlossom}, {"DAISY", PlantShape::kDaisy}, {"RIB", PlantShape::kRib}, {"STAVE", PlantShape::kStave}};
    for (const auto& [name, shape] : kShapes) all += (shape == kShapes[0].second ? "" : ",") + quoted(name) + ":" + std::to_string(static_cast<int>(shape));
    all += "},\"rules\":[";
    for (const Rule& rule : kRuleTable) all += (&rule == kRuleTable ? "[" : ",[") + quoted(rule.wrong) + "," + number(rule.most) + "," + number(rule.most * (1 - kClose)) + "]";
    all += "],\"limits\":[";
    for (const MeshLimit& limit : kMeshLimits) all += (&limit == kMeshLimits ? "[" : ",[") + quoted(limit.name) + "," + quoted(limit.wrong) + "," + (limit.is_plain ? "true]" : "false]");
    // Of each drawing whose lines another one has, too, the first with these
    std::map<std::string, std::string> firsts;
    for (auto one = work.lines.begin(); one != work.lines.end(); ++one) {
        const auto like = std::find_if(work.lines.begin(), one, [&](const auto& other) { return same_lines(other.second, one->second); });
        if (like != one) firsts[one->first] = firsts.count(like->first) ? firsts[like->first] : like->first;
    }
    all += "],\"lines\":{";
    for (const auto& [name, one] : firsts) all += (name == firsts.begin()->first ? "" : ",") + quoted(name) + ":" + quoted(one);
    all += "},\"bodies\":[\n";
    for (size_t at = 0; at < work.told.size(); at++) all += (at ? ",\n" : "") + work.told[at];
    all += "\n]}\n";
    if (!write(work, words[4], {all.begin(), all.end()})) return 1;
    printf("%zu bodies\n", work.told.size());
    return work.failed ? 1 : 0;
}
