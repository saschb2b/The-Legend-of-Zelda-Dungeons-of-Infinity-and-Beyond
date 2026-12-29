// Programs that read what somebody else may have made: saves, pictures, packages, the answers of a server. Each takes any bytes for such a file.
// Nothing in them may crash the engine, reach memory that is not its own, take long, or break a rule that the program names with must().
//
// With Clang each of them is a program of its own, which makes up files and learns from them what leads further (tools/fuzz.py). Everywhere else
// test_app_fuzz gives them some noise and the files in known/, with which something was wrong once.
#pragma once

#include "core/bytes.h"

namespace beyond {

void fuzz_additions(Bytes file);
void fuzz_answer(Bytes file);
void fuzz_archive(Bytes file);
void fuzz_cache(Bytes file);
void fuzz_controllers(Bytes file);
void fuzz_devices(Bytes file);
void fuzz_game(Bytes file);
void fuzz_home(Bytes file);
void fuzz_json(Bytes file);
void fuzz_models(Bytes file);
void fuzz_notes(Bytes file);
void fuzz_options(Bytes file);
void fuzz_picture(Bytes file);
void fuzz_releases(Bytes file);
void fuzz_save(Bytes file);
void fuzz_shaders(Bytes file);
void fuzz_sounds(Bytes file);
void fuzz_statistics(Bytes file);
void fuzz_unzip(Bytes file);

}  // namespace beyond
