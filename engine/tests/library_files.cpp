// Tries the functions for numbers, texts, lists, buffers, files, ini files and dates where no recording says what is right:
// GameMaker's manual does, or docs/LIBRARY.md. It reads a save file as GameMaker wrote it with the game's own scripts, too.
//
//     test_library_files REFERENCE FOLDER      the reference folder, and an empty folder to write to
#include <ctime>
#include <filesystem>

#include "core/base64.h"
#include "script/convert.h"
#include "script/packed.h"
#include "tests/archives.h"
#include "tests/library_engine.h"

using namespace beyond;

namespace {

// The kind of a value and the value itself: "number 5.00".
std::string show(const Value& value) {
    if (value.holds_real()) return "number " + std::to_string(value.real());
    return std::string(kind_name(value)) + " " + to_text(value);
}

class Tests : public TestEngine {
public:
    void expect(const char* name, std::initializer_list<Value> arguments, const Value& should_be) {
        std::string what = name;
        for (const Value& argument : arguments) what += " " + to_text(argument);
        check_same(show(call(name, arguments)), show(should_be), what);
    }
    void expect_error(const char* name, std::initializer_list<Value> arguments) { call(name, arguments, true); }

    std::string file(const char* name) {
        std::vector<uint8_t> bytes;
        check(files.read(name, bytes), std::string("there is no file ") + name);
        return {bytes.begin(), bytes.end()};
    }
    void write(const char* name, std::string_view text) {
        std::string error;
        check(files.write(name, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error), std::string(name) + ": " + error);
    }
};

const Value kUndefined;

// --- Lists and their relatives -----------------------------------------------------------------------------------------

// A list with the characters of a text.
Value list_of(Tests& test, const char* characters) {
    const Value list = test.call("ds_list_create");
    for (; *characters != 0; characters++) test.call("ds_list_add", {list, std::string_view(characters, 1)});
    return list;
}
std::string text_of(Tests& test, const Value& list) {
    std::string text;
    const int size = static_cast<int>(test.call("ds_list_size", {list}).real());
    for (int i = 0; i < size; i++) text += to_text(test.call("ds_list_find_value", {list, i})) + " ";
    return text;
}

void try_lists(Tests& test) {
    const Value list = list_of(test, "abc"), other = list_of(test, "xy");
    test.expect("ds_list_size", {list}, 3);
    test.expect("ds_list_find_value", {list, 3}, kUndefined);
    test.expect("ds_list_find_value", {list, -1}, kUndefined);
    test.expect("ds_list_find_value", {list, 1e30}, kUndefined);
    test.expect("ds_list_find_index", {list, "c"}, 2);
    test.expect("ds_list_find_index", {list, "C"}, -1);
    test.call("ds_list_delete", {list, 7});
    test.call("ds_list_delete", {list, -1});
    test.call("ds_list_replace", {list, 3, "no"});
    check_same(text_of(test, list), std::string("a b c "), "a list after changes outside of it");
    test.call("ds_list_insert", {list, 0, "0"});
    test.call("ds_list_insert", {list, 4, "e"});
    test.call("ds_list_insert", {list, -1, "no"});
    test.call("ds_list_set", {list, -1, "no"});
    test.call("ds_list_set", {list, 6, "g"});
    check_same(text_of(test, list), std::string("0 a b c e 0 g "), "ds_list_insert and ds_list_set");
    test.expect_error("ds_list_set", {list, 1e9, 1});
    test.call("ds_list_copy", {other, list});
    test.call("ds_list_clear", {list});
    test.expect("ds_list_empty", {list}, 1);
    test.expect("ds_list_empty", {other}, 0);
    test.call("ds_list_copy", {other, other});
    test.expect("ds_list_size", {other}, 7);

    // As a text and back, with everything that a list can hold.
    test.call("ds_list_add", {list, 1.25, "two", true, kUndefined, Value::int64(1) });
    const Value text = test.call("ds_list_write", {list});
    test.call("ds_list_read", {other, text});
    check_same(text_of(test, other), text_of(test, list), "ds_list_write and ds_list_read");
    test.call("ds_list_read", {other, "no list"});
    check_same(text_of(test, other), text_of(test, list), "a text that is no list");

    // The numbers of those that are gone are used again, the lowest first.
    const Value third = test.call("ds_list_create");
    test.call("ds_list_destroy", {other});
    test.call("ds_list_destroy", {list});
    test.expect("ds_exists", {list, 2}, false);
    test.expect("ds_exists", {third, 2}, true);
    test.expect("ds_list_create", {}, list);
    test.expect("ds_list_create", {}, other);
    test.expect_error("ds_list_size", {99});
    test.expect_error("ds_list_size", {-1});
    test.expect_error("ds_list_add", {"a text", 1});
    for (const Value& number : {list, other, third}) test.call("ds_list_destroy", {number});
    test.expect_error("ds_list_destroy", {third});

    // More than a list of the recordings has, and things that belong nowhere.
    const Value long_list = test.call("ds_list_create");
    for (int i = 0; i < 1000; i++) test.call("ds_list_add", {long_list, i * 7919 % 1000});
    test.call("ds_list_sort", {long_list, false});
    bool sorted = true;
    for (int i = 0; i < 1000; i++) sorted &= test.call("ds_list_find_value", {long_list, i}).real() == 999 - i;
    check(sorted, "ds_list_sort of 1000 numbers");
    for (int i = 0; i < 1000; i += 3) test.call("ds_list_set", {long_list, i, i % 2 ? Value("text") : i % 5 ? kUndefined : Value(std::nan(""))});
    test.call("ds_list_sort", {long_list, true});
    test.expect("ds_list_size", {long_list}, 1000);
    test.call("ds_list_destroy", {long_list});
}

void try_maps_and_queues(Tests& test) {
    const Value map = test.call("ds_map_create");
    test.expect("ds_map_find_first", {map}, kUndefined);
    test.expect("ds_map_add", {map, 1, "number"}, 1);
    test.expect("ds_map_add", {map, "1", "text"}, 1);
    test.expect("ds_map_add", {map, 1, "again"}, 0);
    test.call("ds_map_set", {map, kUndefined, "undefined"});
    test.expect("ds_map_find_value", {map, true}, "number");
    test.expect("ds_map_find_value", {map, "1"}, "text");
    test.expect("ds_map_find_value", {map, kUndefined}, "undefined");
    test.expect("ds_map_find_value", {map, 1.0000001}, kUndefined);
    test.expect("ds_map_exists", {map, std::nan("")}, 0);
    test.expect("ds_map_size", {map}, 3);
    test.call("ds_map_clear", {map});
    test.expect("ds_map_size", {map}, 0);
    test.call("ds_map_destroy", {map});
    test.expect_error("ds_map_size", {map});

    const Value queue = test.call("ds_queue_create");
    test.expect("ds_queue_dequeue", {queue}, kUndefined);
    test.call("ds_queue_enqueue", {queue, 1, 2, "three"});
    test.expect("ds_queue_head", {queue}, 1);
    test.expect("ds_queue_dequeue", {queue}, 1);
    test.expect("ds_queue_size", {queue}, 2);
    test.expect("ds_queue_dequeue", {queue}, 2);
    test.expect("ds_queue_dequeue", {queue}, "three");
    test.expect("ds_queue_empty", {queue}, 1);
    test.call("ds_queue_destroy", {queue});

    const Value priority = test.call("ds_priority_create");
    test.expect("ds_priority_find_min", {priority}, kUndefined);
    test.expect("ds_priority_delete_max", {priority}, kUndefined);
    const int priorities[] = {5, 3, 9, 3};
    for (int i = 0; i < 4; i++) test.call("ds_priority_add", {priority, i, priorities[i]});
    test.expect("ds_priority_find_min", {priority}, 1);
    test.expect("ds_priority_delete_max", {priority}, 2);
    test.expect("ds_priority_delete_min", {priority}, 1);
    test.expect("ds_priority_delete_min", {priority}, 3);
    test.expect("ds_priority_delete_min", {priority}, 0);
    test.call("ds_priority_destroy", {priority});
}

void try_grids(Tests& test) {
    // 0 1 2
    // 3 4 5
    const Value grid = test.call("ds_grid_create", {3, 2});
    for (int i = 0; i < 6; i++) test.call("ds_grid_set", {grid, i % 3, i / 3, i});
    test.expect("ds_grid_get", {grid, 2, 1}, 5);
    test.expect("ds_grid_get", {grid, 3, 0}, kUndefined);
    test.expect("ds_grid_get", {grid, 0, -1}, kUndefined);
    test.call("ds_grid_set", {grid, 0, 2, "outside"});
    test.expect("ds_grid_get_sum", {grid, 1, 1, 0, 0}, 8);
    test.expect("ds_grid_get_max", {grid, 0, 0, 1, 5}, 4);
    test.expect("ds_grid_get_max", {grid, 7, 7, 9, 9}, kUndefined);
    test.expect("ds_grid_value_exists", {grid, 0, 0, 2, 0, 3}, 0);
    test.expect("ds_grid_value_exists", {grid, -5, -5, 9, 9, 3}, 1);

    // The first two columns move over the last two, though they are the same grid.
    test.call("ds_grid_set_grid_region", {grid, grid, 0, 0, 1, 1, 1, 0});
    const int moved[] = {0, 0, 1, 3, 3, 4};
    for (int i = 0; i < 6; i++) test.expect("ds_grid_get", {grid, i % 3, i / 3}, moved[i]);
    // Only a part of the region lies in the grids.
    test.call("ds_grid_set_grid_region", {grid, grid, -1, -1, 0, 0, 1, 0});
    test.expect("ds_grid_get", {grid, 2, 1}, 0);
    test.expect("ds_grid_get", {grid, 1, 0}, 0);

    test.call("ds_grid_resize", {grid, 2, 3});
    test.expect("ds_grid_width", {grid}, 2);
    test.expect("ds_grid_height", {grid}, 3);
    test.expect("ds_grid_get", {grid, 0, 1}, 3);
    test.expect("ds_grid_get", {grid, 0, 2}, 0);

    test.call("ds_grid_clear", {grid, "a"});
    test.call("ds_grid_add", {grid, 0, 0, "b"});
    test.call("ds_grid_add", {grid, 1, 0, 5});
    test.call("ds_grid_add", {grid, 1, 0, 0.5});
    test.call("ds_grid_add", {grid, 9, 9, 5});
    test.expect("ds_grid_get", {grid, 0, 0}, "ab");
    test.expect("ds_grid_get", {grid, 1, 0}, 5.5);

    // Whole rows move, and those that are equal keep their order.
    for (int y = 0; y < 3; y++) test.call("ds_grid_set", {grid, 0, y, y == 1 ? 1 : 2}), test.call("ds_grid_set", {grid, 1, y, y});
    test.call("ds_grid_sort", {grid, 0, true});
    const int ascending[] = {1, 0, 2}, descending[] = {0, 2, 1};
    for (int y = 0; y < 3; y++) test.expect("ds_grid_get", {grid, 1, y}, ascending[y]);
    test.call("ds_grid_sort", {grid, 0, false});
    for (int y = 0; y < 3; y++) test.expect("ds_grid_get", {grid, 1, y}, descending[y]);
    test.call("ds_grid_sort", {grid, 5, true});
    test.call("ds_grid_destroy", {grid});
    test.expect_error("ds_grid_get", {grid, 0, 0});
    test.expect_error("ds_grid_create", {100000, 100000});

    const Value nothing = test.call("ds_grid_create", {0, 5});
    test.expect("ds_grid_get", {nothing, 0, 0}, kUndefined);
    test.call("ds_grid_shuffle", {nothing});
    test.call("ds_grid_sort", {nothing, 0, true});
    test.call("ds_grid_destroy", {nothing});
}

// --- Buffers -----------------------------------------------------------------------------------------------------------

void try_buffers(Tests& test) {
    // Every type with the smallest and largest it holds, and one more that loses its upper bytes.
    struct Type {
        int number, size;
        double lowest, highest, after;
    };
    const Type types[] = {{1, 1, 0, 255, 0},           {2, 1, -128, 127, -128},       {3, 2, 0, 65535, 0},
                          {4, 2, -32768, 32767, -32768}, {5, 4, 0, 4294967295.0, 0}, {6, 4, -2147483648.0, 2147483647, -2147483648.0}};
    const Value buffer = test.call("buffer_create", {16, 0, 1});
    for (const Type& type : types) {
        test.call("buffer_seek", {buffer, 0, 0});
        for (const double number : {type.lowest, type.highest, type.highest + 1}) test.expect("buffer_write", {buffer, type.number, number}, 0);
        test.expect("buffer_tell", {buffer}, 3 * type.size);
        test.call("buffer_seek", {buffer, 1, -3 * type.size});
        for (const double number : {type.lowest, type.highest, type.after}) {
            double read = 0;
            to_real(test.call("buffer_read", {buffer, type.number}), read);
            check_same(read, number, "buffer type " + std::to_string(type.number));
        }
    }
    check_same(show(test.call("buffer_read", {buffer, 5})), show(Value::int64(0)), "buffer_u32 is an int64");
    test.call("buffer_seek", {buffer, 0, 0});
    for (const double number : {0.1, 1e300}) {
        test.expect("buffer_write", {buffer, 9, number}, 0);
    }
    test.expect("buffer_write", {buffer, 1, 5}, -2);  // no room
    test.expect("buffer_tell", {buffer}, 16);
    test.expect("buffer_peek", {buffer, 0, 9}, 0.1);
    test.expect("buffer_peek", {buffer, 8, 9}, 1e300);
    test.expect("buffer_peek", {buffer, 16, 1}, kUndefined);
    test.expect("buffer_peek", {buffer, -1, 1}, kUndefined);
    test.expect("buffer_read", {buffer, 9}, 0);
    test.expect("buffer_read", {buffer, 11}, "");
    test.expect("buffer_seek", {buffer, 0, 99}, 16);
    test.expect("buffer_seek", {buffer, 1, -99}, 0);
    test.expect("buffer_seek", {buffer, 2, -4}, 12);
    test.expect_error("buffer_write", {buffer, 7, 1});
    test.expect_error("buffer_write", {buffer, 1, "text"});
    test.expect_error("buffer_read", {buffer, 99});
    test.call("buffer_delete", {buffer});
    test.expect("buffer_exists", {buffer}, false);
    test.expect_error("buffer_tell", {buffer});
    test.expect_error("buffer_create", {-1, 1, 1});
    test.expect_error("buffer_create", {2e9, 1, 1});

    // Every piece begins at a multiple of 4, and the buffer grows.
    const Value aligned = test.call("buffer_create", {1, 1, 4});
    test.call("buffer_write", {aligned, 1, 1});
    test.expect("buffer_tell", {aligned}, 1);
    test.call("buffer_write", {aligned, 11, "abc"});
    test.expect("buffer_tell", {aligned}, 8);
    test.call("buffer_write", {aligned, 13, "xy"});
    test.expect("buffer_get_size", {aligned}, 16);
    test.call("buffer_seek", {aligned, 0, 1});
    test.expect("buffer_read", {aligned, 11}, "abc");
    test.expect("buffer_read", {aligned, 13}, "xy");
    test.expect("buffer_tell", {aligned}, 10);
    // What was written goes into the file, not the room behind it.
    test.call("buffer_save", {aligned, "folder/aligned"});
    check_same(test.file("folder\\aligned"), std::string("\1\0\0\0abc\0xy", 10), "buffer_save");
    test.call("buffer_delete", {aligned});

    const Value wrapping = test.call("buffer_create", {4, 2, 1});
    for (int number = 1; number <= 6; number++) test.call("buffer_write", {wrapping, 1, number});
    test.expect("buffer_tell", {wrapping}, 2);
    test.expect("buffer_read", {wrapping, 1}, Value::int32(3));
    test.expect("buffer_seek", {wrapping, 1, -5}, 2);
    test.call("buffer_delete", {wrapping});

    // A text of a whole file is the file's own as long as nobody writes into the buffer.
    std::string error;
    const std::string line = "one line of a file";
    check(test.engine->files.write("line", {reinterpret_cast<const uint8_t*>(line.data()), line.size()}, error), error);
    const Value whole = test.call("buffer_load", {"line"});
    const Value first = test.call("buffer_read", {whole, 11});
    test.expect("buffer_tell", {whole}, static_cast<double>(line.size()));
    test.expect("buffer_read", {whole, 11}, "");
    test.call("buffer_seek", {whole, 0, 4});
    test.expect("buffer_read", {whole, 13}, "line of a file");
    test.expect("buffer_peek", {whole, 0, 13}, line);
    test.expect("buffer_peek", {whole, 0, 1}, Value::int32('o'));
    test.call("buffer_seek", {whole, 0, 0});
    test.expect("buffer_write", {whole, 1, 'O'}, 0);
    test.expect("buffer_get_size", {whole}, static_cast<double>(line.size()));
    test.call("buffer_seek", {whole, 0, 0});
    test.expect("buffer_read", {whole, 11}, "O" + line.substr(1));
    check_same(show(first), show(line), "a text stays when its buffer changes");
    test.call("buffer_write", {whole, 13, first});  // at the end, so it grows
    test.expect("buffer_get_size", {whole}, 2.0 * static_cast<double>(line.size()));
    test.call("buffer_save", {whole, "line"});
    check_same(test.file("line"), "O" + line.substr(1) + line, "buffer_save after buffer_load");
    test.call("buffer_delete", {whole});
    check_same(show(first), show(line), "a text stays when its buffer is gone");
    const Value parts = test.call("buffer_load", {"folder/aligned"});
    test.expect("buffer_read", {parts, 11}, "\1");
    test.expect("buffer_tell", {parts}, 2);
    test.expect("buffer_read", {parts, 13}, "");
    test.call("buffer_seek", {parts, 0, 4});
    test.expect("buffer_read", {parts, 11}, "abc");
    test.expect("buffer_read", {parts, 11}, "xy");
    test.call("buffer_delete", {parts});
    // The game's own level data ends with a 0.
    check(test.engine->files.write("line", {reinterpret_cast<const uint8_t*>(line.c_str()), line.size() + 1}, error), error);
    const Value closed = test.call("buffer_load", {"line"});
    test.expect("buffer_get_size", {closed}, static_cast<double>(line.size() + 1));
    test.expect("buffer_read", {closed, 13}, line);
    test.expect("buffer_tell", {closed}, static_cast<double>(line.size()));
    test.expect("buffer_read", {closed, 11}, "");
    test.expect("buffer_tell", {closed}, static_cast<double>(line.size() + 1));
    test.call("buffer_seek", {closed, 0, 0});
    test.expect("buffer_read", {closed, 11}, line);
    test.expect("buffer_tell", {closed}, static_cast<double>(line.size() + 1));
    test.call("buffer_write", {closed, 11, "more"});
    test.expect("buffer_peek", {closed, 0, 11}, line);
    test.expect("buffer_peek", {closed, static_cast<double>(line.size() + 1), 11}, "more");
    test.call("buffer_delete", {closed});
    check(test.engine->files.write("nothing", {}, error), error);
    const Value empty = test.call("buffer_load", {"nothing"});
    test.expect("buffer_get_size", {empty}, 0);
    test.expect("buffer_read", {empty, 11}, "");
    test.expect("buffer_read", {empty, 5}, Value::int64(0));
    test.call("buffer_write", {empty, 13, "abc"});
    test.expect("buffer_get_size", {empty}, 4);
    test.expect("buffer_peek", {empty, 0, 13}, "abc");
    test.call("buffer_delete", {empty});

    // Packed, as text and as a file.
    const Value loaded = test.call("buffer_load", {"options.ini"});
    const Value size = test.call("buffer_get_size", {loaded}), print = test.call("buffer_md5", {loaded, 0, size});
    const Value packed = test.call("buffer_compress", {loaded, 0, size});
    check(test.call("buffer_get_size", {packed}).real() < size.real(), "buffer_compress makes it smaller");
    const Value text = test.call("buffer_base64_encode", {packed, 0, test.call("buffer_get_size", {packed})});
    const Value copy = test.call("buffer_base64_decode", {text}), unpacked = test.call("buffer_decompress", {copy});
    test.expect("buffer_get_size", {unpacked}, size);
    test.expect("buffer_md5", {unpacked, 0, size}, print);
    test.expect("buffer_decompress", {loaded}, -1);
    // 64 MB are the most, whoever has packed them.
    for (const size_t more : {size_t{0}, size_t{1}}) {
        const std::vector<uint8_t> small = zip(view(std::vector<uint8_t>((64 << 20) + more)), Packing::kQuick);
        const Value large = test.call("buffer_base64_decode", {to_base64(view(small))}), out = test.call("buffer_decompress", {large});
        test.call("buffer_delete", {large});
        if (more > 0) {
            check(out.real() == -1, "a byte too much is unpacked");
        } else {
            test.expect("buffer_get_size", {out}, 64 << 20);
            test.call("buffer_delete", {out});
        }
    }
    test.expect("buffer_load", {"no such file"}, -1);
    test.expect("buffer_md5", {loaded, 0, 0}, "d41d8cd98f00b204e9800998ecf8427e");
    test.expect("buffer_md5", {loaded, 1e9, 5}, "d41d8cd98f00b204e9800998ecf8427e");
    for (const Value& number : {loaded, packed, copy, unpacked}) test.call("buffer_delete", {number});
}

// The edges of the blocks that both work on, compared with what Python gives for as many letters "a".
void try_hashes(Tests& test) {
    test.expect("md5_string_utf8", {"abc"}, "900150983cd24fb0d6963f7d28e17f72");
    test.expect("sha1_string_utf8", {"abc"}, "a9993e364706816aba3e25717850c26c9cd0d89d");
    struct Print {
        size_t size;
        const char *md5, *sha1;
    };
    const Print prints[] = {
        {0, "d41d8cd98f00b204e9800998ecf8427e", "da39a3ee5e6b4b0d3255bfef95601890afd80709"},
        {55, "ef1772b6dff9a122358552954ad0df65", "c1c8bbdc22796e28c0e15163d20899b65621d65a"},
        {56, "3b0c8ac703f828b04c6c197006d17218", "c2db330f6083854c99d4b5bfb6e8f29f201be699"},
        {63, "b06521f39153d618550606be297466d5", "03f09f5b158a7a8cdad920bddc29b81c18a551f5"},
        {64, "014842d480b571495a4a0363793f7367", "0098ba824b5c16427bd7a1122a5a442a25ec644d"},
        {65, "c743a45e0d2e6a95cb859adae0248435", "11655326c708d70319be2610e8a57d9a5b959d3b"},
        {1000, "cabe45dcc9ae5b66ba86600cca6b8ba8", "291e9a6c66994949b57ba5e650361e98fc36b1ba"},
    };
    for (const Print& print : prints) {
        const std::string text(print.size, 'a');
        test.expect("md5_string_utf8", {text}, print.md5);
        test.expect("sha1_string_utf8", {text}, print.sha1);
    }
}

// --- Files -------------------------------------------------------------------------------------------------------------

void try_files(Tests& test) {
    test.expect("file_exists", {"notes.txt"}, 0);
    test.expect("file_text_open_read", {"notes.txt"}, -1);
    const Value written = test.call("file_text_open_write", {"notes.txt"});
    test.call("file_text_write_string", {written, "first\nsecond\r\n"});
    test.call("file_text_write_real", {written, -1.5});
    test.call("file_text_write_real", {written, 20});
    test.call("file_text_writeln", {written});
    test.expect("file_exists", {"notes.txt"}, 0);  // only when it is closed
    test.expect("file_text_close", {written}, 1);
    check_same(test.file("notes.txt"), std::string("first\r\nsecond\r\n-1.500000 20.000000 \r\n"), "a text file");
    // A file that is not open is like an empty one, and nothing can be written to it.
    test.expect("file_text_close", {written}, 0);
    test.call("file_text_write_string", {written, "too late"});
    test.call("file_text_write_real", {written, 1});
    test.call("file_text_writeln", {written});
    test.expect("file_text_eof", {written}, 1);
    test.expect("file_text_read_string", {written}, "");
    test.expect("file_text_readln", {-1}, "");
    test.expect("file_text_read_real", {-1}, 0);

    const Value added = test.call("file_text_open_append", {"notes.txt"});
    test.call("file_text_write_string", {added, "end"});
    test.call("file_text_close", {added});
    const Value read = test.call("file_text_open_read", {"NOTES.txt"});
    test.expect("file_text_read_string", {read}, "first");
    test.expect("file_text_read_string", {read}, "");
    test.expect("file_text_readln", {read}, "\r\n");
    test.expect("file_text_readln", {read}, "second\r\n");
    test.expect("file_text_read_real", {read}, -1.5);
    test.expect("file_text_read_real", {read}, 20);
    test.expect("file_text_readln", {read}, " \r\n");
    test.expect("file_text_eof", {read}, 0);
    test.expect("file_text_readln", {read}, "end");
    test.expect("file_text_eof", {read}, 1);
    test.expect("file_text_readln", {read}, "");
    test.expect("file_text_read_string", {read}, "");
    test.expect("file_text_read_real", {read}, 0);
    test.call("file_text_close", {read});

    test.expect("file_copy", {"notes.txt", "folder\\copy.txt"}, 1);
    test.expect("file_rename", {"folder/copy.txt", "folder/other.txt"}, 1);
    check_same(test.file("folder/other.txt"), test.file("notes.txt"), "file_copy and file_rename");
    test.expect("directory_exists", {"folder"}, 1);
    test.expect("directory_exists", {"notes.txt"}, 0);
    test.expect("file_exists", {"folder"}, 0);
    test.expect("file_find_first", {"folder/*.txt", 0}, "other.txt");
    test.expect("file_find_next", {}, "");
    test.expect("file_find_first", {"folder/*", 0}, "aligned");
    test.expect("file_find_next", {}, "other.txt");
    test.expect("file_find_next", {}, "");
    test.expect("file_find_first", {"fold*", 0}, "");
    test.expect("file_find_first", {"fold*", 16}, "folder");
    test.call("file_find_close");
    test.expect("file_find_next", {}, "");
    test.expect("file_delete", {"notes.txt"}, 1);
    test.expect("file_delete", {"notes.txt"}, 0);
    test.expect("file_copy", {"notes.txt", "copy.txt"}, 0);
    test.expect("file_exists", {"options.ini"}, 1);  // of the game folder
    test.expect("file_exists", {"data\\controller_db\\sdl2.txt"}, 1);

    test.expect("filename_name", {"a\\b/c.d"}, "c.d");
    test.expect("filename_path", {"a\\b/c.d"}, "a\\b/");
    test.expect("filename_dir", {"a/b/"}, "a/b");
    test.expect("filename_ext", {""}, "");
    test.expect("filename_change_ext", {"noext", ".txt"}, "noext.txt");
}

void try_ini(Tests& test) {
    // The player's file: only the line that changed is another one, and at the end of the file its line gets an end.
    const std::string before = test.file("options.ini");
    test.call("ini_open", {"options.ini"});
    test.expect("ini_read_real", {"Audio", "MusicVol", 5}, 0.9);
    test.expect("ini_read_string", {"Windows", "Usex64", ""}, "True");
    test.expect("ini_read_real", {"Windows", "Usex64", 5}, 0);
    test.expect("ini_read_real", {"Audio", "musicvol", 5}, 5);
    test.expect("ini_read_string", {"audio", "MusicVol", "none"}, "none");
    test.expect("ini_section_exists", {"Preferences"}, 1);
    test.call("ini_write_real", {"Audio", "MusicVol", 0.25});
    test.call("ini_write_string", {"Audio", "New", "a=b"});
    test.call("ini_close");
    std::string after = before + "\r\n";
    const std::string old_line = "MusicVol=0.9\r\n", next_line = "SFXVol=1.0\r\n";
    after.replace(after.find(old_line), old_line.size(), "MusicVol=\"0.250000\"\r\n");
    after.insert(after.find(next_line) + next_line.size(), "New=\"a=b\"\r\n");
    check_same(test.file("options.ini"), after, "options.ini after a change");
    test.call("ini_open", {"options.ini"});
    test.expect("ini_read_real", {"Audio", "MusicVol", 5}, 0.25);
    test.expect("ini_read_string", {"Audio", "New", ""}, "a=b");
    test.call("ini_close");

    // Reading alone makes no file. The next ini_open closes the file before.
    test.call("ini_open", {"new.ini"});
    test.expect("ini_read_string", {"a", "b", "c"}, "c");
    test.call("ini_key_delete", {"a", "b"});
    test.call("ini_section_delete", {"a"});
    test.expect("ini_close", {}, "");
    test.expect("file_exists", {"new.ini"}, 0);
    test.call("ini_open", {"new.ini"});
    test.call("ini_write_real", {"one", "number", 3});
    test.call("ini_write_string", {"two", "text", "x"});
    test.call("ini_open", {"options.ini"});
    check_same(test.file("new.ini"), std::string("[one]\r\nnumber=\"3.000000\"\r\n[two]\r\ntext=\"x\"\r\n"), "a new ini file");
    test.call("ini_open", {"new.ini"});
    test.call("ini_section_delete", {"one"});
    test.expect("ini_section_exists", {"one"}, 0);
    test.expect("ini_key_exists", {"two", "text"}, 1);
    test.expect("ini_close", {}, "[two]\r\ntext=\"x\"\r\n");
    test.expect_error("ini_read_real", {"two", "text", 0});
    test.expect_error("ini_write_real", {"two", "text", 0});

    // Files that somebody has written by hand.
    test.write("odd.ini", "\xEF\xBB\xBFlost=1\n  [ a ] ; remark\n key = value ; more \n=nothing\nkey=second\nno equals\n\n[b\nkey=\"\"quoted\"\"\n[]\nempty=\"");
    test.call("ini_open", {"odd.ini"});
    test.expect("ini_read_string", {" a ", "key", ""}, "value ; more");
    test.expect("ini_read_string", {"", "empty", ""}, "\"");
    test.expect("ini_section_exists", {"b"}, 0);
    test.expect("ini_section_exists", {""}, 1);
    test.expect("ini_key_exists", {" a ", ""}, 0);
    test.call("ini_close");
}

// A save file as GameMaker's own player wrote it: the packed bytes are those of `language/buffers`. `folder` is where it lies.
void try_saves(Tests& test, const std::string& folder) {
    const char* const print = "aa7dcc0a2db93dd6399859e472ea438c";
    test.write("Users", "[?]\r\n?=\"Xzip by XGASOFT\"\r\n0=\"UserData\"\r\n[UserData]\r\nindex=\"0\"\r\n"
                        "data=\"eJxLTEpOTEpWqKisUkgcZY4yR5mjzFHmKHOUOcocSCYDAE6gGSY=\"\r\npath=\"\"\r\nreadonly=\"false\"\r\n");
    for (int turn = 0; turn < 2; turn++) {
        const Value buffer = test.call("xzip_read", {"Users", "UserData"});
        test.expect("buffer_get_size", {buffer}, 2201);
        test.expect("buffer_md5", {buffer, 0, 2201}, print);
        test.expect("xzip_write", {"Users", buffer, "UserData"}, true);  // the second turn reads what this wrote
        test.call("buffer_delete", {buffer});
    }
    test.expect("xzip_count", {"Users"}, 1);

    std::string error;
    const std::filesystem::path in_the_way = std::filesystem::path(folder) / "Users.new";
    std::filesystem::create_directory(in_the_way);
    test.expect("NovaSave_Trouble", {}, "");
    check(!test.files.settle(error), "nobody can write the players while a folder is in the way");
    test.expect("NovaSave_Trouble", {}, "refused");
    test.expect("file_exists", {"Users"}, 1);
    std::filesystem::remove(in_the_way);
    test.files.try_again();
    check(test.files.settle(error), "then they are written");
    test.expect("NovaSave_Trouble", {}, "");
}

// Files that our additions bring lie in their pack. The game reads them like all others.
void try_added(Tests& test) {
    const std::vector<uint8_t> pack = make_archive({{"additions.txt", {}}, {"buttons/names.txt", bytes_of("A\nB\n")}, {"setup/more.ini", bytes_of("[a]\nb=\"c\"\n")}});
    std::string error;
    test.expect("file_exists", {"buttons/names.txt"}, 0);
    check(test.files.set_added(view(pack), {"buttons/names.txt", "setup/more.ini"}, error), "set_added: " + error);
    test.expect("file_exists", {"buttons/names.txt"}, 1);
    test.expect("file_exists", {"Buttons\\Names.txt"}, 1);
    test.expect("file_exists", {"additions.txt"}, 0);
    const Value buffer = test.call("buffer_load", {"buttons/names.txt"});
    test.expect("buffer_get_size", {buffer}, 4);
    test.call("buffer_delete", {buffer});
    const Value text = test.call("file_text_open_read", {"buttons/names.txt"});
    test.expect("file_text_read_string", {text}, "A");
    test.call("file_text_close", {text});
    test.call("ini_open", {"setup/more.ini"});
    test.expect("ini_read_string", {"a", "b", ""}, "c");
    test.call("ini_close");
    test.files.set_added({}, {}, error);
    test.expect("file_exists", {"buttons/names.txt"}, 0);
}

// --- Dates -------------------------------------------------------------------------------------------------------------

// "Thu Mar  1 23:59:59 2001". Windows' strftime() has no way to say "a day of the month without 0 in front".
std::string in_english(const std::tm& time) {
    char start[20], end[20];
    strftime(start, sizeof start, "%a %b ", &time);
    strftime(end, sizeof end, " %H:%M:%S %Y", &time);
    return start + std::string(time.tm_mday < 10 ? " " : "") + std::to_string(time.tm_mday) + end;
}

// Large JSON files, read ahead or at once, and what is kept of them for the next start. Whatever happens to that, the scripts get it right.
void try_json_files(Tests& test, const std::string& folder) {
    const auto rooms = [](const std::string& last) {
        std::string json = "[";
        for (int n = 0; n < 9000; n++) json += "{\"name\":\"room " + std::to_string(n % 7) + "\",\"place\":[" + std::to_string(n) + ",-0.5,true,null]},";
        return json + "\"" + last + "\"]";
    };
    const auto offer = [&](const std::string& text, bool packed = false) {
        static std::vector<uint8_t> pack;
        std::string error;
        pack = make_archive({{"additions.txt", {}}, {"data/rooms", bytes_of(text), packed}});
        check(test.files.set_added({pack.data(), pack.size()}, {"data/rooms"}, error), "a file for the rooms: " + error);
    };
    const char* const name = "data\\rooms";
    const std::string path = folder + "/rooms.cache", json = rooms("first");
    const auto as_json = [&](const Value& value) { return to_text(test.call("json_stringify", {value})); };
    const auto read = [&] { return as_json(test.call("beyond_read_json", {name})); };
    const auto file = [&] {
        std::vector<uint8_t> bytes;
        read_file(path, bytes);
        return bytes;
    };
    const std::string right = as_json(test.call("json_parse", {json})), other = as_json(test.call("json_parse", {rooms("other")}));

    offer(json, true);
    check_same(read(), right, "a file that has to be unpacked");
    offer(json);
    check_same(read(), right, "one that does not");
    check(file_size(path) == 0, "without a folder nothing is kept");

    test.options.keep = folder;
    check_same(read(), right, "while it is kept");
    const std::vector<uint8_t> whole = file();
    check(whole.size() > 1000 && whole.size() < json.size() / 10, "it takes " + std::to_string(whole.size()) + " bytes");
    remove_file(path);
    test.call("beyond_expect_json", {name});
    int parts = 0;
    while (test.engine->json_files.work(0)) parts++;
    check(parts > 10, "it was read in " + std::to_string(parts) + " parts");
    check(file() == whole, "the file is the same if it is read ahead");
    check_same(read(), right, "what was read ahead");
    for (int some = 1; some < parts; some += parts / 5) {
        remove_file(path);
        test.call("beyond_expect_json", {name});
        for (int part = 0; part < some; part++) test.engine->json_files.work(0);
        check_same(read(), right, "what was read ahead in part");
        check(file() == whole, "it is kept then, too");
    }

    // A file that has something else in it, but says that it was made of the same: it is taken, so nobody has read the JSON again.
    offer(rooms("other"));
    check_same(read(), other, "the file is another one");
    const std::vector<uint8_t> changed = file();
    std::vector<uint8_t> wrong(whole.begin(), std::find(whole.begin(), whole.end(), '\n'));
    wrong.insert(wrong.end(), std::find(changed.begin(), changed.end(), '\n'), changed.end());
    std::string error;
    write_quickly(path, {wrong.data(), wrong.size()}, error);
    offer(json);
    check_same(read(), other, "what was kept is taken");
    const auto digit = std::find(wrong.begin(), wrong.end(), static_cast<uint8_t>('0' + kPackedForm));
    *digit = '1';
    write_quickly(path, {wrong.data(), wrong.size()}, error);
    check_same(read(), right, "it has another form");
    check(file() == whole, "it was kept again");
    test.options.crashed = true;
    write_quickly(path, {changed.data(), changed.size()}, error);
    check_same(read(), right, "after a crash what was kept is not taken");
    check(file() == whole, "it is made again then");
    test.options.crashed = false;

    TestDice dice;
    for (int n = 0; n < 100; n++) {
        std::vector<uint8_t> damaged = whole;
        damaged[dice.below(whole.size())] ^= static_cast<uint8_t>(1 + dice.below(255));
        if (n % 4 == 0) damaged.resize(dice.below(whole.size()));
        write_quickly(path, {damaged.data(), damaged.size()}, error);
        check(read() == right && file() == whole, "a damaged file");
    }
    remove_file(path);
    offer("[1,2]");
    check_same(read(), std::string("[1.0,2.0]"), "a small one");
    check(file_size(path) == 0, "something small was kept");

    // The text ends with the first 0, as for buffer_string.
    offer(json + std::string(1, '\0') + "}");
    check_same(read(), right, "a text with a 0 behind it");
    offer("[1,2");
    test.expect_error("beyond_read_json", {name});
    test.call("beyond_expect_json", {"data/nothing"});
    check(!test.engine->json_files.work(1), "there is nothing to do for a file that is not there");
    test.expect_error("beyond_read_json", {"data/nothing"});
    test.write("rooms.json", json);
    check_same(as_json(test.call("beyond_read_json", {"rooms.json"})), right, "one that the game has written");
    offer(json);
    remove_file(path);
    test.options.keep = folder + "/no/such/folder";
    check_same(read(), right, "a folder that is not there");
    test.options.keep.clear();
    test.files.set_added({}, {}, error);
}

void try_dates(Tests& test) {
    const std::time_t before = std::time(nullptr);
    const Value now = test.call("date_current_datetime");
    std::string text;
    bool same = false;  // the second may change in between
    for (std::time_t second = before; second <= before + 1; second++) {
        const std::tm local = *std::localtime(&second);
        text = in_english(local);
        same |= to_text(test.call("date_datetime_string", {now})) == text;
    }
    check(same, "the time now: " + to_text(test.call("date_datetime_string", {now})) + " instead of " + text);

    // Every day from 1970 to 2101 as in the calendar of the C library.
    int wrong = 0;
    for (int day = 0; day < 48000; day++) {
        const std::time_t noon = std::time_t{day} * 86400 + 43200;
        if (to_text(test.call("date_datetime_string", {25569.5 + day})) != in_english(*std::gmtime(&noon))) wrong++;
    }
    check(wrong == 0, std::to_string(wrong) + " days are wrong");

    const Value leap = test.call("date_create_datetime", {2000, 2, 29, 23, 59, 59});
    test.expect("date_datetime_string", {leap}, "Tue Feb 29 23:59:59 2000");
    test.expect("date_datetime_string", {test.call("date_inc_day", {leap, 366})}, "Thu Mar  1 23:59:59 2001");
    test.expect("date_datetime_string", {test.call("date_inc_day", {leap, 1})}, "Wed Mar  1 23:59:59 2000");
    test.expect("date_get_month", {test.call("date_create_datetime", {2023, 12, 31, 0, 0, 0})}, 12);
    test.expect("date_get_day", {test.call("date_create_datetime", {2023, 12, 31, 0, 0, 0})}, 31);
    test.expect("date_get_day", {test.call("date_create_datetime", {2024, 1, 1, 23, 59, 59})}, 1);
    test.expect("date_get_day", {leap}, 29);
    test.expect("date_get_day", {0}, 30);  // of December 1899, where the days begin
    test.expect("date_get_year", {test.call("date_create_datetime", {2024, 1, 1, 0, 0, 0})}, 2024);
    test.expect("date_get_year", {0}, 1899);
    test.expect("date_datetime_string", {-5}, "Sat Dec 30 00:00:00 1899");
    test.expect("date_get_year", {1e300}, 9999);
    test.expect("date_get_year", {std::nan("")}, 1899);
    test.expect("date_day_span", {5, 2.5}, 2.5);
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) return printf("test_library_files REFERENCE FOLDER\n"), 2;
    Tests test;
    if (!test.open(arguments[1], arguments[2])) return 1;
    try_lists(test);
    try_maps_and_queues(test);
    try_grids(test);
    try_buffers(test);
    try_hashes(test);
    try_files(test);
    try_ini(test);
    try_saves(test, arguments[2]);
    try_added(test);
    try_json_files(test, arguments[2]);
    try_dates(test);
    return result();
}
