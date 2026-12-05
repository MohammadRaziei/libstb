#include "stb/tone.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "stb/parallel.hpp"
#include "stb/traits.hpp"

namespace stb {
namespace {

using utils::parallel_for;

// Floors of what one core does (ns) per value, so that a doubtful case stays on one thread (util/parallel.hpp).
constexpr double table_ns = 0.4;  // one table look-up or one clamp-and-multiply, per value
constexpr double float_ns = 1.0;  // one float interpolation or pow, per value

// ----------------------------------------------------------------------------------------------- shape

// Which channels are colour and which one is alpha: 1 gray, 2 gray + alpha, 3 RGB, 4 RGBA. In the luma mode
// an RGB(A) image has a single "plane", its brightness; otherwise every colour channel is a plane.
struct plan {
    int channels = 0;
    int colour = 0;  // channels that are not alpha
    int planes = 0;
    bool luma_plane = false;  // the one plane is the brightness of RGB, not a channel
};

plan make_plan(int channels, tone_mode mode) {
    if (channels < 1 || channels > 4)
        throw std::invalid_argument("expected an image of 1 to 4 channels (gray, gray + alpha, RGB, RGBA)");
    plan p;
    p.channels = channels;
    p.colour = (channels == 2 || channels == 4) ? channels - 1 : channels;
    p.luma_plane = mode == tone_mode::luma && p.colour == 3;
    p.planes = p.luma_plane ? 1 : p.colour;
    return p;
}

// 0.299 R + 0.587 G + 0.114 B in 16-bit fixed point (19595 + 38470 + 7471 == 65536), rounded: the formula of
// the gray conversion elsewhere in libstb.
inline std::int64_t luma_int(std::int64_t r, std::int64_t g, std::int64_t b) noexcept { return (r * 19595 + g * 38470 + b * 7471 + 0x8000) >> 16; }

// The compute type of an element type (traits::compute_t): float up to 24 bits and for float, double for 32 bits and for double.
template <class T>
using fwork_t = traits::compute_t<T>;

template <class F>
inline F clamp01(F v) noexcept { return v < F(0) ? F(0) : (v > F(1) ? F(1) : v); }
template <class F>
inline bool is_nan(F v) noexcept { return v != v; }
template <class F>
inline F luma_f(F r, F g, F b) noexcept { return F(0.299) * r + F(0.587) * g + F(0.114) * b; }

// A value of a continuous type (32 bits, float, double) as a number of 0 to 1 in the compute type (an unsigned level is level / max,
// a float is as it is), whether it is a NaN (floats only), and a number of 0 to 1 written back (an unsigned level rounded).
template <class T>
inline fwork_t<T> read_unit(T v) noexcept {
    if constexpr (std::is_floating_point_v<T>) return fwork_t<T>(v);
    else return fwork_t<T>(v) / fwork_t<T>(std::numeric_limits<T>::max());
}
template <class T>
inline bool nan_value(T v) noexcept {
    if constexpr (std::is_floating_point_v<T>) return v != v;
    else return false;
}
template <class T>
inline T write_unit(fwork_t<T> v) noexcept {
    if constexpr (std::is_floating_point_v<T>) return T(v);
    else return T(clamp01(v) * fwork_t<T>(std::numeric_limits<T>::max()) + fwork_t<T>(0.5));
}

void check_gamma(float g) {
    if (!(g > 0.0f) || !std::isfinite(g)) throw std::invalid_argument("gamma must be a positive finite number");
}
void check_levels(float in_black, float in_white, float g, float out_black, float out_white) {
    check_gamma(g);
    const auto unit = [](float v) { return v >= 0.0f && v <= 1.0f; };  // false for NaN too
    if (!unit(in_black) || !unit(in_white) || !(in_black < in_white))
        throw std::invalid_argument("levels need 0 <= in_black < in_white <= 1");
    if (!unit(out_black) || !unit(out_white)) throw std::invalid_argument("levels need out_black and out_white in [0, 1]");
}

// ------------------------------------------------------------------------------------------ level tables

// The integer types with a table of their own (traits::is_tabled_pixel_v: 8 and 16 bits) have one entry for each level, 0 to max:
// the histogram of a plane counts every level, the mapping gives the new level of each. The same code serves all of them; the
// formulas are those of Pillow, written with the max of the type instead of 255.
template <class T>
constexpr std::size_t levels_v = std::size_t(std::numeric_limits<T>::max()) + 1u;
template <class T>
constexpr std::int64_t top_v = std::int64_t(std::numeric_limits<T>::max());

using hist_t = std::vector<std::uint64_t>;  // the count of each level
template <class T>
using lut_t = std::vector<T>;  // the new value of each level

template <class T>
inline std::int64_t clamp_level(std::int64_t v) noexcept {
    return v < 0 ? 0 : (v > top_v<T> ? top_v<T> : v);
}

template <class T>
lut_t<T> identity_lut() {
    lut_t<T> t(levels_v<T>);
    for (std::size_t i = 0; i < t.size(); ++i) t[i] = T(i);
    return t;
}

template <class T>
std::vector<hist_t> histograms(const mat<T>& m, const plan& p) {
    std::vector<hist_t> h(std::size_t(p.planes), hist_t(levels_v<T>, 0));
    const int c = p.channels;
    for (int y = 0; y < m.height(); ++y) {
        const T* s = m.row(y);
        for (int x = 0; x < m.width(); ++x, s += c) {
            if (p.luma_plane) {
                ++h[0][std::size_t(luma_int(s[0], s[1], s[2]))];
            } else {
                for (int k = 0; k < p.colour; ++k) ++h[std::size_t(k)][s[k]];
            }
        }
    }
    return h;
}

std::uint64_t total(const hist_t& h) {
    std::uint64_t n = 0;
    for (std::uint64_t v : h) n += v;
    return n;
}

// The cumulative histogram scaled to the levels, the classic equalisation: (cdf - cdf_min) / (n - cdf_min).
template <class T>
lut_t<T> equalize_lut(const hist_t& h) {
    const std::uint64_t n = total(h);
    std::size_t vmin = 0;
    while (vmin < h.size() && h[vmin] == 0) ++vmin;
    if (vmin >= h.size()) return identity_lut<T>();
    const std::uint64_t c0 = h[vmin];
    if (n == c0) return identity_lut<T>();  // a single value
    const std::uint64_t span = n - c0;
    lut_t<T> t(h.size());
    std::uint64_t cum = 0;
    for (std::size_t v = 0; v < h.size(); ++v) {
        cum += h[v];
        t[v] = v < vmin ? T(0) : T(((cum - c0) * std::uint64_t(top_v<T>) + span / 2) / span);
    }
    return t;
}

// Pillow's autocontrast: `cutoff` percent of the values are cut off at each end, the rest is stretched.
template <class T>
lut_t<T> auto_contrast_lut(hist_t h, float cutoff_percent) {
    const std::uint64_t n = total(h);
    const std::uint64_t cut = std::uint64_t(double(cutoff_percent) * double(n) / 100.0);
    const int levels = int(h.size());
    const auto trim = [&](int from, int step) {
        std::uint64_t c = cut;
        int i = from;
        for (; i >= 0 && i < levels; i += step) {
            std::uint64_t& v = h[std::size_t(i)];
            if (c > v) {
                c -= v;
                v = 0;
            } else {
                v -= c;
                c = 0;
            }
            if (v) break;
        }
        return i;
    };
    const int lo = trim(0, 1);
    const int hi = trim(levels - 1, -1);
    if (lo >= levels || hi < 0 || hi <= lo) return identity_lut<T>();
    lut_t<T> t(h.size());
    const std::int64_t span = hi - lo;
    for (int v = 0; v < levels; ++v)
        t[std::size_t(v)] = v <= lo ? T(0) : (v >= hi ? T(top_v<T>) : T(((std::int64_t(v) - lo) * top_v<T> + span / 2) / span));
    return t;
}

// Each level goes to the lowest level of the reference whose cumulative share is at least its own.
template <class T>
lut_t<T> match_lut(const hist_t& src, const hist_t& ref) {
    const double ns = double(total(src)), nr = double(total(ref));
    lut_t<T> t(src.size());
    std::uint64_t cs = 0, cr = ref[0];
    std::size_t u = 0;
    for (std::size_t v = 0; v < t.size(); ++v) {
        cs += src[v];
        const double p = double(cs) / ns;
        while (u + 1 < ref.size() && double(cr) / nr < p) cr += ref[++u];
        t[v] = T(u);
    }
    return t;
}

template <class T>
lut_t<T> gamma_table(float g) {
    const double inv = 1.0 / double(g), top = double(top_v<T>);
    lut_t<T> t(levels_v<T>);
    for (std::size_t i = 0; i < t.size(); ++i) t[i] = T(clamp_level<T>(std::lround(top * std::pow(double(i) / top, inv))));
    return t;
}

template <class T>
lut_t<T> levels_table(float in_black, float in_white, float g, float out_black, float out_white) {
    const double ib = in_black, iw = in_white, ob = out_black, ow = out_white, inv = 1.0 / double(g), top = double(top_v<T>);
    lut_t<T> t(levels_v<T>);
    for (std::size_t i = 0; i < t.size(); ++i) {
        double s = (double(i) / top - ib) / (iw - ib);
        s = s < 0.0 ? 0.0 : (s > 1.0 ? 1.0 : s);
        const double v = ob + std::pow(s, inv) * (ow - ob);
        t[i] = T(clamp_level<T>(std::lround(top * v)));
    }
    return t;
}

// `applied` channels of every pixel go through a table each: tables + k * table_stride for channel k
// (table_stride 0: the same table for all).
template <class T>
void apply_tables(mat<T>& img, const T* tables, std::size_t table_stride, int applied) {
    const int c = img.channels(), w = img.width();
    parallel_for(std::size_t(img.height()), double(w) * double(c) * table_ns, [&](std::size_t y0, std::size_t y1) {
        for (std::size_t y = y0; y < y1; ++y) {
            T* s = img.row(int(y));
            for (int x = 0; x < w; ++x, s += c)
                for (int k = 0; k < applied; ++k) s[k] = tables[std::size_t(k) * table_stride + s[k]];
        }
    });
}

// Applies the table of each plane (one per colour channel, or the one of the brightness).
template <class T>
void apply_plan_int(mat<T>& img, const plan& p, const std::vector<lut_t<T>>& luts) {
    if (!p.luma_plane) {
        std::vector<T> flat;
        flat.reserve(luts.size() * levels_v<T>);
        for (const lut_t<T>& t : luts) flat.insert(flat.end(), t.begin(), t.end());
        apply_tables<T>(img, flat.data(), levels_v<T>, p.colour);
        return;
    }
    const lut_t<T>& t = luts[0];
    const int c = p.channels, w = img.width();
    parallel_for(std::size_t(img.height()), double(w) * double(c) * table_ns, [&](std::size_t y0, std::size_t y1) {
        for (std::size_t y = y0; y < y1; ++y) {
            T* s = img.row(int(y));
            for (int x = 0; x < w; ++x, s += c) {
                const std::int64_t yy = luma_int(s[0], s[1], s[2]);
                const std::int64_t d = std::int64_t(t[std::size_t(yy)]) - yy;
                s[0] = T(clamp_level<T>(std::int64_t(s[0]) + d));
                s[1] = T(clamp_level<T>(std::int64_t(s[1]) + d));
                s[2] = T(clamp_level<T>(std::int64_t(s[2]) + d));
            }
        }
    });
}

// ------------------------------------------------------------------------------------- continuous mappings

// Floats, doubles and 32-bit integers have too many levels for a table: the statistics of a plane are a histogram of 256 bins over
// [0, 1] with the smallest and the largest value, and a mapping is a line or the knots of a curve. All of it is in the compute type.

constexpr int fbins = 256;

template <class F>
struct fstats {
    std::array<std::uint64_t, fbins> h{};
    std::uint64_t n = 0;
    F lo = F(1), hi = F(0);  // the smallest and the largest value (clamped to [0, 1]); lo > hi while n == 0
    void add(F v) noexcept {  // v is clamped and not NaN
        int b = int(v * F(fbins));
        if (b > fbins - 1) b = fbins - 1;
        ++h[std::size_t(b)];
        if (n == 0 || v < lo) lo = v;
        if (n == 0 || v > hi) hi = v;
        ++n;
    }
};

template <class T>
std::vector<fstats<fwork_t<T>>> stats_f(const mat<T>& m, const plan& p) {
    std::vector<fstats<fwork_t<T>>> st(std::size_t(p.planes));
    const int c = p.channels;
    for (int y = 0; y < m.height(); ++y) {
        const T* s = m.row(y);
        for (int x = 0; x < m.width(); ++x, s += c) {
            if (p.luma_plane) {
                if (nan_value(s[0]) || nan_value(s[1]) || nan_value(s[2])) continue;
                st[0].add(luma_f(clamp01(read_unit(s[0])), clamp01(read_unit(s[1])), clamp01(read_unit(s[2]))));
            } else {
                for (int k = 0; k < p.colour; ++k)
                    if (!nan_value(s[k])) st[std::size_t(k)].add(clamp01(read_unit(s[k])));
            }
        }
    }
    return st;
}

// A map of [0, 1] onto [0, 1]: either a straight line (v - lo) * scale, clamped, or the 257 values at the bin
// edges i / 256, interpolated linearly between them.
template <class F>
struct fmap {
    bool linear = true;
    F lo = F(0), scale = F(1);
    std::array<F, fbins + 1> knots{};
    F operator()(F v) const noexcept {
        if (linear) return clamp01((v - lo) * scale);
        const F x = v * F(fbins);
        int k = int(x);
        if (k > fbins - 1) k = fbins - 1;
        const F f = x - F(k);
        return knots[std::size_t(k)] + f * (knots[std::size_t(k) + 1] - knots[std::size_t(k)]);
    }
};

// The cumulative share of the values below each bin edge: 257 numbers from 0 to 1.
template <class F>
std::array<double, fbins + 1> cdf_of(const fstats<F>& s) {
    std::array<double, fbins + 1> c{};
    std::uint64_t cum = 0;
    for (int k = 0; k < fbins; ++k) {
        cum += s.h[std::size_t(k)];
        c[std::size_t(k) + 1] = double(cum) / double(s.n);
    }
    return c;
}

// The value below which the share p of the values lies: the inverse of the cdf, inside the first bin that has
// values and reaches p.
template <class F>
F quantile(const fstats<F>& s, const std::array<double, fbins + 1>& c, double p) {
    for (int k = 0; k < fbins; ++k) {
        if (s.h[std::size_t(k)] == 0 || c[std::size_t(k) + 1] < p) continue;
        const double a = c[std::size_t(k)], b = c[std::size_t(k) + 1];
        const double t = (p - a) / (b - a);
        return F((double(k) + (t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t))) / double(fbins));
    }
    return F(1);
}

template <class F>
fmap<F> equalize_map(const fstats<F>& s) {
    fmap<F> m;  // identity
    if (s.n == 0) return m;
    int occupied = 0;
    for (std::uint64_t v : s.h) occupied += v != 0;
    if (occupied < 2) return m;  // a single bin: nothing to spread
    const auto c = cdf_of(s);
    m.linear = false;
    for (int k = 0; k <= fbins; ++k) m.knots[std::size_t(k)] = F(c[std::size_t(k)]);
    return m;
}

template <class F>
fmap<F> auto_contrast_map(const fstats<F>& s, float cutoff_percent) {
    fmap<F> m;
    if (s.n == 0) return m;
    F lo = s.lo, hi = s.hi;
    if (cutoff_percent > 0.0f) {
        const auto c = cdf_of(s);
        const double cut = double(cutoff_percent) / 100.0;
        lo = quantile(s, c, cut);
        hi = quantile(s, c, 1.0 - cut);
    }
    if (!(hi > lo)) return m;
    m.lo = lo;
    m.scale = F(1) / (hi - lo);
    return m;
}

template <class F>
fmap<F> match_map(const fstats<F>& s, const fstats<F>& ref) {
    fmap<F> m;
    if (s.n == 0) return m;
    const auto cs = cdf_of(s);
    const auto cr = cdf_of(ref);
    m.linear = false;
    for (int k = 0; k <= fbins; ++k) m.knots[std::size_t(k)] = quantile(ref, cr, cs[std::size_t(k)]);
    return m;
}

template <class T>
void apply_plan_f(mat<T>& img, const plan& p, const std::vector<fmap<fwork_t<T>>>& maps) {
    using F = fwork_t<T>;
    const int c = p.channels, w = img.width();
    parallel_for(std::size_t(img.height()), double(w) * double(c) * float_ns, [&](std::size_t y0, std::size_t y1) {
        for (std::size_t y = y0; y < y1; ++y) {
            T* s = img.row(int(y));
            for (int x = 0; x < w; ++x, s += c) {
                if (p.luma_plane) {
                    if (nan_value(s[0]) || nan_value(s[1]) || nan_value(s[2])) continue;
                    const F r = clamp01(read_unit(s[0])), g = clamp01(read_unit(s[1])), b = clamp01(read_unit(s[2]));
                    const F yy = luma_f(r, g, b);
                    const F d = maps[0](yy) - yy;
                    s[0] = write_unit<T>(clamp01(r + d));
                    s[1] = write_unit<T>(clamp01(g + d));
                    s[2] = write_unit<T>(clamp01(b + d));
                } else {
                    for (int k = 0; k < p.colour; ++k)
                        if (!nan_value(s[k])) s[k] = write_unit<T>(maps[std::size_t(k)](clamp01(read_unit(s[k]))));
                }
            }
        }
    });
}

void check_cutoff(float cutoff_percent) {
    if (!(cutoff_percent >= 0.0f && cutoff_percent < 50.0f))
        throw std::invalid_argument("cutoff_percent must be at least 0 and below 50");
}

// Gamma and levels on a continuous type: the same formula for every colour channel.
template <class T, class Fn>
void map_colour_values(mat<T>& img, Fn&& f) {
    if (img.empty()) return;
    const plan p = make_plan(img.channels(), tone_mode::per_channel);
    const int c = p.channels, w = img.width();
    parallel_for(std::size_t(img.height()), double(w) * double(c) * float_ns, [&](std::size_t y0, std::size_t y1) {
        for (std::size_t y = y0; y < y1; ++y) {
            T* s = img.row(int(y));
            for (int x = 0; x < w; ++x, s += c)
                for (int k = 0; k < p.colour; ++k)
                    if (!nan_value(s[k])) s[k] = write_unit<T>(f(clamp01(read_unit(s[k]))));
        }
    });
}

// ------------------------------------------------------------------------------- one pipeline, every element type

// What differs between the types with a table (8 and 16 bits) and the others (32 bits, float, double): how the statistics of a
// plane are kept (a histogram of one bin for each level, or a histogram over [0, 1] with the smallest and the largest value), what
// a mapping is (a table, or a line or a table of knots to interpolate) and how it is applied. The pipeline below is written once
// over T; any T that is not a pixel type does not compile: the primary template has no definition.
template <class T, class = void>
struct tone_kernel;

// Every tabled integer type (8 and 16 bits): the statistics are the histogram of each plane and the mapping is a table.
template <class T>
struct tone_kernel<T, std::enable_if_t<traits::is_tabled_pixel_v<T>>> {
    using stats = hist_t;
    using map = lut_t<T>;

