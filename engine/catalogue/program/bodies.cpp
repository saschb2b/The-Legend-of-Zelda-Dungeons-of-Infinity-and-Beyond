// Writes what the page of all bodies shows (tools/bodies.py): for each of them pictures from all sides, its shape for the viewer in the page, its drawing in
// the game, and what is known of it. All of that shows the game's drawings, so it stays on this computer.
//
// bodies GAME PACK FOLDER LIST SALT: what is known of all goes to the file LIST. What a file shows is in its name, so nothing is drawn twice, and two programs
// that have built the same body have the same pictures of it. SALT is another word whenever the pictures are drawn in another way.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "catalogue/bodies.h"
#include "catalogue/judge.h"
#include "catalogue/portraits.h"
#include "catalogue/sources.h"
#include "catalogue/traces.h"
#include "core/base64.h"
#include "core/sha256.h"
#include "system/real_files.h"
#include "view/flora.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/plants.h"
#include "view/props.h"

using namespace beyond;

namespace {

constexpr int kSide = 144;  // of one picture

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

// The four colours of a plant, one number after the other
std::string shades(int colours, const Flora* flora) {
    const float(*const four)[3] = shades_of(colours, flora);
    std::string all = "[";
    for (int i = 0; i < kColoursOfPlant * 3; i++) all += (i ? "," : "") + number(static_cast<double>(four[i / 3][i % 3]));
    return all + "]";
}

Bytes bytes(const std::vector<uint8_t>& all) { return {all.data(), all.size()}; }

// A name for whatever has gone into it. Two of a few thousand never have the same 16 letters.
class Name {
public:
    template <typename T>
    Name& add(const std::vector<T>& all) {
        sum_.add({reinterpret_cast<const uint8_t*>(all.data()), all.size() * sizeof(T)});
        return add(std::to_string(all.size()));
    }
    Name& add(const std::string& text) {
        sum_.add({reinterpret_cast<const uint8_t*>(text.data()), text.size()});
        return *this;
    }
    Name& add(const Pixels& picture) { return add(picture.rgba).add(std::to_string(picture.width)); }
    std::string finish() { return sum_.finish().substr(0, 16); }

private:
    Sha256 sum_;
};

// A drawing without its colours: of each pixel the how manieth of them it has, 0 where there is none
struct Lines {
    int width = 0;
    size_t colours = 0;
    std::vector<uint8_t> at;
};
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

// The corners for the viewer: place, normal, light, colours, matter and the function that has built them, 20 bytes for each
std::vector<uint8_t> shape_of(const Built& built, const std::vector<int>& makers) {
    std::vector<uint8_t> out;
    const auto put16 = [&](double value) {
        const auto whole = static_cast<int>(std::lround(std::clamp(value, -32768.0, 32767.0)));
        out.push_back(static_cast<uint8_t>(whole & 255)), out.push_back(static_cast<uint8_t>(whole >> 8 & 255));
    };
    size_t face = 0;
    const auto add = [&](const std::vector<Corner>& corners, bool grows) {
        for (size_t first = 0; first + 4 <= corners.size(); first += 4, face++) {
            const int maker = face < makers.size() ? makers[face] : -1;
            for (const size_t which : {size_t{0}, size_t{1}, size_t{grows ? 3u : 2u}, size_t{grows ? 2u : 3u}}) {
                const Corner& corner = corners[first + which];
                const Vector at = spot_of(corner, grows);
                constexpr double kPlace = 64, kPixel = 16;
                put16(at.x * kPlace), put16(at.y * kPlace), put16(at.z * kPlace);
                out.push_back(static_cast<uint8_t>(corner.colour)), out.push_back(static_cast<uint8_t>(corner.colour >> 8));
                const bool card = !grows && corner.colour >> 24 & kIsCard;
                out.push_back(card ? uint8_t{255} : static_cast<uint8_t>(corner.colour >> 16));
                out.push_back(static_cast<uint8_t>(corner.colour >> 24));
                if (grows) {
                    const auto numbers = static_cast<uint32_t>(corner.u);
                    put16(numbers & 8191), put16(0);  // where it is on its leaf, and what tells that from others
                } else {
                    double u = 0, v = 0;
                    const bool painted = Paints::place(corner.u, corner.v, u, v);
                    put16(std::clamp(u, 0.0, 2000.0) * kPixel), put16(std::clamp(v, 0.0, 2000.0) * kPixel);
                    if (painted) out.back() = static_cast<uint8_t>(out.back() | 128);
                }
                put16(maker);
                out.push_back(grows), out.push_back(card);
                put16(0);
            }
        }
    };
    add(built.seen, false);
    add(built.behind, false);
    add(built.plants, true);
    return out;
}

// The game builds with one thread, and what it has made once it may keep for all that comes later. So the threads here take turns, in the order of the list:
// then a body is always the same, and the same functions have built it.
class Turns {
public:
    template <typename Make>
    void take(size_t number, Make&& make) {
        std::unique_lock<std::mutex> lock(mutex_);
        done_.wait(lock, [&] { return next_ == number; });
        make();
        next_++;
        done_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable done_;
    size_t next_ = 0;
};

struct Work {
    std::vector<Body> bodies;
    std::vector<std::string> told;
    Sources sources;
    std::string folder;
    std::string salt;     // of the names of all pictures
    std::string colours;  // that everything is made of
    std::atomic<size_t> next{0};
    Turns turns;
    std::atomic<int> failed{0};
    std::mutex reads;  // of the game's pages
    std::mutex names;
    std::set<std::string> written;
    std::map<std::string, Lines> lines;  // of all drawings by their names
};

bool write(Work& work, const std::string& path, const std::vector<uint8_t>& contents) {
    std::string error;
    if (write_soon(path, bytes(contents), error)) return true;
    fprintf(stderr, "%s: %s\n", path.c_str(), error.c_str());
    work.failed++;
    return false;
}
// Unless it is there, or somebody else is about to
template <typename Make>
void write_once(Work& work, const std::string& name, Make&& make) {
    {
        const std::lock_guard<std::mutex> lock(work.names);
        if (!work.written.insert(name).second) return;
    }
    const std::string path = work.folder + "/" + name;
    if (!file_size(path)) write(work, path, make());
}

// All sides of a body beside each other, or two of it as it is in the smallest quality. What the game itself shows is `plain`.
std::vector<uint8_t> strip_of(const Body& body, const Built& built, const Built& plain, const Built& all, const Paints& paints, const Pixels& drawing, const std::vector<int>& sights) {
    const Extent size = extent_of(all);
    Portrait how;
    how.side = kSide;
    how.middle = size.middle();
    how.scale = std::min(kSide * 0.86 / std::max(length(size.size()), 6.0), 7.0);
    how.left = body.drawing.x, how.top = body.drawing.y;
    how.right = how.left + (body.drawing.wide ? body.drawing.wide : drawing.width), how.bottom = how.top + (body.drawing.tall ? body.drawing.tall : drawing.height);
    const int count = static_cast<int>(sights.size());
    Pixels strip{kSide * count, kSide, std::vector<uint8_t>(static_cast<size_t>(kSide * kSide * count) * 4)};
    for (int i = 0; i < count; i++) {
        const int sight = sights[static_cast<size_t>(i)];
        take_portrait(sight == kAround ? plain : built, paints, how, sight_of(sight, body, all), strip, i * kSide, 0);
    }
    for (size_t i = 0; i < strip.rgba.size(); i++) {  // Colours that nobody can tell apart make the file larger.
        if (i % 4 != 3) strip.rgba[i] = static_cast<uint8_t>(std::min((strip.rgba[i] + 2) / 4 * 4, 255));
    }
    return write_png(strip);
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
    const auto add_tiles = [&tiles](const Drawing& one) {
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
        told += ",\"least\":[" + number(size.least.x) + "," + number(size.least.y) + "," + number(size.least.z) + "],\"most\":[" + number(size.most.x) + "," + number(size.most.y) + "," + number(size.most.z) + "]";
        const Judgement seen = judge(body, built, plain);
        told += ",\"judged\":[";
        for (const Rule& rule : kRuleTable) told += (&rule == kRuleTable ? "" : ",") + number(seen.*rule.number);
        // A page on the disk may load nothing but scripts and pictures, and what such a picture shows is closed to its viewer. So a shape is a script with both.
        const auto keep = [&](const Built& one, const std::vector<int>& by) {
            const std::vector<uint8_t> shape = shape_of(one, by);
            const std::string form = Name().add(shape).add(paints).finish();
            write_once(work, "shapes/" + form + ".js", [&] {
                const std::string packed = to_base64(bytes(zip(bytes(shape)))), picture = paints.width ? "data:image/png;base64," + to_base64(bytes(write_png(paints))) : "";
                const std::string script = "gotShape(\"" + form + "\",\"" + packed + "\",\"" + picture + "\")\n";
                return std::vector<uint8_t>(script.begin(), script.end());
            });
            return form;
        };
        Name look_name;
        look_name.add(work.salt).add(work.colours).add(place).add(tints).add(paints);
        for (const Built* const one : {&built, &simple, &plain, &rough}) look_name.add(one->seen).add(one->behind).add(one->plants);
        const std::string look = look_name.finish();
        told += "],\"look\":\"" + look + "\",\"shape\":\"" + keep(built, makers) + "\"";
        if (simple.faces()) told += ",\"low\":\"" + keep(simple, {}) + "\"";  // the same in the smallest quality, whose calls nobody has watched
        const Paints shown(paints);
        write_once(work, "pictures/" + look + ".png", [&] { return strip_of(body, built, plain, built, shown, drawing, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}); });
        write_once(work, "pictures/" + look + "-low.png", [&] { return strip_of(body, simple, rough, built, shown, drawing, {1, kAround}); });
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

}  // namespace

int main(int count, char** words) {
    if (count != 6) return fprintf(stderr, "bodies GAME PACK FOLDER LIST SALT\n"), 2;
    Work work;
    work.folder = words[3], work.salt = words[5];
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
    for (const Rule& rule : kRuleTable) all += (&rule == kRuleTable ? "[" : ",[") + quoted(rule.wrong) + "," + number(rule.most) + "]";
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
