// The build packs the rooms and floor plans in blocks (tools/packed.py). The scripts ask for them before the first step.
// JsonFiles opens a few blocks at a time while the first page is on screen. Older packs and tests can still supply JSON.
// For these only, the first line of a cache identifies its source. A cache can always be made again.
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
