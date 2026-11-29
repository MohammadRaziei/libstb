#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image img = stb::image::open("astronaut.png").thumbnail(256, 256);

    // About 150 compact regions of similar color. The default method is SLICO.
    const stb::superpixel_map regions = stb::superpixel(img, 150).run();
    std::cout << "regions: " << regions.count() << "\n";
    std::cout << "the region of the top-left pixel: " << regions.label(0, 0) << "\n";

    // The borders drawn on the picture, and every region painted with its mean color.
    regions.overlay(img).write("out/borders.png");
    regions.mean_color(img).write("out/mean_color.png");

    // A different method and a squarer shape: SLIC with a higher compactness.
    const stb::superpixel_map squarer = stb::superpixel(img, 150).method(stb::superpixel_method::slic).compactness(30.f).run();
    squarer.overlay(img, stb::color(255, 255, 0)).write("out/squarer.png");
    std::cout << "regions with SLIC: " << squarer.count() << "\n";
}
