#pragma once

// A map of regions: a label for every pixel, 0 .. count - 1. It is what the segmentations of libstb give (superpixel() and
// connected_components()) and what you make yourself from any array of labels, and everything that is done with regions is here:
//
//   region_map regions = stb::superpixel(img, 300).run();                      // or region_map(labels, count)
//   region_map pieces = stb::region_map(stb::connected_components(mask));      // 0 is the background, then the pieces
//   int r = regions.region_of(x, y);                                             // the region of a pixel
//   const std::vector<component_stat>& st = regions.stats();                    // size, box and centroid of every region
//   mat32f means = regions.mean_colors(img);                                    // the mean of every region, per channel
//
// A region_map is drawn on a canvas (stb/draw.hpp): canvas c(img); c.add_regions(regions).borders(3, "red").fill_mean();

#include <cstdint>
#include <utility>
#include <vector>

#include "stb/color.hpp"
#include "stb/components.hpp"
#include "stb/export.hpp"
#include "stb/image.hpp"
#include "stb/mat.hpp"

namespace stb {

class canvas;

// Two regions that touch: a < b, and `length` is how long their common border is, as the number of pairs of side-by-side
// pixels (one in each region) along it. See region_map::adjacency().
struct region_edge {
    int a = 0;
    int b = 0;
    int length = 0;
    bool operator==(const region_edge& o) const noexcept { return a == o.a && b == o.b && length == o.length; }
    bool operator!=(const region_edge& o) const noexcept { return !(*this == o); }
};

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
    std::int32_t region_of(int x, int y) const noexcept { return labels_(x, y); }

    // The mean of every region, per channel, not rounded: a matrix `count()` pixels wide and one high, with the channels
    // of `src`, in which pixel r is the mean of region r (a region with no pixels, possible in a map that you made
    // yourself, gives 0). Throws invalid_argument if src is not the map's size or has more than 4 channels.
    mat32f mean_colors(const mat8u& src) const;

    // Size (area), bounding box and centroid of every region: element r is region r. The same description as the pieces of
    // connected_components() have (components::stats, but that one is a member: here the map is a class). They are found
    // once, when the map is made, so this costs nothing. A region with no pixels (possible in a map that you made yourself)
    // is all zeros. On a temporary map it gives a copy, not a reference that would dangle.
    const std::vector<component_stat>& stats() const& noexcept { return stats_; }
    std::vector<component_stat> stats() && { return std::move(stats_); }
    // Which regions touch which. Two regions touch when a pixel of one has a pixel of the other at its right, or below it:
    // the same sides that the borders are drawn on, so two regions that only meet at a corner do not touch. They are found
    // once, when the map is made.
    // The regions that touch `region`, from the lowest number up: none for a region with no pixels. Throws out_of_range
    // unless 0 <= region < count(). On a temporary map it gives a copy, not a reference that would dangle.
    const std::vector<int>& neighbors(int region) const&;
    std::vector<int> neighbors(int region) &&;
    // Every pair of regions that touch, once (a < b), by (a, b), with the length of their common border: a graph of the
    // regions, for a merge or a labelling. Empty if no two regions touch.
    const std::vector<region_edge>& adjacency() const& noexcept { return edges_; }
    std::vector<region_edge> adjacency() && { return std::move(edges_); }
    // A gray image of the map's size: 255 on the pixels of `region` and 0 on the others. Throws out_of_range unless
    // 0 <= region < count().
    image8u mask(int region) const;
private:
    // What canvas::add_regions draws: a region_map is drawn on a canvas, so these are the canvas's and nobody else's.
    friend class canvas;
    // An RGBA image of the map's size, transparent except on the border pixels, which are in colour `c`. A pixel is on the
    // border when its right or lower neighbour is in another region, so the line of width 1 is on the left or upper side of
    // every edge. A larger width is that line grown by a disk of that diameter: the border is centred on the edge (for an
    // odd width the extra pixel is on the left or upper side) and its ends are round. Throws invalid_argument if width < 1.
    // With `only` (count() flags, 1 for a chosen region) just the edges that have a chosen region on one side or on both.
    image8u border_layer(const color& c, int width, const std::vector<std::uint8_t>* only = nullptr) const;
    // An RGBA image of the map's size, transparent except on the pixels of the chosen regions (`chosen`: count() flags, 1 for a
    // chosen region), which are in colour `c` with its alpha.
    image8u region_layer(const std::vector<std::uint8_t>& chosen, const color& c) const;
    // `src` with every pixel replaced by the mean of its region, per channel (rounded). Same format as src. Throws
    // invalid_argument if src is not the map's size or has more than 4 channels.
    image8u mean_picture(const mat8u& src) const;
    // An RGB image of the map's size in which region r has colour palette[r % palette.size()] (the alpha of a colour is
    // ignored); an empty palette is the default: the colours go round the hue circle by the golden angle (saturation 0.65,
    // value 0.95), so that regions with close labels differ and the same map always gives the same picture.
    image8u colorize_picture(const std::vector<color>& palette) const;

    mat32i labels_;
    int count_ = 0;
    std::vector<component_stat> stats_;  // found when the map is made: count_ entries (none for an empty map)
    std::vector<region_edge> edges_;     // the pairs that touch, by (a, b)
    std::vector<std::vector<int>> neighbors_;  // count_ lists, from the edges
};

}  // namespace stb
