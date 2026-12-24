// Runs the whole program several times, without a window: beginnings that fail, the options for tests, and the end.
//
//     test_app_run REFERENCE FOLDER [PACKAGE ADDITIONS]    the reference folder and an empty folder to write to. With PortMaster's
//                                                          zeldadoi.zip and a pack of tools/additions.py also the original game
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include "app/app.h"
#include "core/png.h"
#include "system/platform.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

struct Run {
    int code = 0;    // the exit code
    int frames = 0;  // that came before the end
};

std::string reference, saves;

// Runs the program like main() does, with the recorded game or the one in another folder.
Run run(std::initializer_list<std::string> options, const std::string& folder = {}) {
    std::vector<std::string> texts = {"beyond", "--hidden", "--fast", "--screen", "320x240", "--saves", saves};
    texts.insert(texts.end(), options);
    texts.push_back(folder.empty() ? reference + "/game" : folder);
    std::vector<char*> arguments;
    for (std::string& text : texts) arguments.push_back(text.data());
    const auto app = std::make_unique<App>();
    Run run;
    run.code = app->start(static_cast<int>(arguments.size()), arguments.data());
    if (run.code != App::kGoesOn) return run;
    while (app->frame() && run.frames < 1000) run.frames++;
    run.code = app->stop();
    return run;
}

void write(const std::string& name, const std::string& text) {
    std::string error;
    check(write_file(saves + "/" + name, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error), "writes " + name + ": " + error);
}

// `ninth` is the picture after step 9. The last run writes to the standard output, which is a file first and the error output afterwards.
void check_film(const Pixels& ninth) {
    const std::string to = saves + "/film.rgba", out = saves + "/output.rgba";
    const size_t size = ninth.rgba.size();
    std::vector<uint8_t> film, output;
    check_same<int>(run({"--film", "0:5", saves + "/no-such-folder/film"}).code, App::kCannotStart, "a film in a folder that is not there");
    check_same<int>(run({"--game", "oracle.droid", "--steps", "20", "--film", "3:14:3", to}).code, App::kDone, "a film");
    check(read_file(to, film) && film.size() == 4 * size, "pictures after steps 3, 6, 9 and 12");
    check(film.size() == 4 * size && std::equal(ninth.rgba.begin(), ninth.rgba.end(), film.begin() + static_cast<std::ptrdiff_t>(2 * size)),
          "the third is that of step 9");
    const std::string heard = saves + "/film.pcm";
    std::vector<uint8_t> sound;
    check_same<int>(run({"--game", "oracle.droid", "--film-sound", saves + "/no-such-folder/film"}).code, App::kCannotStart, "its sound in a folder that is not there");
    check_same<int>(run({"--game", "oracle.droid", "--steps", "30", "--film-sound", heard}).code, App::kDone, "the sound of a film");
    check(read_file(heard, sound) && sound.size() == 30 * 800 * 4, "half a second of it for thirty steps");
    check(freopen(out.c_str(), "wb", stdout) != nullptr, "a file as standard output");
    check_same<int>(run({"--game", "oracle.droid", "--steps", "10", "--film", "9:20", "-"}).code, App::kDone, "a film on the standard output");
    print_line("This is not part of the film.");
    check(read_file(out, output) && output == ninth.rgba, "it has the picture and none of the game's lines");
}

// Makes the original game out of its package and runs it with our additions.
void run_original(const std::string& package, const std::string& additions) {
    const std::string folder = saves + "/original", old = "zeldadoi.port that is older";
    std::string error;
    check_same<int>(run({"--install", saves + "/no-such.zip"}, folder).code, App::kCannotStart, "a package that is not there");
    check(make_folder(folder, error), "a folder for the game: " + error);
    write("broken.zip", "PK and then nothing");
    write("original/zeldadoi.port", old);
    check_same<int>(run({"--install", saves + "/broken.zip"}, folder).code, App::kCannotStart, "a package that is damaged");
    std::vector<uint8_t> file, pack;
    check(read_file(folder + "/zeldadoi.port", file) && file == std::vector<uint8_t>(old.begin(), old.end()), "it changes nothing");
    check_same<int>(run({}, folder).code, App::kCannotStart, "a file that is not the original game");
    check_same<int>(run({"--install", package}, folder).code, App::kDone, "the package");

    check_same<int>(run({"--additions", saves + "/no-such.pack"}, folder).code, App::kCannotStart, "additions that are not there");
    check_same<int>(run({"--additions", saves + "/broken.zip"}, folder).code, App::kCannotStart, "additions that are damaged");
    if (!read_file(program_folder() + "beyond.pack", pack)) check_same<int>(run({}, folder).code, App::kCannotStart, "no additions");
    const Run one = run({"--additions", additions, "--strict", "--interpret", "--steps", "150"}, folder);
    check_same<int>(one.code, App::kDone, "the original with our additions");
    check_same(one.frames, 149, "the original with our additions, frames");
    check(read_file(additions, pack) && write_file(folder + "/beyond.pack", {pack.data(), pack.size()}, error), "copy the additions: " + error);
    check_same<int>(run({"--steps", "3"}, folder).code, App::kDone, "additions in the folder of the game");
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) {
        printf("test_app_run REFERENCE FOLDER [PACKAGE ADDITIONS]\n");
        return 2;
    }
    reference = arguments[1];
    saves = arguments[2];
    SDL_SetMainReady();

    check_same<int>(run({"--no-such-option"}).code, App::kCannotStart, "an option that does not exist");
    check_same<int>(run({"--game", "no-such.droid"}).code, App::kCannotStart, "a game file that is not there");
    write("broken.droid", "FORM and then nothing");
    check_same<int>(run({"--game", "broken.droid"}).code, App::kCannotStart, "a game file that is damaged");

    // The object oNovaStage of this copy runs the commands of nova-stage.txt and counts the steps in `Frame`.
    write("nova-stage.txt", "50 end\n");
    Run one = run({"--game", "oracle.droid", "--steps", "10", "--shots", "3,9", "--shots-to", saves});
    check_same<int>(one.code, App::kDone, "ten steps");
    check_same(one.frames, 9, "ten steps, frames before the last");
    std::vector<uint8_t> file;
    Pixels picture;
    check(read_file(saves + "/shot_9.png", file) && read_png({file.data(), file.size()}, picture) && picture.width == 320 && picture.height == 240,
          "the picture of a step");

    one = run({"--game", "oracle.droid", "--strict"});
    check_same<int>(one.code, App::kDone, "the game ends by itself");
    check_same(one.frames, 50, "in its step");
    one = run({"--game", "oracle.droid", "--strict", "--set", "oNovaStage.Frame=46@6"});
    check_same(one.frames, 10, "--set changes a variable at the end of a step");
    one = run({"--game", "oracle.droid", "--set", "oNovaStage.Next=-1@6", "--steps", "20"});
    check_same<int>(one.code, App::kDone, "a script error does not end the game");
    check_same(one.frames, 19, "a script error does not end the game, frames");
    one = run({"--game", "oracle.droid", "--strict", "--set", "oNovaStage.Next=-1@6"});
    check_same<int>(one.code, App::kScriptError, "a script error with --strict");
    check_same(one.frames, 7, "a script error with --strict, frames");
    if (count > 4) run_original(arguments[3], arguments[4]);
    check_film(picture);  // last, because from then on nothing goes to the standard output any more
    return result();
}
