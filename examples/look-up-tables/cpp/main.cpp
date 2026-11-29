#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image camera = stb::image::open("camera.png");

    // A look-up table has one entry for every level, 0 to 255: the new value of each pixel that has that level.
    // It is a mat8u of 256 x 1.
    const auto table = [](auto f) {
        stb::mat8u t(256, 1);
        for (int v = 0; v < 256; ++v) t(v, 0) = std::uint8_t(f(v));
        return t;
    };
    const stb::mat8u invert = table([](int v) { return 255 - v; });
    const stb::mat8u posterize = table([](int v) { return v / 64 * 85; });  // four levels: 0, 85, 170, 255
    const stb::mat8u solarize = table([](int v) { return v < 128 ? v : 255 - v; });  // bright values are folded back
    const stb::mat8u smooth = table([](int v) { return v * v * (3 * 255 - 2 * v) / (255 * 255); });  // an S curve: more contrast in the middle
    stb::apply_lut(camera, invert).write("out/invert.png");
    stb::apply_lut(camera, posterize).write("out/posterize.png");
    stb::apply_lut(camera, solarize).write("out/solarize.png");
    stb::apply_lut(camera, smooth).write("out/smooth.png");

    // The same picture through the table of a built-in tone function: gamma() is a table.
    const stb::image by_function = stb::gamma(camera, 1.8f);
    const stb::image by_table = stb::apply_lut(camera, stb::gamma_lut(1.8f));
    const std::size_t n = std::size_t(camera.width()) * camera.height() * camera.channels();
    std::cout << "gamma(1.8) is apply_lut of gamma_lut(1.8): " << (std::equal(by_function.data(), by_function.data() + n, by_table.data()) ? "yes" : "no") << "\n";

    // Applying a table is the same work for any picture of the same depth, however slow the table was to make.
    const stb::image twice = stb::apply_lut(stb::apply_lut(camera, invert), invert);
    std::cout << "invert twice gives the picture back: " << (std::equal(twice.data(), twice.data() + n, camera.data()) ? "yes" : "no") << "\n";
}
