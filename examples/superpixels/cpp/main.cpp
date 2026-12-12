#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "stb.h"

int main() {
    stb::path("out").mkdirs();

    // Step 1. The picture. A thumbnail keeps the example quick: the regions are found on any size.
    const stb::image img = stb::image::open("sharif.jpg").thumbnail(256, 256);
    stb::print("picture: ", img.width(), " x ", img.height());
    img.write("out/input.png");

    // Step 2. Cut it into about 150 compact regions of similar color. The default method is SLICO.
    const stb::region_map regions = stb::superpixel(img, 150).run();
    stb::print("regions: ", regions.count());
    stb::print("the region of the top-left pixel: ", regions.region_of(0, 0));
    stb::print("the labels: (", regions.labels().height(), ", ", regions.labels().width(), ")");  // one region number for every pixel, (height, width)

    // Step 3. The borders between the regions, drawn on a canvas. With no argument: one pixel wide, in the canvas color (black).
    {
        stb::canvas c(img);
        c.add_regions(regions).borders();
        c.finish().write("out/borders_default.png");
    }

    // The color is a name...
    {
        stb::canvas c(img);
        c.add_regions(regions).borders("red");
        c.finish().write("out/borders.png");
    }

    // ...or "#rrggbb" (stb::color(0, 255, 160) is the same color)...
    {
        stb::canvas c(img);
        c.add_regions(regions).borders("#00ffa0");
        c.finish().write("out/borders_hex.png");
    }

    // ...and a fourth number is its alpha: 128 lets half of the picture through.
    {
        stb::canvas c(img);
        c.add_regions(regions).borders(stb::color(255, 255, 0, 128));
        c.finish().write("out/borders_translucent.png");
    }

    // The width comes first, in pixels, centred on the edge between two regions.
    {
        stb::canvas c(img);
        c.add_regions(regions).borders(3, "#00ffa0");
        c.finish().write("out/thick_borders.png");
    }

    {
        stb::canvas c(img);
        c.add_regions(regions).borders(6, "white");
        c.finish().write("out/borders_width_6.png");
    }

    // Step 4. Fill the regions: every region in the mean color of the picture below it...
    {
        stb::canvas c(img);
        c.add_regions(regions).fill_mean();
        c.finish().write("out/mean_color.png");
    }

    // ...with the borders on top of it...
    {
        stb::canvas c(img);
        c.add_regions(regions).fill_mean().borders(1, "white");
        c.finish().write("out/mean_color_borders.png");
    }

    // ...or every region in a color of its own, to see the map itself...
    {
        stb::canvas c(img);
        c.add_regions(regions).fill_colorize();
        c.finish().write("out/colorized.png");
    }

    // ...or in the colors of your own palette (region r gets palette[r % 5]).
    {
        stb::canvas c(img);
        c.add_regions(regions).fill_colorize(std::vector<stb::color>{"#264653", "#2a9d8f", "#e9c46a", "#f4a261", "#e76f51"});
        c.finish().write("out/palette.png");
    }

    // opacity() makes the item see-through, so the picture shows below the colors.
    {
        stb::canvas c(img);
        c.add_regions(regions).fill_colorize().opacity(0.45f);
        c.finish().write("out/colorized_overlay.png");
    }

    // Step 5. One region. What each region is made of: its size, its bounding box and its centroid. Here the largest one.
    const std::vector<stb::component_stat>& stats = regions.stats();  // one component_stat per region: area, x, y, width, height, cx, cy
    const auto biggest = std::max_element(stats.begin(), stats.end(), [](const auto& a, const auto& b) { return a.area < b.area; });
    const int largest = int(biggest - stats.begin());
    stb::print("the largest region is ", largest, ": ", biggest->area, " pixels, box ", biggest->x, ",", biggest->y, " ", biggest->width, "x", biggest->height);
    regions.mask(largest).write("out/largest.png");  // a gray picture, 255 inside the region

    // One region on its own on the canvas: translucent red with a border of its own, over the mean colors of all.
    {
        stb::canvas c(img);
        c.add_regions(regions).fill_mean().region(largest).fill(stb::color(255, 0, 0, 160)).borders(2, "white");
        c.finish().write("out/largest_highlight.png");
    }

    // The region under a pixel: its number, and fill_region() paints it and goes on with the item.
    const int window = regions.region_of(180, 110);
    stb::print("the region of pixel (180, 110): ", window, ", ", stats[std::size_t(window)].area, " pixels");
    {
        stb::canvas c(img);
        c.add_regions(regions).borders(1, "white").fill_region(window, stb::color(255, 0, 0, 160));
        c.finish().write("out/pixel_region.png");
    }

    // Which regions touch it: neighbors() lists them, and regions() styles all of them at once.
    const std::vector<int>& touching = regions.neighbors(window);
    std::string touching_list;
    for (const int r : touching) touching_list += (touching_list.empty() ? "" : ", ") + std::to_string(r);
    stb::print("the region ", window, " touches ", touching.size(), " regions: [", touching_list, "]");
    {
        stb::canvas c(img);
        c.add_regions(regions).borders(1, "white").regions(touching).fill(stb::color(0, 120, 255, 140)).region(window).fill(stb::color(255, 0, 0, 160));
        c.finish().write("out/pixel_neighbors.png");
    }

    // All the pairs that touch, with the length of their common border: the graph of the regions.
    const std::vector<stb::region_edge>& edges = regions.adjacency();
    const auto longest = std::max_element(edges.begin(), edges.end(), [](const auto& a, const auto& b) { return a.length < b.length; });
    stb::print(edges.size(), " pairs of regions touch, the longest border is between ", longest->a, " and ", longest->b, ": ", longest->length, " pixels");

    // Step 6. Another method: the same call with .method(), and the same drawing for each.
    const std::pair<const char*, stb::superpixel_method> methods[] = {{"slico", stb::superpixel_method::slico},
                                                                      {"slic", stb::superpixel_method::slic},
                                                                      {"snic", stb::superpixel_method::snic},
                                                                      {"sicle", stb::superpixel_method::sicle}};
    for (const auto& [name, method] : methods) {
        const stb::region_map other = stb::superpixel(img, 150).method(method).run();
        stb::print(name, ": ", other.count(), " regions");
        stb::canvas lines(img);
        lines.add_regions(other).borders("red");
        lines.finish().write(stb::str_cat("out/", name, ".png"));
        stb::canvas mosaic(img);
        mosaic.add_regions(other).fill_mean();
        mosaic.finish().write(stb::str_cat("out/", name, "_mean.png"));
    }

    // compactness: how much position counts against color. Higher gives squarer regions.
    for (const int compactness : {1, 10, 30}) {
        const stb::region_map squarer = stb::superpixel(img, 150).method(stb::superpixel_method::slic).compactness(float(compactness)).run();
        stb::print("slic with compactness ", compactness, ": ", squarer.count(), " regions");
        stb::canvas c(img);
        c.add_regions(squarer).borders("red");
        c.finish().write(stb::str_cat("out/slic_compactness_", compactness, ".png"));
    }

    // count: about how many regions you ask for.
    for (const int count : {50, 150, 400}) {
        const stb::region_map fewer = stb::superpixel(img, count).run();
        stb::print("count ", count, ": ", fewer.count(), " regions");
        stb::canvas c(img);
        c.add_regions(fewer).borders("red");
        c.finish().write(stb::str_cat("out/count_", count, ".png"));
    }
}
