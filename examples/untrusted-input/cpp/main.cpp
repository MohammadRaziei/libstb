#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "stb.h"

// Decodes `data` and says what happened: every kind of failure is an exception you can name.
static void attempt(const std::string& what, const std::vector<std::uint8_t>& data, std::size_t max_bytes = stb::default_max_decode_bytes) {
    try {
        const stb::image img = stb::loader(data.data(), data.size()).max_bytes(max_bytes).run();
        stb::print(what, ": decoded ", img.width(), "x", img.height());
    } catch (const stb::limit_error&) {
        stb::print(what, ": limit error");
    } catch (const stb::decode_error&) {
        stb::print(what, ": decode error");
    }
}

int main() {
    std::ifstream file("chelsea.png", std::ios::binary);
    const std::vector<std::uint8_t> png((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    // A whole file in memory: the format is found from the bytes, not from a name.
    attempt("a real png", png);

    // The header alone: the size and the channels, with no pixel memory.
    const stb::image_info info = stb::image_info::read_bytes(png.data(), png.size());
    stb::print("the header says ", info.width, "x", info.height, ", ", info.channels(), " channels");

    // The limit counts the bytes the pixels would need, and it is checked from the header, before any pixel memory exists.
    stb::print("default limit: ", (stb::default_max_decode_bytes >> 20), " MiB");
    attempt("1 MiB limit", png, 1u << 20);
    attempt("1 KiB limit", png, 1u << 10);

    // What is not an image, or not all of one.
    attempt("garbage", std::vector<std::uint8_t>(100, 0));
    attempt("half a png", std::vector<std::uint8_t>(png.begin(), png.begin() + png.size() / 2));

    try {
        stb::image::open("no/such/file.png");
    } catch (const stb::io_error&) {
        stb::print("missing file: io error");
    }
}
