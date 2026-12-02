#include "stb/threshold.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "stb/pixel_range.hpp"
#include "stb/filter.hpp"
#include "stb/parallel.hpp"
#include "stb/tone.hpp"
#include "stb/traits.hpp"

namespace stb {
namespace {

using utils::parallel_for;

// Floors of what one core does (ns), so that a doubtful case stays on one thread (stb/parallel.hpp).
constexpr double compare_ns = 0.3;  // one comparison and the store of its result, per value

template <class T>
void need_one_channel(const mat<T>& src) {
    if (!src.empty() && src.channels() != 1) throw std::invalid_argument("expected a picture of one channel");
}

// The values in the type the local level is computed in (compute_t) and in the 0 to 1 range: a float or double picture is
// used as it is, an integer one is divided by the maximum of its type.
template <class T>
const mat<traits::compute_t<T>>& as_unit(const mat<T>& src, mat<traits::compute_t<T>>& scratch) {
    if constexpr (std::is_same_v<T, traits::compute_t<T>>) {
        return src;
    } else {
        scratch = cast<traits::compute_t<T>>(src);
        return scratch;
    }
}

// The between-class variance of every split of a histogram (counts[i] values at position pos(i), in order) and the
// index of the first best one: the split puts bins 0..i in the lower class and i+1.. in the upper one. At least two bins.
template <class Pos>
std::size_t best_split(const std::vector<double>& counts, Pos pos) {
    const std::size_t n = counts.size();
    std::vector<double> w1(n), s1(n);  // the weight and the sum of position * weight up to and including bin i
    double w = 0.0, s = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        w += counts[i];
        s += counts[i] * pos(i);
        w1[i] = w;
        s1[i] = s;
    }
    std::size_t best = 0;
    double best_var = -1.0;
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const double wl = w1[i], wu = w - w1[i];
        if (wl <= 0.0 || wu <= 0.0) continue;
        const double ml = s1[i] / wl, mu = (s - s1[i]) / wu;
        const double var = wl * wu * (ml - mu) * (ml - mu);
        if (var > best_var) {
            best_var = var;
            best = i;
        }
    }
    return best;
}

}  // namespace

