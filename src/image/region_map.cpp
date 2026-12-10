#include "stb/region_map.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>


namespace stb {

region_map::region_map(mat32i labels, int count) : labels_(std::move(labels)), count_(count) {
    if (!labels_.empty() && labels_.channels() != 1) throw std::invalid_argument("labels must have one channel");
    if (count < 1) throw std::invalid_argument("count must be >= 1");
    for (const std::int32_t v : labels_)
        if (v < 0 || v >= count) throw std::invalid_argument("every label must be in [0, count)");
}

region_map region_map::copy() const {
    region_map m;
    m.labels_ = labels_.copy();
    m.count_ = count_;
    return m;
}

namespace {

// The pixels of the border of the map: 1 where it is, 0 elsewhere. Width 1 is the pixels whose right or lower
// neighbour has another label; a larger one grows that line by a disk of that diameter (see region_borders).
std::vector<std::uint8_t> border_mask(const mat32i& L, int width) {
    const int w = L.width(), h = L.height();
    std::vector<std::uint8_t> thin(std::size_t(w) * std::size_t(h), 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::int32_t l = L(x, y);
            if ((x + 1 < w && L(x + 1, y) != l) || (y + 1 < h && L(x, y + 1) != l)) thin[std::size_t(y) * std::size_t(w) + std::size_t(x)] = 1;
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

// The palette of colorize(): the golden angle round the hue circle.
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

region_borders region_map::borders() const& { return region_borders(*this); }

region_borders& region_borders::width(int pixels) & {
    if (pixels < 1) throw std::invalid_argument("width must be >= 1");
    width_ = pixels;
    return *this;
}

image8u region_borders::layer() const {
    const region_map& map = *map_;
    if (map.empty()) return image8u();
    const std::vector<std::uint8_t> border = border_mask(map.labels(), width_);
    image8u out(map.width(), map.height(), pixel_format::rgba);
    std::uint8_t* d = out.data();
    for (std::size_t p = 0; p < border.size(); ++p) {
        if (!border[p]) continue;
        d[p * 4 + 0] = color_.r();
        d[p * 4 + 1] = color_.g();
        d[p * 4 + 2] = color_.b();
        d[p * 4 + 3] = color_.a();
    }
    return out;
}

image8u region_borders::draw(const mat8u& src) const {
    const region_map& map = *map_;
    if (src.width() != map.width() || src.height() != map.height())
        throw std::invalid_argument("src must have the size of the label map");
    if (map.empty()) return image8u();
    const int ch = src.channels();
    if (ch > 4) throw std::invalid_argument("src must have at most 4 channels");
    const bool alpha = ch == 2 || ch == 4;
    const std::vector<std::uint8_t> border = border_mask(map.labels(), width_);
    const unsigned a = color_.a(), rgb[3] = {color_.r(), color_.g(), color_.b()};
    image8u out(map.width(), map.height(), alpha ? pixel_format::rgba : pixel_format::rgb);
    const std::size_t oc = std::size_t(out.channels());
    const std::size_t N = map.labels().size();
    const std::uint8_t* s = src.data();
    std::uint8_t* d = out.data();
    for (std::size_t p = 0; p < N; ++p) {
        const std::uint8_t* sp = s + p * std::size_t(ch);
        std::uint8_t* dp = d + p * oc;
        if (ch < 3) {
            dp[0] = dp[1] = dp[2] = sp[0];
            if (alpha) dp[3] = sp[1];
        } else {
            for (int k = 0; k < ch; ++k) dp[k] = sp[k];
        }
        if (border[p])
            for (int k = 0; k < 3; ++k) dp[k] = std::uint8_t((unsigned(dp[k]) * (255 - a) + rgb[k] * a + 127) / 255);  // a = 255 gives rgb[k]
    }
    return out;
}

image8u region_map::mean_color(const mat8u& src) const {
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

std::vector<component_stat> region_map::stats() const {
    std::vector<component_stat> out(static_cast<std::size_t>(count_));
    if (empty()) return out;
    const int w = width(), h = height();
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

image8u region_map::colorize() const {
    std::vector<color> palette(static_cast<std::size_t>(count_));
    for (std::size_t l = 0; l < palette.size(); ++l) palette[l] = golden_color(std::int32_t(l));
    if (palette.empty()) return image8u();  // a default-constructed map has no regions and no pixels
    return colorize(palette);
}

image8u region_map::colorize(const std::vector<color>& palette) const {
    if (palette.empty()) throw std::invalid_argument("the palette must have at least one colour");
    if (empty()) return image8u();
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