    static std::vector<stats> analyse(const mat<T>& m, const plan& p) { return histograms<T>(m, p); }
    static void apply(mat<T>& m, const plan& p, const std::vector<map>& maps) { apply_plan_int<T>(m, p, maps); }

    static map equalize(const stats& s) { return equalize_lut<T>(s); }
    static map auto_contrast(const stats& s, float cutoff_percent) { return auto_contrast_lut<T>(s, cutoff_percent); }
    static map match(const stats& s, const stats& ref) { return match_lut<T>(s, ref); }
    static void check_reference(const std::vector<stats>&) {}  // a histogram of a non-empty image is never empty

    static void gamma(mat<T>& img, float g) {
        if (img.empty()) return;
        const plan p = make_plan(img.channels(), tone_mode::per_channel);
        const lut_t<T> t = gamma_table<T>(g);
        apply_tables<T>(img, t.data(), 0, p.colour);
    }
    static void levels(mat<T>& img, float in_black, float in_white, float g, float out_black, float out_white) {
        if (img.empty()) return;
        const plan p = make_plan(img.channels(), tone_mode::per_channel);
        const lut_t<T> t = levels_table<T>(in_black, in_white, g, out_black, out_white);
        apply_tables<T>(img, t.data(), 0, p.colour);
    }
};

// Every other type (32 bits, float, double): the statistics and the mappings of fstats and fmap, in the compute type.
template <class T>
struct tone_kernel<T, std::enable_if_t<!traits::is_tabled_pixel_v<T>>> {
    using F = fwork_t<T>;
    using stats = fstats<F>;
    using map = fmap<F>;

