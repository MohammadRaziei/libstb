#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>

#include "stb.h"

// The mean value of all the channels, as a whole number.
static long mean(const stb::image& img) { return long(img.mean()); }

static const char* same(const stb::image& a, const stb::image& b) { return a.equal(b) ? "yes" : "no"; }

int main() {
    std::filesystem::create_directories("out");
    const stb::image camera = stb::image::open("camera.png");
    camera.write("out/original.png");

    // gamma(img, g) gives a new image and leaves img as it was.
    const stb::image copy = stb::gamma(camera, 1.8f);
    std::cout << "original after gamma: " << mean(camera) << " the copy: " << mean(copy) << "\n";

    // gamma_inplace(img, g) changes the pixels img already has: no second picture is made.
    stb::image work = camera.copy();
    stb::gamma_inplace(work, 1.8f);
    std::cout << "in place gives the same bytes: " << same(work, copy) << "\n";

    // gamma_inplace and levels_inplace return the image itself, so in place calls chain. Alpha is never changed.
    stb::levels_inplace(work, 0.1f, 0.9f).write("out/chained.png");
    std::cout << "chained: " << mean(work) << "\n";

    // The same for the morphology functions, on a mask.
    stb::image mask(stb::threshold(camera, std::uint8_t(stb::otsu_threshold(camera))));
    const stb::mat8u se = stb::structuring_element(stb::morph_shape::ellipse, 7);
    const stb::image eroded(stb::erode(mask, se));
    stb::erode_inplace(mask, se);
    std::cout << "erode in place gives the same bytes: " << same(mask, eroded) << "\n";
    mask.write("out/eroded.png");
}
