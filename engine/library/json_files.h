// Large JSON files of the game, and what comes of them.
//
// The rooms are 47 MB of JSON: a slow handheld needs more than a second to get them from its memory card, and some more to read them. No picture
// could change for so long. So the scripts say as soon as the program starts which files they will want, and it reads those before the first
// step, a part at a time, while the first page goes on (App::prepare). What comes of them is kept for the next start. It takes 1 MB and a moment.
//
// The first line of a kept file says what it was made of, and in which form. If that is another one now, or if anything is wrong with the file,
// it counts as missing and is made again. So it can be deleted at any time.
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "library/options.h"
#include "script/memory.h"
#include "script/value.h"
#include "system/files.h"

namespace beyond {

class JsonFiles {
public:
    // It keeps something only if the options have a folder for that.
    JsonFiles(Memory& memory, const Files& files, const Options& options);
    ~JsonFiles();

    // The scripts will ask for this file.
    void expect(std::string_view name);
    // Goes on with those files for so many seconds, and a little longer. False if there is nothing left to do.
    bool work(double seconds);
    // What json_parse makes of a file. Whatever is still missing is done now. False with a reason if there is no such file, or if it is no JSON.
    bool take(std::string_view name, Value& value, std::string& error);

private:
    class Reading;
    Memory& memory_;
    const Files& files_;
    const Options& options_;
    std::vector<std::unique_ptr<Reading>> readings_;
};

}  // namespace beyond