    static std::vector<stats> analyse(const mat<T>& m, const plan& p) { return stats_f(m, p); }
    static void apply(mat<T>& m, const plan& p, const std::vector<map>& maps) { apply_plan_f(m, p, maps); }

    static map equalize(const stats& s) { return equalize_map(s); }
    static map auto_contrast(const stats& s, float cutoff_percent) { return auto_contrast_map(s, cutoff_percent); }
    static map match(const stats& s, const stats& ref) { return match_map(s, ref); }
    static void check_reference(const std::vector<stats>& refs) {
        for (const stats& r : refs)
            if (r.n == 0) throw std::invalid_argument("the reference has no values (all NaN)");
    }

    static void gamma(mat<T>& img, float g) {
        const F inv = F(1) / F(g);
        map_colour_values(img, [inv](F v) { return inv == F(1) ? v : std::pow(v, inv); });
    }
    static void levels(mat<T>& img, float in_black, float in_white, float g, float out_black, float out_white) {
        const F inv = F(1) / F(g), black = F(in_black), span = F(in_white) - F(in_black), out_lo = F(out_black),
                out_span = F(out_white) - F(out_black);
        map_colour_values(img, [=](F v) {
            F s = clamp01((v - black) / span);
            if (inv != F(1)) s = std::pow(s, inv);
            return clamp01(out_lo + s * out_span);
        });
    }
};

// The shape of equalize, auto_contrast and match_histogram: take the statistics of each plane of the image, make a
// mapping out of each (`make_map(plane, stats)`: the one thing that differs between them), apply the mappings.
template <class T, class MakeMap>
void remap_from_histogram(mat<T>& img, tone_mode mode, MakeMap&& make_map) {
    using kernel = tone_kernel<T>;
    if (img.empty()) return;
    const plan p = make_plan(img.channels(), mode);
    const std::vector<typename kernel::stats> st = kernel::analyse(img, p);
    std::vector<typename kernel::map> maps;
    maps.reserve(st.size());
    for (std::size_t i = 0; i < st.size(); ++i) maps.push_back(make_map(i, st[i]));
    kernel::apply(img, p, maps);
}


// ------------------------------------------------------------------------------------------------ CLAHE

// One tile's mapping, `bins + 1` numbers of the compute type in [0, 1]. A tile has 256 bins whatever the type, so that clip_limit (a
// multiple of the mean count of a bin) means the same on every depth. On 8 bits entry v is the new value of level v. On the other
// types (a wider integer, a float) entry k is the new value at the bin edge k / 256 of the range and the values in between are
// interpolated linearly (as fmap does): an integer level is read as level / max.
template <class F>
using clahe_table = std::vector<F>;

// Whether the table of a type is a map of knots with interpolation between them (floats and the integers of more than 8 bits).
template <class T>
constexpr bool clahe_interpolates() {
    if constexpr (std::is_floating_point_v<T>) return true;
    else return std::numeric_limits<T>::digits > 8;
}

// The bin a pixel has in plane `k`, or -1 for a NaN (floats only).
template <class T>
inline int clahe_level(const T* s, const plan& p, int k) noexcept {
    if constexpr (!traits::is_tabled_pixel_v<T>) {
        using F = fwork_t<T>;
        F v;
        if (p.luma_plane) {
            if (nan_value(s[0]) || nan_value(s[1]) || nan_value(s[2])) return -1;
            v = clamp01(luma_f(clamp01(read_unit(s[0])), clamp01(read_unit(s[1])), clamp01(read_unit(s[2]))));
        } else {
            if (nan_value(s[k])) return -1;
            v = clamp01(read_unit(s[k]));
        }
        const int b = int(v * F(fbins));
        return b > fbins - 1 ? fbins - 1 : b;
    } else {
        const std::int64_t level = p.luma_plane ? luma_int(s[0], s[1], s[2]) : std::int64_t(s[k]);
        return int((level * fbins) >> std::numeric_limits<T>::digits);  // floor(level * 256 / 2^digits)
    }
}

// The mapping of one tile from its histogram: the bins are cut at `clip_limit` times the mean count, what was cut is
// shared out evenly (the remainder, one count at a time, at evenly spaced bins) and the cumulative histogram is the
// mapping. A tile of at most one occupied bin (a flat patch, or no values) maps every value to itself: there is
// nothing to spread, and spreading it would invent contrast out of noise. Returns true for that identity.
template <class F>
bool clahe_table_of(hist_t h, double clip_limit, bool knots, clahe_table<F>& t) {
    const std::uint64_t nb = h.size();
    t.assign(std::size_t(nb) + 1, F(0));
    std::uint64_t n = total(h);
    int occupied = 0;
    for (std::uint64_t v : h) occupied += v != 0;
    if (occupied < 2) {
        for (std::uint64_t k = 0; k <= nb; ++k) t[std::size_t(k)] = knots ? F(k) / F(nb) : F(k) / F(nb - 1);
        return true;
    }
    const std::uint64_t clip = std::max<std::uint64_t>(1, std::uint64_t(clip_limit * double(n) / double(nb)));
    std::uint64_t excess = 0;
    for (std::uint64_t& v : h)
        if (v > clip) {
            excess += v - clip;
            v = clip;
        }
    const std::uint64_t batch = excess / nb;
    std::uint64_t residual = excess % nb;
    for (std::uint64_t& v : h) v += batch;
    if (residual > 0) {
        const std::uint64_t step = std::max<std::uint64_t>(nb / residual, 1);
        for (std::uint64_t i = 0; i < nb && residual > 0; i += step, --residual) ++h[std::size_t(i)];
    }
    n = total(h);  // the same count as before: what was cut was given back
    std::uint64_t cum = 0;
    if (knots) {
        t[0] = F(0);
        for (std::uint64_t k = 0; k < nb; ++k) {
            cum += h[std::size_t(k)];
            t[std::size_t(k) + 1] = F(double(cum) / double(n));
        }
    } else {
        for (std::uint64_t k = 0; k < nb; ++k) {
            cum += h[std::size_t(k)];
            t[std::size_t(k)] = F(double(cum) / double(n));
        }
        t[std::size_t(nb)] = t[std::size_t(nb) - 1];
    }
    return false;
}

template <class F>
inline F clahe_at(const clahe_table<F>& t, int level) noexcept { return t[std::size_t(level)]; }
template <class F>
inline F clahe_at(const clahe_table<F>& t, F v) noexcept {  // v in [0, 1]
    const F x = v * F(fbins);
    int k = int(x);
    if (k > fbins - 1) k = fbins - 1;
    return t[std::size_t(k)] + (x - F(k)) * (t[std::size_t(k) + 1] - t[std::size_t(k)]);
}

// Where a pixel sits among the tiles along one axis: the two tiles whose centres are nearest and the weight of the
// second. Before the first centre and after the last one a single tile counts.
template <class F>
struct clahe_axis {
    int a = 0, b = 0;
    F f = F(0);
};

template <class F>
std::vector<clahe_axis<F>> clahe_axis_of(int len, int tiles) {
    std::vector<clahe_axis<F>> ax;
    ax.resize(std::size_t(len));
    for (int i = 0; i < len; ++i) {
        const double u = (double(i) + 0.5) * double(tiles) / double(len) - 0.5;
        clahe_axis<F>& r = ax[std::size_t(i)];
        if (u <= 0.0) continue;
        const int a = int(u);
        if (a >= tiles - 1) {
            r.a = r.b = tiles - 1;
        } else {
            r.a = a;
            r.b = a + 1;
            r.f = F(u - double(a));
        }
    }
    return ax;
}

// The first value of tile t of `tiles` along an axis of `len` values: a value i belongs to tile i * tiles / len.
inline int clahe_edge(int t, int len, int tiles) noexcept {
    return int((std::uint64_t(t) * std::uint64_t(len) + std::uint64_t(tiles) - 1) / std::uint64_t(tiles));
}

template <class T>
void clahe_run(mat<T>& img, double clip_limit, int tx, int ty, tone_mode mode) {
    using F = fwork_t<T>;
    const plan p = make_plan(img.channels(), mode);
    const int w = img.width(), h = img.height(), c = p.channels;
    const std::size_t tiles = std::size_t(tx) * std::size_t(ty), planes = std::size_t(p.planes);

    constexpr int nb = fbins;
    constexpr bool knots = clahe_interpolates<T>();
    std::vector<clahe_table<F>> tables(planes * tiles);
    std::vector<char> identity(planes * tiles, 0);
    const double tile_cost = double(w) * double(h) / double(tiles) * double(p.planes) * float_ns;
    parallel_for(tiles, tile_cost, [&](std::size_t t0, std::size_t t1) {
        std::vector<hist_t> hist(planes, hist_t(std::size_t(nb)));
        for (std::size_t t = t0; t < t1; ++t) {
            const int i = int(t % std::size_t(tx)), j = int(t / std::size_t(tx));
            for (hist_t& hk : hist) std::fill(hk.begin(), hk.end(), std::uint64_t(0));
            const int x0 = clahe_edge(i, w, tx), x1 = clahe_edge(i + 1, w, tx);
            const int y0 = clahe_edge(j, h, ty), y1 = clahe_edge(j + 1, h, ty);
            for (int y = y0; y < y1; ++y) {
                const T* s = img.row(y) + std::size_t(x0) * std::size_t(c);
                for (int x = x0; x < x1; ++x, s += c)
                    for (int k = 0; k < p.planes; ++k) {
                        const int lv = clahe_level(s, p, k);
                        if (lv >= 0) ++hist[std::size_t(k)][std::size_t(lv)];
                    }
            }
            for (std::size_t k = 0; k < planes; ++k)
                identity[k * tiles + t] = clahe_table_of(hist[k], clip_limit, knots, tables[k * tiles + t]) ? 1 : 0;
        }
    });
    bool all_identity = true;
    for (char v : identity) all_identity = all_identity && v;
    if (all_identity) return;  // nothing to change (a flat picture): the bytes stay as they are

    const std::vector<clahe_axis<F>> xs = clahe_axis_of<F>(w, tx), ys = clahe_axis_of<F>(h, ty);
    parallel_for(std::size_t(h), double(w) * double(c) * float_ns * 4.0, [&](std::size_t y0, std::size_t y1) {
        for (std::size_t y = y0; y < y1; ++y) {
            const clahe_axis<F>& ay = ys[y];
            T* s = img.row(int(y));
            for (int x = 0; x < w; ++x, s += c) {
                const clahe_axis<F>& ax = xs[std::size_t(x)];
                // The new value of this pixel's level in plane k: its four nearest tiles' mappings, mixed.
                const auto mapped = [&](std::size_t k, auto level) {
                    const clahe_table<F>* base = tables.data() + k * tiles;
                    const F top = (F(1) - ax.f) * clahe_at(base[std::size_t(ay.a * tx + ax.a)], level) +
                                  ax.f * clahe_at(base[std::size_t(ay.a * tx + ax.b)], level);
                    const F bottom = (F(1) - ax.f) * clahe_at(base[std::size_t(ay.b * tx + ax.a)], level) +
                                     ax.f * clahe_at(base[std::size_t(ay.b * tx + ax.b)], level);
                    return (F(1) - ay.f) * top + ay.f * bottom;
                };
                if constexpr (traits::is_tabled_pixel_v<T>) {
                    const auto to_level = [](F v) { return clamp_level<T>(std::int64_t(v * F(top_v<T>) + F(0.5))); };
                    // what the tables are asked about: the level itself on 8 bits, level / max where they are interpolated
                    const auto at = [](std::int64_t level) {
                        if constexpr (clahe_interpolates<T>()) return F(level) / F(top_v<T>);
                        else return int(level);
                    };
                    if (p.luma_plane) {
                        const std::int64_t yy = luma_int(s[0], s[1], s[2]);
                        const std::int64_t d = to_level(mapped(0, at(yy))) - yy;
                        s[0] = T(clamp_level<T>(std::int64_t(s[0]) + d));
                        s[1] = T(clamp_level<T>(std::int64_t(s[1]) + d));
                        s[2] = T(clamp_level<T>(std::int64_t(s[2]) + d));
                    } else {
                        for (int k = 0; k < p.colour; ++k) s[k] = T(to_level(mapped(std::size_t(k), at(std::int64_t(s[k])))));
                    }
                } else {
                    if (p.luma_plane) {
                        if (nan_value(s[0]) || nan_value(s[1]) || nan_value(s[2])) continue;
                        const F r = clamp01(read_unit(s[0])), g = clamp01(read_unit(s[1])), b = clamp01(read_unit(s[2]));
                        const F yy = clamp01(luma_f(r, g, b));
                        const F d = clamp01(mapped(0, yy)) - yy;
                        s[0] = write_unit<T>(clamp01(r + d));
                        s[1] = write_unit<T>(clamp01(g + d));
                        s[2] = write_unit<T>(clamp01(b + d));
                    } else {
                        for (int k = 0; k < p.colour; ++k)
                            if (!nan_value(s[k])) s[k] = write_unit<T>(clamp01(mapped(std::size_t(k), clamp01(read_unit(s[k])))));
                    }
                }
            }
        }
    });
}

void check_clahe(float clip_limit, int tiles_x, int tiles_y) {
    if (!(clip_limit >= 1.0f) || !std::isfinite(clip_limit)) throw std::invalid_argument("clip_limit must be a finite number of at least 1");
    if (tiles_x < 1) throw std::invalid_argument("tiles_x must be at least 1");
    if (tiles_y < 0) throw std::invalid_argument("tiles_y must be at least 1 (or 0, the same as tiles_x)");
}

}  // namespace

