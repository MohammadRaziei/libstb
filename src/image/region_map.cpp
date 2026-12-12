#include "stb/region_map.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>


namespace stb {

namespace {

// The area, bounding box and centroid of every region in one pass over the labels (labels are valid: in [0, count)).
std::vector<component_stat> compute_stats(const mat32i& labels_, int count_) {
    std::vector<component_stat> out(static_cast<std::size_t>(count_));
    if (labels_.empty()) return out;
    const int w = labels_.width(), h = labels_.height();
    std::vector<std::int64_t> sx(out.size(), 0), sy(out.size(), 0);
    std::vector<int> x1(out.size(), 0), y1(out.size(), 0);  // the last column and row of the box; the box starts as the first pixel
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::size_t l = std::size_t(labels_(x, y));
            component_stat& r = out[l];
            if (r.area == 0) {
                r.x = x1[l] = x;
                r.y = y1[l] = y;
            } else {
                r.x = std::min(r.x, x);
                r.y = std::min(r.y, y);
                x1[l] = std::max(x1[l], x);
                y1[l] = std::max(y1[l], y);
            }
            ++r.area;
            sx[l] += x;
            sy[l] += y;
        }
    }
    for (std::size_t l = 0; l < out.size(); ++l) {
        component_stat& r = out[l];
        if (r.area == 0) continue;
        r.width = x1[l] - r.x + 1;
        r.height = y1[l] - r.y + 1;
        r.cx = float(double(sx[l]) / double(r.area));
        r.cy = float(double(sy[l]) / double(r.area));
    }
    return out;
}

// The pairs of regions that touch, with the length of their common border, and the sorted list of neighbours of every region.
void compute_adjacency(const mat32i& L, int count, std::vector<region_edge>& edges, std::vector<std::vector<int>>& neighbors) {
    edges.clear();
    neighbors.assign(std::size_t(count), {});
    if (L.empty()) return;
    const int w = L.width(), h = L.height();
    // one key (low region, high region) for every pair of side-by-side pixels that are in two regions: sorted, equal keys are one edge
    std::vector<std::uint64_t> keys;
    const auto key = [](std::int32_t a, std::int32_t b) {
        const std::uint32_t lo = std::uint32_t(std::min(a, b)), hi = std::uint32_t(std::max(a, b));
        return (std::uint64_t(lo) << 32) | hi;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const std::int32_t l = L(x, y);
            if (x + 1 < w && L(x + 1, y) != l) keys.push_back(key(l, L(x + 1, y)));
            if (y + 1 < h && L(x, y + 1) != l) keys.push_back(key(l, L(x, y + 1)));
        }
    std::sort(keys.begin(), keys.end());
    for (std::size_t i = 0; i < keys.size();) {
        std::size_t j = i;
        while (j < keys.size() && keys[j] == keys[i]) ++j;
        region_edge e;
        e.a = int(keys[i] >> 32);
        e.b = int(keys[i] & 0xffffffffu);
        e.length = int(j - i);
        edges.push_back(e);
        i = j;
    }
    // edges are sorted by (a, b): the lists of b (for a) are sorted by construction, those of a (for b) too, but they meet
    for (const region_edge& e : edges) {
        neighbors[std::size_t(e.a)].push_back(e.b);
        neighbors[std::size_t(e.b)].push_back(e.a);
    }
    for (auto& list : neighbors) std::sort(list.begin(), list.end());
}

}  // namespace

region_map::region_map(mat32i labels, int count) : labels_(std::move(labels)), count_(count) {
    if (!labels_.empty() && labels_.channels() != 1) throw std::invalid_argument("labels must have one channel");
    if (count < 1) throw std::invalid_argument("count must be >= 1");
    for (const std::int32_t v : labels_)
        if (v < 0 || v >= count) throw std::invalid_argument("every label must be in [0, count)");
    stats_ = compute_stats(labels_, count_);
    compute_adjacency(labels_, count_, edges_, neighbors_);
}

region_map region_map::copy() const {
    region_map m;
    m.labels_ = labels_.copy();
    m.count_ = count_;
    m.stats_ = stats_;
    m.edges_ = edges_;
    m.neighbors_ = neighbors_;
    return m;
}

const std::vector<int>& region_map::neighbors(int region) const& {
    if (region < 0 || region >= count_) throw std::out_of_range("region must be in [0, count)");
    return neighbors_[std::size_t(region)];
}

