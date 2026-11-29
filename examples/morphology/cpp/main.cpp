#include <algorithm>
#include <filesystem>
#include <iostream>
#include <string>

#include "stb.h"

static long white(const stb::image& image) {
    const std::size_t n = std::size_t(image.width()) * image.height();
    return long(std::count_if(image.data(), image.data() + n, [](std::uint8_t v) { return v != 0; }));
}

int main() {
    std::filesystem::create_directories("out");
    const stb::image camera = stb::image::open("camera.png");
    const stb::image mask(stb::threshold(camera, std::uint8_t(stb::otsu_threshold(camera))));
    mask.write("out/mask.png");

    // The structuring element is the neighbourhood every pixel looks at: here an ellipse, 7 pixels across.
    const stb::mat8u se = stb::structuring_element(stb::morph_shape::ellipse, 7);

    std::cout << "mask: " << white(mask) << " white pixels\n";
    const auto report = [](const char* name, const stb::image& result) {
        result.write(std::string("out/") + name + ".png");
        std::cout << name << ": " << white(result) << "\n";
    };
    report("erode", stb::image(stb::erode(mask, se)));  // white shrinks: small white specks disappear
    report("dilate", stb::image(stb::dilate(mask, se)));  // white grows: small black holes disappear
    report("open", stb::image(stb::morph_open(mask, se)));  // erode then dilate: removes specks, keeps the shape
    report("close", stb::image(stb::morph_close(mask, se)));  // dilate then erode: fills holes, keeps the shape
    report("gradient", stb::image(stb::morph_gradient(mask, se)));  // dilate minus erode: the outline

    // On a gray picture the same calls work on the levels: the top hat keeps what is brighter than its surroundings.
    stb::image(stb::top_hat(camera, stb::structuring_element(stb::morph_shape::rect, 15))).write("out/top_hat.png");
}
