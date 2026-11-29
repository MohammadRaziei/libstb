#include <cstdint>
#include <filesystem>
#include <iostream>
#include <numeric>
#include <string>

#include "stb.h"

// The mean value of all the channels, as a whole number.
static long mean(const stb::image& img) {
    const std::size_t n = std::size_t(img.width()) * img.height() * img.channels();
    return long(std::accumulate(img.data(), img.data() + n, std::uint64_t{0}) / n);
}

int main() {
    std::filesystem::create_directories("out");
    const stb::image camera = stb::image::open("camera.png");
    std::cout << "original: " << mean(camera) << "\n";

    // Each call returns a new image. Brightness only changes in the default "luma" mode, so the colors of a photo do not shift.
    const auto report = [](const char* name, const stb::image& result) {
        result.write(std::string("out/") + name + ".png");
        std::cout << name << ": " << mean(result) << "\n";
    };
    report("equalize", stb::equalize(camera));  // every level used about as often
    report("auto_contrast", stb::auto_contrast(camera, 2.f));  // drop the darkest and brightest 2 percent, stretch the rest
    report("clahe", stb::clahe(camera, 3.f, 8));  // equalize each of 8 x 8 tiles, with the histogram cut at 3 times the mean
    report("gamma", stb::gamma(camera, 1.8f));  // above 1 brightens the middle
    report("levels", stb::levels(camera, 0.15f, 0.85f));  // 0.15 becomes black and 0.85 becomes white

    // Give one picture the tones of another: the histogram of the astronaut follows the one of the cat.
    const stb::image astronaut = stb::image::open("astronaut.png");
    const stb::image chelsea = stb::image::open("chelsea.png");
    const stb::image matched = stb::match_histogram(astronaut, chelsea);
    matched.write("out/matched.png");
    std::cout << "match_histogram: " << mean(astronaut) << " -> " << mean(matched) << ", the cat has " << mean(chelsea) << "\n";
}