// ============================================================================================ histograms

// The bin of an integer level: `bins` equal groups of levels, floor(level * bins / 2^digits) (a bin each when bins is the number of
// levels), computed in integers so that no level lands on the wrong side of a bin edge.
template <class T>
mat32i detail::histogram_mat(const mat<T>& src, int bins) {
    if (bins < 1 || bins > 65536) throw std::invalid_argument("bins must be between 1 and 65536");
    if (src.empty()) return mat32i();
    if (std::uint64_t(src.width()) * std::uint64_t(src.height()) > std::uint64_t(std::numeric_limits<std::int32_t>::max()))
        throw std::invalid_argument("too many values for a histogram of 32-bit counts");
    const int c = src.channels();
    mat32i h(bins, 1, c);
    std::int32_t* out = h.data();
    for (int y = 0; y < src.height(); ++y) {
        const T* s = src.row(y);
        for (int x = 0; x < src.width(); ++x, s += c)
            for (int k = 0; k < c; ++k) {
                std::size_t b;
                if constexpr (std::is_floating_point_v<T>) {
                    if (is_nan(s[k])) continue;
                    b = std::size_t(int(clamp01(s[k]) * T(bins)));
                    if (b > std::size_t(bins) - 1) b = std::size_t(bins) - 1;
                } else {
                    b = std::size_t((std::uint64_t(s[k]) * std::uint64_t(bins)) >> std::numeric_limits<T>::digits);
                }
                ++out[b * std::size_t(c) + std::size_t(k)];
            }
    }
    return h;
}

