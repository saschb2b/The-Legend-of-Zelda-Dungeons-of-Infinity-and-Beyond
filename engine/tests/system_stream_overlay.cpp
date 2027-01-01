// The files OBS sees and the counts a saved room must not rewind. No game data required.
#include <SDL.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "system/files.h"
#include "system/quiet_files.h"
#include "system/stream_overlay.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

std::string read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

void exercise(const fs::path& root) {
    const auto saves = root / "saves", folder = root / "Custom/OBS";
    fs::create_directories(root / "game");
    std::ofstream(root / "game/game.droid") << "test";
    Files files;
    std::string error;
    check(files.open((root / "game").string(), saves.string(), error), "temporary player");
    QuietFiles writer(files);
    StreamOverlay stream;
    stream.begin(true);
    check(!stream.changed(1, 0, false, 0, "en") && !fs::exists(folder), "off leaves no files");
    files.seal(true);
    stream.enable(files, writer, true);
    check(!stream.on() && !fs::exists(folder), "a sealed game cannot start a stream");
    files.seal(false);
    if (files.custom_mode() != 2) return;

    stream.enable(files, writer, true);
    writer.wait();
    check(stream.on() && fs::exists(folder / "overlay.html") && fs::exists(folder / "best.txt"), "all sources ready before playing");
    stream.begin(true);
    check(stream.changed(1, 0, false, 0, "en") && stream.attempts() == 1, "first attempt");
    check(!stream.changed(1, 0, false, 0, "en"), "a still room needs no work");
    check(stream.changed(4, 1, false, 0, "en") && stream.deepest() == 4, "floor reached");
    stream.begin(false);
    check(stream.changed(4, 1, false, 0, "en") && stream.attempts() == 1, "continued without counting twice");
    stream.begin(true);
    check(stream.changed(1, 0, false, 0, "en") && stream.attempts() == 2 && stream.deepest() == 4, "start over keeps the deepest floor");
    check(stream.changed(1, 0, true, 0, "en") && stream.changed(1, 0, true, 0, "fr"), "path and language refresh");
    stream.show(writer, {"1", "Étage", "hero", "a\nb", "2", "4", "0", ""});
    writer.write("stairs-0", "save");
    writer.wait();
    check(read(folder / "location.txt") == "Étage" && read(folder / "challenges.txt") == "a\nb", "plain UTF-8 lines");
    check(read(folder / "run.js").find("Étage") == std::string::npos, "translation cannot become script");
    check(writer.read("stairs-0") == "save" && fs::exists(saves / "stairs-0") && !fs::exists(saves / "OBS"), "separate from saves");

    stream.enable(files, writer, false);
    writer.wait();
    check(!stream.on() && stream.deepest() == 0 && stream.attempts() == 0, "off resets the session");
    check(read(folder / "run.js") == R"(show(["","","","","","","",""]);)" && read(folder / "location.txt").empty(), "off clears both sources");
    stream.enable(files, writer, true);
    check(stream.changed(6, 1, false, 0, "en") && stream.attempts() == 1, "switching on in Pause");
    stream.enable(files, writer, false);
    writer.wait();

    const auto other = root / "elsewhere";
    std::ofstream(other) << "leave alone";
    check(!Files::write_stream(saves.string(), "../../elsewhere", "bad"), "no paths");
    std::error_code ignored;
    fs::create_symlink(fs::absolute(other), folder / "test.new", ignored);
    if (!ignored) check(!Files::write_stream(saves.string(), "test", "bad") && read(other) == "leave alone", "no linked temporary files");
    fs::remove_all(folder);
    std::ofstream(folder) << "somebody's file";
    stream.enable(files, writer, true);
    check(!stream.on() && stream.failed() && read(folder) == "somebody's file", "unavailable destination leaves switch off");
}

}  // namespace

int main() {
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    check(SDL_Init(SDL_INIT_VIDEO) == 0, "desktop for the test");
    const fs::path root("test_system_stream_overlay.tmp");
    fs::remove_all(root);
    exercise(root);
    fs::remove_all(root);
    SDL_Quit();
    return result();
}
