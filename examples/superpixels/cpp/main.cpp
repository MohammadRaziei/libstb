#include <algorithm>

#include "stb.h"

int main() {
    stb::path("out").mkdirs();
    const stb::image img = stb::image::open("sharif.jpg").thumbnail(256, 256);

    // About 150 compact regions of similar color. The default method is SLICO.
    const stb::region_map regions = stb::superpixel(img, 150).run();
    stb::print("regions: ", regions.count());
    stb::print("the region of the top-left pixel: ", regions.label(0, 0));

    // The borders drawn on the picture, and every region painted with its mean color.
    regions.borders().draw(img).write("out/borders.png");
    regions.mean_color(img).write("out/mean_color.png");

    // A border of any color and any width in pixels, centred on the edge between two regions.
    regions.borders().color(stb::color(0, 255, 160)).width(3).draw(img).write("out/thick_borders.png");

    // Every region in a color of its own, to see the map itself.
    regions.colorize().write("out/colorized.png");

    // What each region is made of: its size, its bounding box and its centroid. Here the largest one, and its mask.
    const std::vector<stb::component_stat> stats = regions.stats();
    const auto largest = std::max_element(stats.begin(), stats.end(), [](const auto& a, const auto& b) { return a.area < b.area; });
    const int id = int(largest - stats.begin());
    stb::print("the largest region is ", id, ": ", largest->area, " pixels, box ", largest->x, ",", largest->y, " ", largest->width, "x", largest->height);
    regions.mask(id).write("out/largest.png");

    // A different method and a squarer shape: SLIC with a higher compactness.
    const stb::region_map squarer = stb::superpixel(img, 150).method(stb::superpixel_method::slic).compactness(30.f).run();
    squarer.borders().color(stb::color(255, 255, 0)).draw(img).write("out/squarer.png");
    stb::print("regions with SLIC: ", squarer.count());
}