// ============================================================================================ tables

template <class T>
std::enable_if_t<traits::is_tabled_pixel_v<T>, mat<T>> gamma_lut(float g) {
    check_gamma(g);
    return mat<T>(int(levels_v<T>), 1, 1, gamma_table<T>(g));
}

template <class T>
std::enable_if_t<traits::is_tabled_pixel_v<T>, mat<T>> levels_lut(float in_black, float in_white, float g, float out_black, float out_white) {
    check_levels(in_black, in_white, g, out_black, out_white);
    return mat<T>(int(levels_v<T>), 1, 1, levels_table<T>(in_black, in_white, g, out_black, out_white));
}

namespace {
template <class T>
mat<T> apply_lut_to(const mat<T>& src, const mat<T>& lut) {
    const std::size_t levels = levels_v<T>;
    if (std::size_t(lut.width()) != levels || lut.height() != 1 || lut.empty())
        throw std::invalid_argument("a lut has one entry for each level (256 for 8 bits, 65536 for 16 bits) and 1 row (with one channel, or one per channel of the image)");
    if (src.empty()) return mat<T>();
    if (lut.channels() != 1 && lut.channels() != src.channels())
        throw std::invalid_argument("a lut has one channel or as many as the image");
    if (src.channels() > 4) throw std::invalid_argument("expected an image of 1 to 4 channels (gray, gray + alpha, RGB, RGBA)");
    mat<T> out(src.copy());
    const int lc = lut.channels();
    std::vector<T> tables(std::size_t(lc) * levels);  // one contiguous table per channel
    for (int k = 0; k < lc; ++k)
        for (std::size_t v = 0; v < levels; ++v) tables[std::size_t(k) * levels + v] = lut.data()[v * std::size_t(lc) + std::size_t(k)];
    apply_tables<T>(out, tables.data(), lc == 1 ? 0 : levels, out.channels());
    return out;
}
}  // namespace

