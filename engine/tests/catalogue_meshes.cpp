// How clean the form of every body is, in both of its levels (catalogue/mesh.h, docs/BODIES.md). One that keeps a limit goes on keeping it. What is above a
// limit is in known_meshes.h, and there is never more of it than that. A new body has nothing that needs no judgement: what is never seen, runs through
// others or lies on them, meets in a fan, hangs in the air, leans or is only drawn later. `test_catalogue_meshes tell [WORD ...]` prints the numbers of all, or of those with such a name.
#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "carved.h"
#include "catalogue/mesh.h"
#include "known_meshes.h"
#include "system_checks.h"

#include "tests/model_pack.h"

using namespace beyond;

namespace {

using Both = std::array<Mesh, kLevels>;
using Counts = std::array<std::array<int, Mesh::kNumbers>, kLevels>;
constexpr Level kBoth[] = {Level::kNear, Level::kFar};

// The game builds with one thread, and in the order of the list. So the threads take turns with that, and measure at the same time.
std::vector<Both> measure_all(const std::vector<Body>& bodies) {
    std::vector<Both> all(bodies.size());
    std::mutex builds;
    size_t next = 0;
    const auto work = [&] {
        for (;;) {
            std::array<Built, kLevels> whole, drawn;
            size_t at = 0;
            {
                const std::lock_guard<std::mutex> lock(builds);
                if ((at = next++) >= bodies.size()) return;
                build_whole(bodies[at], true, whole[0]), build_whole(bodies[at], false, whole[1]);
                bodies[at].build(true, drawn[0]), bodies[at].build(false, drawn[1]);
            }
            for (const Level level : kBoth) {
                const auto number = static_cast<size_t>(level);
                whole[number].gather(), drawn[number].gather();
                all[at][number] = measure(bodies[at], whole[number], &drawn[number], level);
            }
        }
    };
    std::vector<std::thread> helpers;
    for (unsigned i = 1; i < std::max(std::thread::hardware_concurrency() / 2, 2u); i++) helpers.emplace_back(work);
    work();
    for (std::thread& one : helpers) one.join();
    return all;
}

std::map<std::string, Counts> read_known() {
    std::map<std::string, Counts> known;
    for (const KnownMesh& one : kKnownMeshes) {
        Counts& counts = known[one.name];
        for (size_t level = 0; level < counts.size(); level++) {
            std::istringstream words(one.levels[level]);
            std::string name;
            for (int count = 0; words >> name >> count;) {
                const auto limit = std::find_if(std::begin(kMeshLimits), std::end(kMeshLimits), [&](const MeshLimit& each) { return name == each.name; });
                check(limit != std::end(kMeshLimits), std::string(one.name) + " in known_meshes.h: there is no number \"" + name + "\"");
                if (limit != std::end(kMeshLimits)) counts[level][static_cast<size_t>(limit - kMeshLimits)] = count;
            }
        }
    }
    return known;
}

std::string what_of(const Body& body, Level level) { return body.name + (body.state.empty() ? "" : " (" + body.state + ")") + (level == Level::kNear ? "" : ", far level"); }
std::string rounded(double value) {
    char text[32];
    snprintf(text, sizeof text, "%.3g", value);
    return text;
}

void test_limits(const std::vector<Body>& bodies, const std::vector<Both>& all) {
    // Not all compilers agree on the last digits of a number, and so on one or two of its triangles.
    constexpr double kFew = 2, kPart = 0.05, kMuchBetter = 0.75;
    const std::map<std::string, Counts> known = read_known();
    std::map<std::string, Counts> worst;
    bool worse = false;
    for (size_t at = 0; at < bodies.size(); at++) {
        const std::string& name = bodies[at].name;
        const auto old = known.find(name);
        Counts& most = worst[name];
        for (const Level level : kBoth) {
            const auto number = static_cast<size_t>(level);
            const Mesh& mesh = all[at][number];
            for (int i = 0; i < Mesh::kNumbers; i++) {
                const MeshLimit& limit = kMeshLimits[i];
                const auto which = static_cast<size_t>(i);
                if (share_of(mesh, i) > most_of(mesh, level, i)) most[number][which] = std::max(most[number][which], mesh.numbers[i]);
                if (old == known.end() && !limit.is_plain) continue;
                const double fine = std::max(enough_of(mesh, level, i), old == known.end() ? 0.0 : old->second[number][which]);
                const double slack = i == Mesh::kFans || i == Mesh::kFloating ? 0 : std::max(kFew, fine * kPart);
                const bool is_good = mesh.numbers[i] <= fine + slack;
                worse = worse || !is_good;
                check(is_good, what_of(bodies[at], level) + ": " + rounded(share_of(mesh, i)) + " " + limit.wrong + ", " + std::to_string(mesh.numbers[i]) + " and not " + std::to_string(static_cast<int>(fine)));
            }
        }
    }
    for (const auto& [name, counts] : known) {
        const auto found = worst.find(name);
        check(found != worst.end(), "there is no " + name + " any more. `tools/beyond.py bodies --mended` takes it out of known_meshes.h");
        if (found == worst.end()) continue;
        std::string better;
        for (size_t level = 0; level < counts.size(); level++) {
            for (size_t i = 0; i < counts[level].size(); i++) {
                const int was = counts[level][i], is = found->second[level][i];
                if (was - is > kFew && is < was * kMuchBetter) better += (better.empty() ? " " : ", ") + std::string(kMeshLimits[i].name) + (level ? " in the far level " : " ") + std::to_string(was) + " -> " + std::to_string(is);
            }
        }
        check(better.empty(), name + " is better now. `tools/beyond.py bodies --mended` notes that in known_meshes.h:" + better);
    }
    if (worse) printf("`tools/beyond.py bodies NAME --mesh` shows where a form has become worse. If that has to stay, `bodies --done NAME \"what the next one should know\" --because \"why\"` notes it.\n");
}

int tell(const std::vector<Body>& bodies, const std::vector<Both>& all, int count, char** words) {
    printf("%-60s %10s", "", "triangles");
    for (const MeshLimit& limit : kMeshLimits) printf(" %8s", limit.name);
    for (size_t at = 0; at < bodies.size(); at++) {
        if (count && std::none_of(words, words + count, [&](const char* word) { return bodies[at].name.find(word) != std::string::npos; })) continue;
        for (const Level level : kBoth) {
            const Mesh& mesh = all[at][static_cast<size_t>(level)];
            printf("\n%-60s %10d", level == Level::kNear ? (bodies[at].name + " " + bodies[at].state).c_str() : "", mesh.triangles);
            for (int i = 0; i < Mesh::kNumbers; i++) printf(" %7d%s", mesh.numbers[i], share_of(mesh, i) > most_of(mesh, level, i) ? "!" : " ");
        }
    }
    printf("\n");
    return 0;
}

}  // namespace

int main(int count, char** words) {
    open_models();
    load_carved();
    const std::vector<Body> bodies = all_bodies();
    const std::vector<Both> all = measure_all(bodies);
    if (count > 1 && !std::strcmp(words[1], "tell")) return tell(bodies, all, count - 2, words + 2);
    test_limits(bodies, all);
    return result();
}