std::vector<int> region_map::neighbors(int region) && {
    if (region < 0 || region >= count_) throw std::out_of_range("region must be in [0, count)");
    return std::move(neighbors_[std::size_t(region)]);
}

namespace {

// The pixels of the border of the map: 1 where it is, 0 elsewhere. Width 1 is the pixels whose right or lower
// neighbour has another label; a larger one grows that line by a disk of that diameter (see region_map::border_layer).
std::vector<std::uint8_t> border_mask(const mat32i& L, int width, const std::vector<std::uint8_t>* only) {
    const int w = L.width(), h = L.height();
    std::vector<std::uint8_t> thin(std::size_t(w) * std::size_t(h), 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::int32_t l = L(x, y);
            // an edge: the neighbour is in another region (and, with `only`, one of the two regions is chosen)
            const auto edge = [&](std::int32_t other) { return other != l && (!only || (*only)[std::size_t(l)] || (*only)[std::size_t(other)]); };
            if ((x + 1 < w && edge(L(x + 1, y))) || (y + 1 < h && edge(L(x, y + 1)))) thin[std::size_t(y) * std::size_t(w) + std::size_t(x)] = 1;
        }
    }
    if (width == 1) return thin;

    // A disk of diameter t on the pixel grid: the offsets a .. b = a + t - 1 in both directions, centred on (a + b) / 2, and
    // the ones whose centre is not farther than t / 2 from it (in integers: (2 dx - (a + b))^2 + (2 dy - (a + b))^2 <= t^2).
    // A width beyond twice the picture's width plus height covers everything that it can, so it is cut there.
    const std::int64_t t = std::min<std::int64_t>(width, 2 * (std::int64_t(w) + h));
    const std::int64_t a = -((t - 1) / 2), b = a + t - 1;
    struct span { int dy, dx0, dx1; };
    std::vector<span> spans;
    for (std::int64_t dy = a; dy <= b; ++dy) {
        std::int64_t lo = b + 1, hi = a - 1;
        for (std::int64_t dx = a; dx <= b; ++dx) {
            const std::int64_t u = 2 * dx - (a + b), v = 2 * dy - (a + b);
            if (u * u + v * v <= t * t) {
                lo = std::min(lo, dx);
                hi = std::max(hi, dx);
            }
        }
        if (lo <= hi) spans.push_back({int(dy), int(lo), int(hi)});  // the disk is convex: one run per row
    }
    std::vector<std::uint8_t> out(thin.size(), 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (!thin[std::size_t(y) * std::size_t(w) + std::size_t(x)]) continue;
            for (const span& sp : spans) {
                const int yy = y + sp.dy;
                if (yy < 0 || yy >= h) continue;
                const int x0 = std::max(0, x + sp.dx0), x1 = std::min(w - 1, x + sp.dx1);
                if (x0 <= x1) std::memset(&out[std::size_t(yy) * std::size_t(w) + std::size_t(x0)], 1, std::size_t(x1 - x0 + 1));
            }
        }
    }
    return out;
}

// The sums that the means of the regions are made of: per region the sum of every channel, and the pixel count.
struct region_sums {
    std::size_t channels;
    std::vector<std::uint64_t> sum, n;
};

region_sums sum_regions(const mat32i& labels, int count, const mat8u& src) {
    region_sums r{std::size_t(src.channels()), {}, {}};
    r.sum.assign(std::size_t(count) * r.channels, 0);
    r.n.assign(std::size_t(count), 0);
    const std::size_t N = labels.size();
    const std::int32_t* L = labels.data();
    const std::uint8_t* s = src.data();
    for (std::size_t p = 0; p < N; ++p) {
        const std::size_t l = std::size_t(L[p]);
        ++r.n[l];
        for (std::size_t k = 0; k < r.channels; ++k) r.sum[l * r.channels + k] += s[p * r.channels + k];
    }
    return r;
}

// The default palette of colorize_picture(): the golden angle round the hue circle.
color golden_color(std::int32_t label) {
    const double hue = std::fmod(double(label) * 0.6180339887498949, 1.0) * 6.0;
    const double s = 0.65, v = 0.95;
    const int sector = int(hue);
    const double f = hue - sector, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    double r = v, g = t, b = p;
    switch (sector) {
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        case 5: r = v; g = p; b = q; break;
        default: break;
    }
    const auto to8 = [](double x) { return std::uint8_t(x * 255.0 + 0.5); };
    return color(to8(r), to8(g), to8(b));
}

}  // namespace

