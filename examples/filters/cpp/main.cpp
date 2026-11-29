#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image img = stb::image::open("astronaut.png").thumbnail(256, 256);
    std::cout << std::fixed << std::setprecision(2);

    // Each filter returns a new image and leaves its input alone.
    const auto report = [&](const char* name, const stb::image& result) {
        result.write(std::string("out/") + name + ".png");
        std::cout << name << ": mean absolute change " << stb::mae(img, result) << "\n";
    };
    report("gaussian", stb::gaussian_blur(img, 3.f));  // sigma, in pixels
    report("box", stb::box_blur(img, 4));  // radius
    report("median", stb::median_filter(img, 2));  // radius
    report("bilateral", stb::bilateral_filter(img, 5, 3.f, 0.1f));  // radius, sigma_space, sigma_range (0 to 1)
    report("unsharp", stb::unsharp_mask(img, 2.f, 1.5f));  // sigma, amount
    report("pixelize", stb::pixelize(img, 12));  // block size

    // Canny finds edges: a gray mask, 255 on an edge, one pixel wide.
    const stb::image edges(stb::canny(img.convert(stb::pixel_format::gray), 0.1f, 0.2f, 1.f));
    edges.write("out/canny.png");

    // The edge mode says what lies outside the picture when a filter reaches past the border.
    const stb::image zero = stb::gaussian_blur(img, 10.f, stb::edge_mode::zero);
    const stb::image mirror = stb::gaussian_blur(img, 10.f, stb::edge_mode::mirror);
    std::cout << "zero against mirror at the border: " << stb::mae(zero, mirror) << "\n";
}
