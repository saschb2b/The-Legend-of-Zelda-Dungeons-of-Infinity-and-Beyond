// The versions of the game that have been released, as GitHub lists them: docs/PLATFORMS.md, "Updates".
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace beyond {

// The three numbers, the stage on the way to them (-2 beta, -1 rc, 0 none any more) and how many of that stage there were. So newer ones
// are larger: 2.2.4 < 3.0.0-beta.2 < 3.0.0-beta.10 < 3.0.0-rc.1 < 3.0.0 < 3.0.1-beta.1.
using Version = std::array<int, 5>;

// "3.0.0", "3.0.0-beta.2" or "3.0.0-rc.1". False if it is anything else.
bool read_version(std::string_view text, Version& version);
std::string text_of(const Version& version);
// Whether it has a stage.
bool is_preview(const Version& version);

// A file of a release.
struct ReleaseFile {
    std::string name, address;
    uint64_t size = 0;
    std::string checksum;  // SHA-256 in 64 letters
};

struct Release {
    Version version = {};
    bool preview = false;  // it has a stage, or GitHub calls it a pre-release
    std::string page;   // its address, for a browser
    std::string notes;  // Markdown
    std::vector<ReleaseFile> files;

    const ReleaseFile* find(std::string_view name) const;
    // Whether a program of this version hears of it. Previews are only for who plays one already. Null is a program without a number.
    bool is_for(const Version* installed) const;
};

// Reads the answer of GitHub's API. Drafts and what has no number like v3.0.0 or v3.0.0-beta.2 are left out, and so are files that did
// not arrive there completely or have no checksum. The newest comes first. False if it is no such answer.
bool read_releases(std::string_view json, std::vector<Release>& releases);

// What has changed after `installed` up to and with `available`, the newest first, as plain_text() makes it. Each release begins with
// a line like "# 2.3.0", and one that says nothing or is not for `installed` is left out. Without a number for `installed` only the
// notes of `available` are of any use.
std::string notes_between(const std::vector<Release>& releases, const Version* installed, const Version& available);

}  // namespace beyond
