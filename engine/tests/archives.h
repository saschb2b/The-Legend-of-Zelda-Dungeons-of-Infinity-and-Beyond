// Makes ZIP files for tests, also wrong ones.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/zip.h"
#include "tests/files.h"

namespace beyond {

inline std::vector<uint8_t> bytes_of(std::string_view text) { return {text.begin(), text.end()}; }

struct ArchivedFile {
    std::string name;
    std::vector<uint8_t> contents;
    bool packed = false;
    // What a test may do wrong. The numbers are added to the right ones.
    int flags = 0, method = 0, size = 0, packed_size = 0, checksum = 0, at = 0;
};

inline void add(std::vector<uint8_t>& out, uint32_t number, int bytes) {
    for (; bytes > 0; --bytes, number >>= 8) out.push_back(static_cast<uint8_t>(number));
}
inline void add(std::vector<uint8_t>& out, const std::vector<uint8_t>& more) { out.insert(out.end(), more.begin(), more.end()); }

// `extra` is the size of the additional field that every file gets. The list has one that is twice as large.
inline std::vector<uint8_t> make_archive(const std::vector<ArchivedFile>& files, const std::string& comment = "", size_t extra = 0) {
    std::vector<uint8_t> out, list;
    for (const ArchivedFile& file : files) {
        std::vector<uint8_t> data = file.contents;
        if (file.packed) {
            data = zip(view(file.contents));
            data = {data.begin() + 2, data.end() - 4};  // without what makes it a zlib stream
        }
        const size_t at = out.size() + static_cast<size_t>(file.at);
        std::vector<uint8_t> fields;  // that both have
        add(fields, static_cast<uint32_t>(file.flags), 2);
        add(fields, static_cast<uint32_t>((file.packed ? 8 : 0) + file.method), 2);
        add(fields, 0x5A215A21, 4);  // a time
        add(fields, crc32(view(file.contents)) + static_cast<uint32_t>(file.checksum), 4);
        add(fields, static_cast<uint32_t>(data.size()) + static_cast<uint32_t>(file.packed_size), 4);
        add(fields, static_cast<uint32_t>(file.contents.size()) + static_cast<uint32_t>(file.size), 4);
        add(fields, static_cast<uint32_t>(file.name.size()), 2);
        add(out, 0x04034B50, 4);
        add(out, 20, 2);
        add(out, fields);
        add(out, static_cast<uint32_t>(extra), 2);
        add(out, bytes_of(file.name));
        add(out, std::vector<uint8_t>(extra, 7));
        add(out, data);

        add(list, 0x02014B50, 4);
        add(list, 0x0314, 2);
        add(list, 20, 2);
        add(list, fields);
        add(list, static_cast<uint32_t>(2 * extra), 2);
        add(list, 3, 2);  // a comment
        add(list, std::vector<uint8_t>(8, 0));
        add(list, static_cast<uint32_t>(at), 4);
        add(list, bytes_of(file.name));
        add(list, std::vector<uint8_t>(2 * extra, 9));
        add(list, bytes_of("???"));
    }
    const size_t list_at = out.size();
    add(out, list);
    add(out, 0x06054B50, 4);
    add(out, 0, 4);
    add(out, static_cast<uint32_t>(files.size()), 2);
    add(out, static_cast<uint32_t>(files.size()), 2);
    add(out, static_cast<uint32_t>(list.size()), 4);
    add(out, static_cast<uint32_t>(list_at), 4);
    add(out, static_cast<uint32_t>(comment.size()), 2);
    add(out, bytes_of(comment));
    return out;
}

}  // namespace beyond