image8u apply_lut(const mat8u& src, const mat8u& lut) { return image8u(apply_lut_to<std::uint8_t>(src, lut)); }
mat<std::uint16_t> apply_lut(const mat<std::uint16_t>& src, const mat<std::uint16_t>& lut) { return apply_lut_to<std::uint16_t>(src, lut); }

template STB_API mat<std::uint8_t> gamma_lut<std::uint8_t>(float);
template STB_API mat<std::uint16_t> gamma_lut<std::uint16_t>(float);
template STB_API mat<std::uint8_t> levels_lut<std::uint8_t>(float, float, float, float, float);
template STB_API mat<std::uint16_t> levels_lut<std::uint16_t>(float, float, float, float, float);
template STB_API mat32i detail::histogram_mat<std::uint8_t>(const mat<std::uint8_t>&, int);
template STB_API mat32i detail::histogram_mat<std::uint16_t>(const mat<std::uint16_t>&, int);
template STB_API mat32i detail::histogram_mat<std::uint32_t>(const mat<std::uint32_t>&, int);
template STB_API mat32i detail::histogram_mat<float>(const mat<float>&, int);
template STB_API mat32i detail::histogram_mat<double>(const mat<double>&, int);

// ============================================================================================ adjustments

template <class T>
detail::tone_t<T> detail::equalize_inplace_mat(mat<T>& img, tone_mode mode) {
    remap_from_histogram(img, mode, [](std::size_t, const auto& s) { return tone_kernel<T>::equalize(s); });
}

