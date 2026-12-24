// The versions of the game that have been released, as GitHub lists them: docs/PLATFORMS.md, "Updates".
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace beyond {

using Version = std::array<int, 3>;  // newer ones are larger

// "2.3.0". False if it is anything else.
bool read_version(std::string_view text, Version& version);
std::string text_of(const Version& version);

// A file of a release.
struct ReleaseFile {
    std::string name, address;
    uint64_t size = 0;
    std::string checksum;  // SHA-256 in 64 letters
};

struct Release {
    Version version = {};
    std::string page;   // its address, for a browser
    std::string notes;  // Markdown
    std::vector<ReleaseFile> files;

    const ReleaseFile* find(std::string_view name) const;
};

// Reads the answer of GitHub's API. Drafts, previews and what has no number like v2.3.0 are left out, and so are files that did not
// arrive there completely or have no checksum. The newest comes first. False if it is no such answer.
bool read_releases(std::string_view json, std::vector<Release>& releases);

// What has changed after `installed` up to and with `available`, the newest first, as plain_text() makes it. Each release begins with
// a line like "# 2.3.0", and one that says nothing is left out. Without a number for `installed` only the notes
// of `available` are of any use.
std::string notes_between(const std::vector<Release>& releases, const Version* installed, const Version& available);

}  // namespace beyond