namespace detail {

template <class T>
mat8u threshold_mat(const mat<T>& src, T t, bool invert) {
    need_one_channel(src);
    if (src.empty()) return mat8u();
    mat8u out(src.width(), src.height(), 1);
    const std::size_t w = std::size_t(src.width());
    parallel_for(std::size_t(src.height()), double(w) * compare_ns, [&](std::size_t b, std::size_t e) {
        for (std::size_t y = b; y < e; ++y) {
            const T* s = src.row(int(y));
            std::uint8_t* d = out.row(int(y));
            for (std::size_t x = 0; x < w; ++x) d[x] = std::uint8_t(((s[x] > t) != invert) ? 255 : 0);
        }
    });
    return out;
}

template <class T>
T otsu_threshold_mat(const mat<T>& src) {
    need_one_channel(src);
    if (src.empty()) throw std::invalid_argument("the picture is empty");
    if constexpr (traits::is_tabled_pixel_v<T>) {  // at most 16 bits: the histogram has one bin for every level
        const mat32i hist = histogram_mat<T>(src, default_histogram_bins<T>());
        const std::size_t levels = std::size_t(hist.width());
        const std::int32_t* h = hist.data();
        std::size_t lo = levels, hi = 0;  // the smallest and the largest level that occurs
        for (std::size_t i = 0; i < levels; ++i)
            if (h[i] > 0) {
                if (lo == levels) lo = i;
                hi = i;
            }
        if (lo == hi) return T(lo);
        std::vector<double> counts(hi - lo + 1);
        for (std::size_t i = lo; i <= hi; ++i) counts[i - lo] = double(h[i]);
        return T(lo + best_split(counts, [&](std::size_t i) { return double(lo + i); }));
    } else {  // 32 bits, float, double: 256 bins between the smallest and the largest value
        double lo = 0.0, hi = 0.0;
        bool any = false;
        for (int y = 0; y < src.height(); ++y) {
            const T* s = src.row(y);
            for (int x = 0; x < src.width(); ++x) {
                const double v = double(s[x]);
                if constexpr (std::is_floating_point_v<T>) {
                    if (!std::isfinite(v)) continue;
                }
                if (!any) lo = hi = v;
                any = true;
                lo = v < lo ? v : lo;
                hi = v > hi ? v : hi;
            }
        }
        if (!any) throw std::invalid_argument("the picture has no finite value");
        if (lo == hi) return pixel_range<T>::store(lo);
        constexpr std::size_t bins = 256;
        std::vector<double> counts(bins, 0.0);
        const double scale = double(bins) / (hi - lo);
        for (int y = 0; y < src.height(); ++y) {
            const T* s = src.row(y);
            for (int x = 0; x < src.width(); ++x) {
                const double v = double(s[x]);
                if constexpr (std::is_floating_point_v<T>) {
                    if (!std::isfinite(v)) continue;
                }
                std::size_t i = std::size_t((v - lo) * scale);
                counts[i < bins ? i : bins - 1] += 1.0;
            }
        }
        const double width = (hi - lo) / double(bins);
        return pixel_range<T>::store(lo + (double(best_split(counts, [&](std::size_t i) { return lo + (double(i) + 0.5) * width; })) + 0.5) * width);
    }
}

template <class T>
mat8u adaptive_threshold_mat(const mat<T>& src, int radius, float offset, adaptive_method method, bool invert, edge_mode edge) {
    if (radius < 1 || radius > 1000) throw std::invalid_argument("radius must be in 1..1000");
    if (!std::isfinite(offset)) throw std::invalid_argument("offset must be a finite number");
    need_one_channel(src);
    if (src.empty()) return mat8u();
    using F = traits::compute_t<T>;  // float up to 16 bits and for float, double for 32 bits and double
    mat<F> scratch;
    const mat<F>& f = as_unit(src, scratch);
    // the offset is in levels for an integer type (a value is read as value / maximum) and in the unit range for floats
    const F off = F(offset) / F(pixel_range<T>::max);
    mat<F> local;
    if (method == adaptive_method::mean) {
        local = box_blur(f, radius, edge);
    } else {
        const mat32f g = gaussian_kernel(0.3f * float(radius) + 0.5f, radius);
        local = convolve(f, g, g, edge);
    }
    constexpr F tolerance = F(1e-5);  // below this a value is equal to its neighbourhood (a flat area stays 0)
    mat8u out(src.width(), src.height(), 1);
    const std::size_t w = std::size_t(src.width());
    parallel_for(std::size_t(src.height()), double(w) * compare_ns, [&](std::size_t b, std::size_t e) {
        for (std::size_t y = b; y < e; ++y) {
            const F* v = f.row(int(y));
            const F* l = local.row(int(y));
            std::uint8_t* d = out.row(int(y));
            for (std::size_t x = 0; x < w; ++x) d[x] = std::uint8_t(((v[x] > l[x] - off + tolerance) != invert) ? 255 : 0);
        }
    });
    return out;
}

#define STB_THRESHOLD_INSTANTIATE(T)                                                                                       \
    template STB_API mat8u threshold_mat<T>(const mat<T>&, T, bool);                                                       \
    template STB_API T otsu_threshold_mat<T>(const mat<T>&);                                                               \
    template STB_API mat8u adaptive_threshold_mat<T>(const mat<T>&, int, float, adaptive_method, bool, edge_mode);

STB_THRESHOLD_INSTANTIATE(std::uint8_t)
STB_THRESHOLD_INSTANTIATE(std::uint16_t)
STB_THRESHOLD_INSTANTIATE(std::uint32_t)
STB_THRESHOLD_INSTANTIATE(float)
STB_THRESHOLD_INSTANTIATE(double)
#undef STB_THRESHOLD_INSTANTIATE

}  // namespace detail
}  // namespace stb