image8u region_map::region_layer(const std::vector<std::uint8_t>& chosen, const color& c) const {
    if (empty()) return image8u();
    image8u out(this->width(), height(), pixel_format::rgba);
    std::uint8_t* d = out.data();
    const std::int32_t* L = labels_.data();
    const std::size_t N = labels_.size();
    for (std::size_t p = 0; p < N; ++p) {
        if (!chosen[std::size_t(L[p])]) continue;
        d[p * 4 + 0] = c.r();
        d[p * 4 + 1] = c.g();
        d[p * 4 + 2] = c.b();
        d[p * 4 + 3] = c.a();
    }
    return out;
}

image8u region_map::border_layer(const color& c, int width, const std::vector<std::uint8_t>* only) const {
    if (width < 1) throw std::invalid_argument("width must be >= 1");
    if (empty()) return image8u();
    const std::vector<std::uint8_t> border = border_mask(labels_, width, only);
    image8u out(this->width(), height(), pixel_format::rgba);
    std::uint8_t* d = out.data();
    for (std::size_t p = 0; p < border.size(); ++p) {
        if (!border[p]) continue;
        d[p * 4 + 0] = c.r();
        d[p * 4 + 1] = c.g();
        d[p * 4 + 2] = c.b();
        d[p * 4 + 3] = c.a();
    }
    return out;
}

image8u region_map::mean_picture(const mat8u& src) const {
    if (src.width() != width() || src.height() != height())
        throw std::invalid_argument("src must have the size of the label map");
    if (src.channels() > 4) throw std::invalid_argument("src must have at most 4 channels");
    if (empty()) return image8u();
    const region_sums r = sum_regions(labels_, count_, src);
    const std::size_t ch = r.channels, N = labels_.size();
    image8u out(width(), height(), pixel_format_from_channels(src.channels()));
    std::uint8_t* d = out.data();
    const std::int32_t* L = labels_.data();
    for (std::size_t p = 0; p < N; ++p) {
        const std::size_t l = std::size_t(L[p]);
        for (std::size_t k = 0; k < ch; ++k) d[p * ch + k] = std::uint8_t((r.sum[l * ch + k] + r.n[l] / 2) / r.n[l]);
    }
    return out;
}

mat32f region_map::mean_colors(const mat8u& src) const {
    if (src.width() != width() || src.height() != height())
        throw std::invalid_argument("src must have the size of the label map");
    if (src.channels() > 4) throw std::invalid_argument("src must have at most 4 channels");
    if (empty()) return mat32f();
    const region_sums r = sum_regions(labels_, count_, src);
    mat32f out(count_, 1, src.channels());
    float* d = out.data();
    for (std::size_t l = 0; l < std::size_t(count_); ++l)
        for (std::size_t k = 0; k < r.channels; ++k)
            d[l * r.channels + k] = r.n[l] ? float(double(r.sum[l * r.channels + k]) / double(r.n[l])) : 0.0f;
    return out;
}

image8u region_map::mask(int region) const {
    if (region < 0 || region >= count_) throw std::out_of_range("region must be in [0, count)");
    if (empty()) return image8u();
    image8u out(width(), height(), pixel_format::gray);
    const std::size_t N = labels_.size();
    const std::int32_t* L = labels_.data();
    std::uint8_t* d = out.data();
    for (std::size_t p = 0; p < N; ++p) d[p] = L[p] == region ? 255 : 0;
    return out;
}

image8u region_map::colorize_picture(const std::vector<color>& given) const {
    if (empty()) return image8u();
    std::vector<color> palette = given;
    if (palette.empty()) {
        palette.resize(static_cast<std::size_t>(count_));
        for (std::size_t l = 0; l < palette.size(); ++l) palette[l] = golden_color(std::int32_t(l));
    }
    image8u out(width(), height(), pixel_format::rgb);
    const std::size_t N = labels_.size();
    const std::int32_t* L = labels_.data();
    std::uint8_t* d = out.data();
    for (std::size_t p = 0; p < N; ++p) {
        const color& c = palette[std::size_t(L[p]) % palette.size()];
        d[p * 3 + 0] = c.r();
        d[p * 3 + 1] = c.g();
        d[p * 3 + 2] = c.b();
    }
    return out;
}

}  // namespace stb
