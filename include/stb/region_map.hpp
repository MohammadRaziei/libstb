#pragma once

// A map of regions: a label for every pixel, 0 .. count - 1. It is what the segmentations of libstb give (superpixel() and
// connected_components()) and what you make yourself from any array of labels, and everything that is done with regions is here:
//
//   region_map regions = stb::superpixel(img, 300).run();                      // or region_map(labels, count)
//   region_map pieces = stb::region_map(stb::connected_components(mask));      // 0 is the background, then the pieces
//   int r = regions.label(x, y);                                                // the region of a pixel
//   image8u lines = regions.borders().color(color(0, 255, 160)).width(3).draw(img);   // the borders on the picture
//   image8u mosaic = regions.mean_color(img);                                   // every region in its mean colour
//   std::vector<component_stat> st = regions.stats();                           // size, box and centroid of every region
//   image8u shown = regions.colorize();                                         // a colour of its own for every region

#include <cstdint>
#include <utility>
#include <vector>

#include "stb/color.hpp"
#include "stb/components.hpp"
#include "stb/export.hpp"
#include "stb/image.hpp"
#include "stb/mat.hpp"

namespace stb {

class region_borders;

// The regions of an image: a label for every pixel, 0 .. count() - 1. It is what superpixel() gives, and you can make
// one from any array of labels. A region is whatever carries a label: it need not be one piece. Move-only like the arrays
// it holds; copy() says so.
class STB_API region_map {
public:
    region_map() = default;
    // From a label map that you made yourself. Throws invalid_argument unless labels has one channel, count
    // >= 1 and every label is in [0, count).
    region_map(mat32i labels, int count);
    // From the pieces connected_components() found: region 0 is the background (what no piece covers) and region i is the
    // piece that c.stats[i - 1] describes, so count() is c.count + 1. The first copies the labels, the second takes them.
    explicit region_map(const components& c) : region_map(c.labels.copy(), c.count + 1) {}
    explicit region_map(components&& c) : region_map(std::move(c.labels), c.count + 1) {}

    region_map(region_map&&) noexcept = default;
    region_map& operator=(region_map&&) noexcept = default;
    region_map(const region_map&) = delete;             // copies are explicit:
    region_map& operator=(const region_map&) = delete;  // see copy()
    ~region_map() = default;

    region_map copy() const;

    bool empty() const noexcept { return labels_.empty(); }
    int width() const noexcept { return labels_.width(); }
    int height() const noexcept { return labels_.height(); }
    // How many regions there are.
    int count() const noexcept { return count_; }
    // The label of every pixel: a one-channel mat32i of the image's size.
    const mat32i& labels() const noexcept { return labels_; }
    // The region of pixel (x, y), unchecked like mat::operator().
    std::int32_t label(int x, int y) const noexcept { return labels_(x, y); }

    // How the borders between the regions are drawn, on a picture or as a layer of their own: see region_borders. The
    // builder points to this map, so a temporary map is refused at compile time.
    region_borders borders() const&;
    region_borders borders() && = delete;
    // `src` with every pixel replaced by the mean of its region, per channel (rounded). Same format as src.
    // Throws invalid_argument if src is not the map's size or has more than 4 channels.
    image8u mean_color(const mat8u& src) const;
    // The mean of every region, per channel, not rounded: a matrix `count()` pixels wide and one high, with the channels
    // of `src`, in which pixel r is the mean of region r (a region with no pixels, possible in a map that you made
    // yourself, gives 0). Throws invalid_argument if src is not the map's size or has more than 4 channels.
    mat32f mean_colors(const mat8u& src) const;

    // Size (area), bounding box and centroid of every region, in one pass: element r is region r. The same description
    // as the pieces of connected_components() have. A region with no pixels (possible in a map that you made yourself)
    // is all zeros.
    std::vector<component_stat> stats() const;
    // A gray image of the map's size: 255 on the pixels of `region` and 0 on the others. Throws out_of_range unless
    // 0 <= region < count().
    image8u mask(int region) const;
    // An RGB image of the map's size in which every region has a colour of its own, to see the regions. The colours go
    // round the hue circle by the golden angle (saturation 0.65, value 0.95), so that regions with close labels differ
    // and the same map always gives the same picture.
    image8u colorize() const;
    // The same with your own colours: region r gets palette[r % palette.size()] (the alpha of a colour is ignored).
    // Throws invalid_argument if the palette is empty.
    image8u colorize(const std::vector<color>& palette) const;

private:
    mat32i labels_;
    int count_ = 0;
};

// How the borders between the regions are drawn. The color and the width are settings that chain in any order, and
// draw() or layer() does the work. It comes from region_map::borders():
//
//     image8u pic = sp.borders().color(color(0, 255, 160)).width(3).draw(img);   // on the picture
//     image8u layer = sp.borders().width(5).layer();                              // a transparent layer of its own
//
// The default is a red line one pixel wide. A pixel is on the border when its right or lower neighbour is in another
// region, so the line of width 1 is on the left or upper side of every edge. A larger width is that line grown by a disk of
// that diameter: the border is centred on the edge (for an odd width the extra pixel is on the left or upper side) and its
// ends are round. The map must outlive the builder: it is not copied, and a temporary map is refused at compile time.
class STB_API region_borders {
public:
    explicit region_borders(const region_map& map) noexcept : map_(&map) {}
    region_borders(region_map&&) = delete;

    // The color of the line (default red). Its alpha blends the line into the picture in draw(), and is the alpha of the line
    // in layer().
    region_borders& color(const stb::color& c) & { color_ = c; return *this; }
    // The width of the line in pixels (default 1). Throws invalid_argument if it is below 1, at this call.
    region_borders& width(int pixels) &;

    // The same on a temporary, so that a chain starting from borders() works.
    region_borders&& color(const stb::color& c) && { color_ = c; return std::move(*this); }
    region_borders&& width(int pixels) && { width(pixels); return std::move(*this); }

    // An RGBA image of the map's size, transparent except on the border pixels, which are in the color of the line.
    image8u layer() const;
    // `src` with the border drawn in: the colour channels of a border pixel are blended with the color by its alpha (255,
    // the default, replaces them), and the alpha channel of `src` is kept. A gray image becomes RGB. Throws
    // invalid_argument if src is not the map's size or has more than 4 channels.
    image8u draw(const mat8u& src) const;

private:
    const region_map* map_;
    stb::color color_ = stb::color(255, 0, 0);
    int width_ = 1;
};

}  // namespace stb
