// What font::system_fonts() remembers between runs of a program: for every font file it has read, the faces that were in it,
// with the size and the modification time the file had then. The next run reads again only the files that are new or whose
// size or time changed. The settings (on or off, where) are one per process; see font_cache_settings in stb/font.hpp.
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "stb/font.hpp"
#include "stb/path.hpp"

namespace stb::detail::fontcache {

struct entry {
    std::int64_t size = 0;
    std::int64_t mtime = 0;       // nanoseconds since the epoch, only compared with what stat says now
    bool unreadable = false;      // a file that is not a font (or a WOFF2), so that it is not read again for nothing
    std::vector<font_face_info> faces;
};

// Keyed by the real path of the file (the text of the stb::path).
using index = std::unordered_map<std::string, entry>;

font_cache_settings settings();
void set_settings(const font_cache_settings& s);

// The user's cache folder of the platform plus "libstb"; empty when the platform gives none (no HOME).
stb::path default_directory();
// The index file for these settings; empty when they leave nowhere to put it.
stb::path file_for(const font_cache_settings& s);

// A file that is absent, damaged, of another format or written by another version of libstb gives an empty index: the
// cache is an optimisation and never an error.
index load(const stb::path& file);
// Written whole to a file of its own and renamed over the index (path::write_text_atomic), so another process reads the
// old index or the new one.
bool store(const stb::path& file, const index& entries);

// The size and the modification time of a file; false when it is not a file or cannot be asked.
bool stamp(const stb::path& file, std::int64_t& size, std::int64_t& mtime);

}  // namespace stb::detail::fontcache
