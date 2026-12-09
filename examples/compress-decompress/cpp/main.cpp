#include <cstdint>
#include <string>
#include <vector>

#include "stb.h"

int main() {
    // Numbers are compressible, but not as much as a repeated sentence.
    std::string text;
    for (int i = 0; i < 20000; ++i) text += (i == 0 ? "" : ",") + std::to_string(i * i % 9973);
    const std::vector<std::uint8_t> bytes(text.begin(), text.end());

    // The level is zlib's: 1 is the fastest, 9 the smallest, 0 stores without compressing, -1 is the default (6).
    for (int level : {1, 6, 9}) {
        const std::vector<std::uint8_t> packed = stb::zlib_compress(bytes, level);
        stb::print("level ", level, ": ", bytes.size(), " -> ", packed.size(), " bytes");
    }

    // Decompression gives the bytes back, exactly.
    const std::vector<std::uint8_t> packed = stb::zlib_compress(bytes);
    stb::print("round trip exact: ", (stb::zlib_decompress(packed) == bytes ? "yes" : "no"));

    // A stream that is cut short, or damaged, is a decode error.
    try {
        stb::zlib_decompress(packed.data(), packed.size() - 4);
    } catch (const stb::decode_error&) {
        stb::print("truncated stream: decode error");
    }

    // The output is bounded: 64 MiB of zeros packs to a few dozen KiB, and a limit says no before the memory is used.
    const std::vector<std::uint8_t> zeros(std::size_t(64) << 20, 0);
    const std::vector<std::uint8_t> bomb = stb::zlib_compress(zeros, 9);
    stb::print("64 MiB of zeros packs to ", (bomb.size() >> 10), " KiB");
    try {
        stb::zlib_decompress(bomb, std::size_t(1) << 20);
    } catch (const stb::limit_error&) {
        stb::print("with a 1 MiB limit: limit error");
    }
}