template <class T>
detail::tone_t<T> detail::auto_contrast_inplace_mat(mat<T>& img, float cutoff_percent, tone_mode mode) {
    check_cutoff(cutoff_percent);
    remap_from_histogram(img, mode, [&](std::size_t, const auto& s) { return tone_kernel<T>::auto_contrast(s, cutoff_percent); });
}

template <class T>
detail::tone_t<T> detail::match_histogram_inplace_mat(mat<T>& img, const mat<T>& reference, tone_mode mode) {
    using kernel = tone_kernel<T>;
    if (reference.empty()) throw std::invalid_argument("the reference is empty");
    if (img.empty()) return;
    if (reference.channels() != img.channels())
        throw std::invalid_argument("the reference must have the same number of channels as the image");
    const plan p = make_plan(img.channels(), mode);
    const std::vector<typename kernel::stats> refs = kernel::analyse(reference, p);
    kernel::check_reference(refs);
    remap_from_histogram(img, mode, [&](std::size_t i, const auto& s) { return kernel::match(s, refs[i]); });
}

template <class T>
detail::tone_t<T> detail::clahe_inplace_mat(mat<T>& img, float clip_limit, int tiles_x, int tiles_y, tone_mode mode) {
    check_clahe(clip_limit, tiles_x, tiles_y);
    if (tiles_y == 0) tiles_y = tiles_x;
    if (img.empty()) return;
    make_plan(img.channels(), mode);  // throws for 5 or more channels
    if (tiles_x > img.width() || tiles_y > img.height())
        throw std::invalid_argument("there cannot be more tiles than pixels along an axis");
    clahe_run(img, double(clip_limit), tiles_x, tiles_y, mode);
}

