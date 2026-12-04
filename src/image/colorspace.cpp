#include "stb/colorspace.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

#include "stb/parallel.hpp"
#include "stb/traits.hpp"

namespace stb {
namespace {

using utils::parallel_for;

// A floor of what one core does (ns) per pixel, so that a doubtful case stays on one thread (stb/parallel.hpp).
constexpr double pixel_ns = 4.0;

template <class F>
inline F clamp01(F v) noexcept { return v < F(0) ? F(0) : (v > F(1) ? F(1) : v); }  // NaN passes
template <class F>
inline F minf(F a, F b) noexcept { return a < b ? a : b; }
template <class F>
inline F maxf(F a, F b) noexcept { return a > b ? a : b; }

// ------------------------------------------------------------------------------------------------ the maths
// Every function turns three numbers of the working type F (traits::compute_t: float, or double for 32 bits and for
// double; in 0 to 1, the hue in turns) into three of them.

template <class F>
using conversion = void (*)(const F* in, F* out);

template <class F>
void copy3(const F* in, F* out) noexcept {
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[2];
}

// The hue (in turns, [0, 1)) of a colour whose largest channel is mx and whose range (largest - smallest) is d > 0.
template <class F>
inline F hue_of(F r, F g, F b, F mx, F d) noexcept {
    F h;
    if (mx == r) {
        h = (g - b) / d;
        if (h < F(0)) h += F(6);
    } else if (mx == g) {
        h = (b - r) / d + F(2);
    } else {
        h = (r - g) / d + F(4);
    }
    h /= F(6);
    return h >= F(1) ? F(0) : h;
}

// hue, saturation, value from red, green, blue
template <class F>
void rgb_to_hsv(const F* in, F* out) noexcept {
    const F r = in[0], g = in[1], b = in[2];
    const F mx = maxf(r, maxf(g, b)), mn = minf(r, minf(g, b));
    const F d = mx - mn;
    out[0] = d > F(0) ? hue_of(r, g, b, mx, d) : F(0);
    out[1] = mx > F(0) ? d / mx : F(0);
    out[2] = mx;
}

template <class F>
void hsv_to_rgb(const F* in, F* out) noexcept {
    F h = in[0];
    h -= std::floor(h);  // the hue wraps
    const F s = clamp01(in[1]), v = clamp01(in[2]);
    const F h6 = h * F(6);
    const int sector = int(h6) % 6;  // h6 is in [0, 6]: 6 (a rounding of a hue just below 1) is red again
    const F f = h6 - std::floor(h6);
    const F p = v * (F(1) - s), q = v * (F(1) - s * f), t = v * (F(1) - s * (F(1) - f));
    switch (sector) {
        case 0: out[0] = v, out[1] = t, out[2] = p; break;
        case 1: out[0] = q, out[1] = v, out[2] = p; break;
        case 2: out[0] = p, out[1] = v, out[2] = t; break;
        case 3: out[0] = p, out[1] = q, out[2] = v; break;
        case 4: out[0] = t, out[1] = p, out[2] = v; break;
        default: out[0] = v, out[1] = p, out[2] = q; break;
    }
}

// hue, saturation, lightness from red, green, blue
template <class F>
void rgb_to_hsl(const F* in, F* out) noexcept {
    const F r = in[0], g = in[1], b = in[2];
    const F mx = maxf(r, maxf(g, b)), mn = minf(r, minf(g, b));
    const F d = mx - mn;
    const F l = (mx + mn) / F(2);
    const F denom = F(1) - std::fabs(F(2) * l - F(1));
    out[0] = d > F(0) ? hue_of(r, g, b, mx, d) : F(0);
    out[1] = (d > F(0) && denom > F(0)) ? clamp01(d / denom) : F(0);
    out[2] = l;
}

template <class F>
void hsl_to_rgb(const F* in, F* out) noexcept {
    const F s = clamp01(in[1]), l = clamp01(in[2]);
    const F v = l + s * minf(l, F(1) - l);
    const F hsv[3] = {in[0], v > F(0) ? F(2) * (F(1) - l / v) : F(0), v};
    hsv_to_rgb(hsv, out);
}

template <class F>
void rgb_to_ycbcr(const F* in, F* out) noexcept {
    const F r = in[0], g = in[1], b = in[2];
    const F y = F(0.299) * r + F(0.587) * g + F(0.114) * b;
    out[0] = clamp01(y);
    out[1] = clamp01(F(0.5) + (b - y) / F(1.772));
    out[2] = clamp01(F(0.5) + (r - y) / F(1.402));
}

template <class F>
void ycbcr_to_rgb(const F* in, F* out) noexcept {
    const F y = in[0], cb = in[1] - F(0.5), cr = in[2] - F(0.5);
    const F r = y + F(1.402) * cr, b = y + F(1.772) * cb;
    const F g = (y - F(0.299) * r - F(0.114) * b) / F(0.587);
    out[0] = clamp01(r);
    out[1] = clamp01(g);
    out[2] = clamp01(b);
}

template <class F>
conversion<F> to_rgb_of(color_space s) {
    switch (s) {
        case color_space::rgb: return copy3<F>;
        case color_space::hsv: return hsv_to_rgb<F>;
        case color_space::hsl: return hsl_to_rgb<F>;
        case color_space::ycbcr: return ycbcr_to_rgb<F>;
    }
    throw std::invalid_argument("unknown colour space");
}
template <class F>
conversion<F> from_rgb_of(color_space s) {
    switch (s) {
        case color_space::rgb: return copy3<F>;
        case color_space::hsv: return rgb_to_hsv<F>;
        case color_space::hsl: return rgb_to_hsl<F>;
        case color_space::ycbcr: return rgb_to_ycbcr<F>;
    }
    throw std::invalid_argument("unknown colour space");
}

bool has_hue(color_space s) noexcept { return s == color_space::hsv || s == color_space::hsl; }

// --------------------------------------------------------------------------------------- values <-> numbers
// A level of an unsigned type is level / max (everything, the hue included); the hue of 8 bits is the one exception
// and has 256 steps for the whole turn (a hue that rounds up to 1 is 0 again). A float or double is read as it is
// (the hue wraps, the rest is clamped to [0, 1]) and written as it is.

template <class T, class F>
inline F decode(T v) noexcept {
    if constexpr (std::is_floating_point_v<T>) return clamp01(F(v));
    else return F(v) / F(std::numeric_limits<T>::max());
}
template <class T, class F>
inline F decode_hue(T v) noexcept {
    if constexpr (std::is_floating_point_v<T>) return F(v);
    else if constexpr (std::is_same_v<T, std::uint8_t>) return F(v) / F(256);
    else return F(v) / F(std::numeric_limits<T>::max());
}

template <class T, class F>
inline T encode(F v) noexcept {
    if constexpr (std::is_floating_point_v<T>) {
        return T(v);
    } else {
        v = v > F(0) ? v : F(0);
        v = v < F(1) ? v : F(1);
        return T(v * F(std::numeric_limits<T>::max()) + F(0.5));
    }
}
template <class T, class F>
inline T encode_hue(F v) noexcept {
    if constexpr (std::is_same_v<T, std::uint8_t>) return T(int(v * F(256) + F(0.5)) & 255);
    else return encode<T, F>(v);
}

}  // namespace

template <class T>
traits::if_pixel_value_t<T> detail::convert_color_inplace_mat(mat<T>& img, color_space from, color_space to) {
    using F = traits::compute_t<T>;
    const conversion<F> into_rgb = to_rgb_of<F>(from), out_of_rgb = from_rgb_of<F>(to);  // throw for an unknown space
    if (img.empty()) return;
    const int c = img.channels();
    if (c != 3 && c != 4) throw std::invalid_argument("a colour conversion needs an image of 3 or 4 channels (RGB or RGBA)");
    if (from == to) return;
    const bool hue_in = has_hue(from), hue_out = has_hue(to);

    parallel_for(std::size_t(img.height()), double(img.width()) * pixel_ns, [&](std::size_t b, std::size_t e) {
        for (std::size_t y = b; y < e; ++y) {
            T* row = img.row(int(y));
            for (int x = 0; x < img.width(); ++x) {
                T* px = row + std::size_t(x) * std::size_t(c);
                F v[3], rgb[3], res[3];
                for (int k = 0; k < 3; ++k) v[k] = (hue_in && k == 0) ? decode_hue<T, F>(px[k]) : decode<T, F>(px[k]);
                if constexpr (std::is_floating_point_v<T>) {
                    if (v[0] != v[0] || v[1] != v[1] || v[2] != v[2]) {  // a NaN
                        px[0] = px[1] = px[2] = std::numeric_limits<T>::quiet_NaN();
                        continue;
                    }
                }
                into_rgb(v, rgb);
                out_of_rgb(rgb, res);
                for (int k = 0; k < 3; ++k) px[k] = (hue_out && k == 0) ? encode_hue<T, F>(res[k]) : encode<T, F>(res[k]);
            }
        }
    });
}

#define STB_COLORSPACE_INSTANTIATE(T) \
    template STB_API void detail::convert_color_inplace_mat<T>(mat<T>&, color_space, color_space);

STB_COLORSPACE_INSTANTIATE(std::uint8_t)
STB_COLORSPACE_INSTANTIATE(std::uint16_t)
STB_COLORSPACE_INSTANTIATE(std::uint32_t)
STB_COLORSPACE_INSTANTIATE(float)
STB_COLORSPACE_INSTANTIATE(double)
#undef STB_COLORSPACE_INSTANTIATE

std::string_view color_space_name(color_space s) noexcept {
    switch (s) {
        case color_space::rgb: return "rgb";
        case color_space::hsv: return "hsv";
        case color_space::hsl: return "hsl";
        case color_space::ycbcr: return "ycbcr";
    }
    return {};
}

color_space color_space_from_name(std::string_view name) {
    for (const color_space s : {color_space::rgb, color_space::hsv, color_space::hsl, color_space::ycbcr})
        if (name == color_space_name(s)) return s;
    throw std::invalid_argument("unknown color space \"" + std::string(name) + "\": use rgb, hsv, hsl or ycbcr");
}

}  // namespace stb
