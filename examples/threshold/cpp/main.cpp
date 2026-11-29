#include <algorithm>
#include <filesystem>
#include <iostream>

#include "stb.h"

// How many pixels of a mask are 255.
static long white(const stb::image& mask) {
    const std::size_t n = std::size_t(mask.width()) * mask.height();
    return long(std::count_if(mask.data(), mask.data() + n, [](std::uint8_t v) { return v != 0; }));
}

int main() {
    std::filesystem::create_directories("out");
    const stb::image camera = stb::image::open("camera.png");

    // A fixed level: 255 above it, 0 at or below it.
    const stb::image fixed(stb::threshold(camera, std::uint8_t(128)));
    fixed.write("out/fixed.png");
    std::cout << "level 128: " << white(fixed) << " white pixels\n";

    // Otsu's method looks for the level that best separates two groups of pixels.
    const int level = stb::otsu_threshold(camera);
    const stb::image otsu(stb::threshold(camera, std::uint8_t(level)));
    otsu.write("out/otsu.png");
    std::cout << "otsu level: " << level << " -> " << white(otsu) << " white pixels\n";

    // A local level: a pixel is white when it is brighter than the mean of its 31 x 31 neighbourhood, minus 5.
    const stb::image local(stb::adaptive_threshold(camera, 15, 5.f, stb::adaptive_method::mean));
    local.write("out/adaptive.png");
    std::cout << "adaptive: " << white(local) << " white pixels\n";

    // invert flips the result.
    const stb::image inverted(stb::threshold(camera, std::uint8_t(level), true));
    std::cout << "otsu and its inverse add up to " << white(otsu) + white(inverted) << " pixels of " << camera.width() * camera.height() << "\n";
}