template <class T>
detail::tone_t<T> detail::gamma_inplace_mat(mat<T>& img, float g) {
    check_gamma(g);
    tone_kernel<T>::gamma(img, g);
}

template <class T>
detail::tone_t<T> detail::levels_inplace_mat(mat<T>& img, float in_black, float in_white, float g, float out_black,
                                                float out_white) {
    check_levels(in_black, in_white, g, out_black, out_white);
    tone_kernel<T>::levels(img, in_black, in_white, g, out_black, out_white);
}

// The element types libstb is built for: every pixel type (uint8_t, uint16_t, uint32_t, float, double). The templates are declared in
// stb/tone.hpp without a body, so these lines are what the rest of the program links to.
template STB_API void detail::equalize_inplace_mat<std::uint8_t>(mat<std::uint8_t>&, tone_mode);
template STB_API void detail::equalize_inplace_mat<std::uint16_t>(mat<std::uint16_t>&, tone_mode);
template STB_API void detail::equalize_inplace_mat<float>(mat<float>&, tone_mode);
template STB_API void detail::equalize_inplace_mat<std::uint32_t>(mat<std::uint32_t>&, tone_mode);
template STB_API void detail::equalize_inplace_mat<double>(mat<double>&, tone_mode);
template STB_API void detail::auto_contrast_inplace_mat<std::uint8_t>(mat<std::uint8_t>&, float, tone_mode);
template STB_API void detail::auto_contrast_inplace_mat<std::uint16_t>(mat<std::uint16_t>&, float, tone_mode);
template STB_API void detail::auto_contrast_inplace_mat<float>(mat<float>&, float, tone_mode);
template STB_API void detail::auto_contrast_inplace_mat<std::uint32_t>(mat<std::uint32_t>&, float, tone_mode);
template STB_API void detail::auto_contrast_inplace_mat<double>(mat<double>&, float, tone_mode);
template STB_API void detail::match_histogram_inplace_mat<std::uint8_t>(mat<std::uint8_t>&, const mat<std::uint8_t>&, tone_mode);
template STB_API void detail::match_histogram_inplace_mat<std::uint16_t>(mat<std::uint16_t>&, const mat<std::uint16_t>&, tone_mode);
template STB_API void detail::match_histogram_inplace_mat<float>(mat<float>&, const mat<float>&, tone_mode);
template STB_API void detail::match_histogram_inplace_mat<std::uint32_t>(mat<std::uint32_t>&, const mat<std::uint32_t>&, tone_mode);
template STB_API void detail::match_histogram_inplace_mat<double>(mat<double>&, const mat<double>&, tone_mode);
template STB_API void detail::clahe_inplace_mat<std::uint8_t>(mat<std::uint8_t>&, float, int, int, tone_mode);
template STB_API void detail::clahe_inplace_mat<std::uint16_t>(mat<std::uint16_t>&, float, int, int, tone_mode);
template STB_API void detail::clahe_inplace_mat<float>(mat<float>&, float, int, int, tone_mode);
template STB_API void detail::clahe_inplace_mat<std::uint32_t>(mat<std::uint32_t>&, float, int, int, tone_mode);
template STB_API void detail::clahe_inplace_mat<double>(mat<double>&, float, int, int, tone_mode);
template STB_API void detail::gamma_inplace_mat<std::uint8_t>(mat<std::uint8_t>&, float);
template STB_API void detail::gamma_inplace_mat<std::uint16_t>(mat<std::uint16_t>&, float);
template STB_API void detail::gamma_inplace_mat<float>(mat<float>&, float);
template STB_API void detail::gamma_inplace_mat<std::uint32_t>(mat<std::uint32_t>&, float);
template STB_API void detail::gamma_inplace_mat<double>(mat<double>&, float);
template STB_API void detail::levels_inplace_mat<std::uint8_t>(mat<std::uint8_t>&, float, float, float, float, float);
template STB_API void detail::levels_inplace_mat<std::uint16_t>(mat<std::uint16_t>&, float, float, float, float, float);
template STB_API void detail::levels_inplace_mat<float>(mat<float>&, float, float, float, float, float);
template STB_API void detail::levels_inplace_mat<std::uint32_t>(mat<std::uint32_t>&, float, float, float, float, float);
template STB_API void detail::levels_inplace_mat<double>(mat<double>&, float, float, float, float, float);

std::string_view tone_mode_name(tone_mode m) noexcept {
    switch (m) {
        case tone_mode::luma: return "luma";
        case tone_mode::per_channel: return "per_channel";
    }
    return {};
}

tone_mode tone_mode_from_name(std::string_view name) {
    for (const tone_mode m : {tone_mode::luma, tone_mode::per_channel})
        if (name == tone_mode_name(m)) return m;
    throw std::invalid_argument("unknown tone mode \"" + std::string(name) + "\": use luma or per_channel");
}

}  // namespace stb
