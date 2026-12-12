#include <algorithm>

#include "stb.h"

int main() {
    stb::path("out").mkdirs();
    const stb::image img = stb::image::open("sharif.jpg").thumbnail(256, 256);

    // About 150 compact regions of similar color. The default method is SLICO.
    const stb::region_map regions = stb::superpixel(img, 150).run();
    stb::print("regions: ", regions.count());
    stb::print("the region of the top-left pixel: ", regions.region_of(0, 0));

    // The regions are drawn on a canvas, as an item like the texts and the shapes: the borders on the picture first...
    stb::canvas borders(img);
    borders.add_regions(regions).borders("red");
    borders.finish().write("out/borders.png");

    // ...and every region painted with its mean color.
    stb::canvas mean(img);
    mean.add_regions(regions).fill_mean();
    mean.finish().write("out/mean_color.png");

    // A border of any color and any width in pixels, centred on the edge between two regions.
    stb::canvas thick(img);
    thick.add_regions(regions).borders(3, stb::color(0, 255, 160));
    thick.finish().write("out/thick_borders.png");

    // Every region in a color of its own, to see the map itself.
    stb::canvas colorized(img);
    colorized.add_regions(regions).fill_colorize();
    colorized.finish().write("out/colorized.png");

    // What each region is made of: its size, its bounding box and its centroid. Here the largest one, and its mask.
    const std::vector<stb::component_stat> stats = regions.stats();
    const auto largest = std::max_element(stats.begin(), stats.end(), [](const auto& a, const auto& b) { return a.area < b.area; });
    const int id = int(largest - stats.begin());
    stb::print("the largest region is ", id, ": ", largest->area, " pixels, box ", largest->x, ",", largest->y, " ", largest->width, "x", largest->height);
    regions.mask(id).write("out/largest.png");

    // One region on its own, on the canvas: the largest one in a translucent red, with a border of its own, over the mean colors of all.
    stb::canvas highlight(img);
    highlight.add_regions(regions).fill_mean().region(id).fill(stb::color(255, 0, 0, 160)).borders(2, "white");
    highlight.finish().write("out/largest_highlight.png");

    // A different method and a squarer shape: SLIC with a higher compactness.
    const stb::region_map squarer = stb::superpixel(img, 150).method(stb::superpixel_method::slic).compactness(30.f).run();
    stb::canvas canvas(img);
    canvas.add_regions(squarer).borders(stb::color(255, 255, 0));
    canvas.finish().write("out/squarer.png");
    stb::print("regions with SLIC: ", squarer.count());
}
