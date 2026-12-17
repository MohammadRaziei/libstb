#pragma once

// Internal: the per-row pixel kernels (channel conversion, alpha blending, premultiplying). Written once as
// always-inline templates; ops.cpp instantiates them as plain code and with the AVX2
// target attribute, kernels_scalar.cpp with auto-vectorisation off. They are
// branchless on purpose: a data-dependent branch is what stops the vectoriser. Every
// instantiation computes the same integers, so the results are bit-identical.

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace stb {
namespace detail {

inline std::uint8_t luma(int r, int g, int b) {
    // 0.299 R + 0.587 G + 0.114 B in 16-bit fixed point (19595 + 38470 + 7471 == 65536),
    // rounded: the same integer formula as Pillow's convert("L").
    return std::uint8_t((r * 19595 + g * 38470 + b * 7471 + 0x8000) >> 16);
}

#if defined(__GNUC__) || defined(__clang__)
#define STB_INLINE inline __attribute__((always_inline))
#else
#define STB_INLINE inline
#endif

using row_fn = void (*)(const std::uint8_t* src, std::uint8_t* dst, std::size_t pixels);

// The four premultiply row kernels: the layout of the premultiplied side is either the packed ARGB32
// word (the public rgba_to_premultiplied_argb pair) or the same bytes R, G, B, A as the straight side
// (image::premultiplied / unpremultiplied).
enum class premultiply_kind { to_argb, from_argb, to_rgba, from_rgba };

template <int SC, int DC>
STB_INLINE void convert_row(const std::uint8_t* s, std::uint8_t* d, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i, s += SC, d += DC) {
        if constexpr (DC <= 2) {
            d[0] = SC <= 2 ? s[0] : luma(s[0], s[1], s[2]);
            if constexpr (DC == 2) d[1] = (SC == 2 || SC == 4) ? s[SC - 1] : std::uint8_t(255);
        } else {
            if constexpr (SC <= 2) {
                d[0] = d[1] = d[2] = s[0];
            } else {
                d[0] = s[0], d[1] = s[1], d[2] = s[2];
            }
            if constexpr (DC == 4) d[3] = (SC == 2 || SC == 4) ? s[SC - 1] : std::uint8_t(255);
        }
    }
}

// Source over destination, straight (non-premultiplied) alpha, for a source WITH alpha
// (SC 2 or 4). The overlay's colour is taken in the destination's colour model (gray
// destination: luma of an RGB overlay; RGB destination: gray replicated).
//
// Destination without alpha:   d' = (s*sa + d*(255-sa) + 127) / 255
// Destination with alpha, with ws = 255*sa, wd = da*(255-sa), den = ws + wd:
//     d' = round-down((s*ws + d*wd + den/2) / den) = d + floor(((s-d)*ws + den/2) / den)
//     a' = (den + 127) / 255
// The second form keeps the numerator below 2^24, so it is exact in a float and the
// division can be a (correctly rounded) float division: floor(q) = trunc(q) minus one
// when truncation went up. Checked against the plain integer division for every
// (sa, da, colour pair) in the tests. den == 0 only when both alphas are 0, and then
// the formula returns the destination unchanged.
// RGBA over RGBA, the common case: a pixel is one 32-bit word, so the vectoriser works on
// whole registers of pixels instead of shuffling bytes in and out.
STB_INLINE void composite_rgba_row(const std::uint8_t* s, std::uint8_t* d, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) {
        std::uint32_t sv, dv;
        std::memcpy(&sv, s + 4 * i, 4);
        std::memcpy(&dv, d + 4 * i, 4);
        const int sa = int(sv >> 24), da = int(dv >> 24);
        const int ws = sa * 255, wd = da * (255 - sa), den = ws + wd, half = den / 2;
        const float fden = float(den + int(den == 0));
        std::uint32_t out = std::uint32_t((den + 127) / 255) << 24;
        for (int k = 0; k < 3; ++k) {
            const int dk = int((dv >> (8 * k)) & 255), diff = int((sv >> (8 * k)) & 255) - dk;
            const float q = float(diff * ws + half) / fden;
            int t = int(q);
            t -= int(float(t) > q);
            out |= std::uint32_t(dk + t) << (8 * k);
        }
        std::memcpy(d + 4 * i, &out, 4);
    }
}

template <int SC, int DC>
STB_INLINE void composite_row(const std::uint8_t* s, std::uint8_t* d, std::size_t n) {
    if constexpr (SC == 4 && DC == 4) {
        composite_rgba_row(s, d, n);
    } else {
        constexpr bool dst_alpha = DC == 2 || DC == 4;
        constexpr int NC = DC <= 2 ? 1 : 3;  // colour channels of the destination
        for (std::size_t i = 0; i < n; ++i, s += SC, d += DC) {
            const int sa = s[SC - 1];
            int sc[NC];
            if constexpr (NC == 1) {
                sc[0] = SC == 2 ? s[0] : luma(s[0], s[1], s[2]);
            } else {
                for (int k = 0; k < 3; ++k) sc[k] = SC == 2 ? s[0] : s[k];
            }
            if constexpr (!dst_alpha) {
                for (int k = 0; k < NC; ++k) d[k] = std::uint8_t((sc[k] * sa + int(d[k]) * (255 - sa) + 127) / 255);
            } else {
                const int da = d[DC - 1];
                const int ws = sa * 255, wd = da * (255 - sa), den = ws + wd, half = den / 2;
                const float fden = float(den + int(den == 0));
                for (int k = 0; k < NC; ++k) {
                    const int dk = d[k];
                    const float q = float((sc[k] - dk) * ws + half) / fden;
                    int t = int(q);  // truncates toward zero
                    t -= int(float(t) > q);
                    d[k] = std::uint8_t(dk + t);
                }
                d[DC - 1] = std::uint8_t((den + 127) / 255);
            }
        }
    }
}

// Straight RGBA bytes <-> premultiplied ARGB32 (the 32-bit word 0xAARRGGBB, native-endian),
// the layout rasterizers draw into. Like composite_rgba_row, a pixel is handled as one 32-bit
// word, which assumes a little-endian host: an RGBA pixel read as a word is A<<24 | B<<16 |
// G<<8 | R. The integers are exactly the reference formulas:
//
//   premultiply:    c' = c * a / 255                  (a == 0 gives 0, a == 255 gives c)
//   unpremultiply:  c' = c * 255 / a, a == 0 gives 0  (stored in a byte: a value above 255,
//                   which only invalid input (c > a) can give, wraps modulo 256)
//
// premultiply needs no special case: floor(v / 255) == (v + 1 + (v >> 8)) >> 8 for every v up
// to 65025 (c * a), and it maps v = 0 to 0 and v = 255 * c to c. unpremultiply divides in
// float: c * 255 is at most 65025, below 2^24, so the correctly rounded quotient truncates to
// exactly floor(c * 255 / a) (checked for every (c, a) in the tests). a == 0 divides by 1 and
// the result is masked to 0.

// One channel of either conversion (also used for the gray + alpha pairs, which have one channel).
STB_INLINE std::uint32_t premultiply_channel(std::uint32_t c, std::uint32_t a) {
    const std::uint32_t v = c * a;
    return (v + 1 + (v >> 8)) >> 8;
}

STB_INLINE std::uint32_t unpremultiply_channel(std::uint32_t c, std::uint32_t a) {
    const float fa = float(a + std::uint32_t(a == 0));
    return std::uint32_t(int(float(int(c) * 255) / fa)) & 255 & (0u - std::uint32_t(a != 0));
}

STB_INLINE std::uint32_t rgba_word_to_premultiplied_argb(std::uint32_t w) {
    const std::uint32_t a = w >> 24;
    return (a << 24) | (premultiply_channel(w & 255, a) << 16) | (premultiply_channel((w >> 8) & 255, a) << 8) |
           premultiply_channel((w >> 16) & 255, a);
}

STB_INLINE std::uint32_t premultiplied_argb_to_rgba_word(std::uint32_t v) {
    const std::uint32_t a = v >> 24;
    return (a << 24) | (unpremultiply_channel(v & 255, a) << 16) | (unpremultiply_channel((v >> 8) & 255, a) << 8) |
           unpremultiply_channel((v >> 16) & 255, a);
}

// With alpha 255 both conversions only swap R and B (c * 255 / 255 == c), in either direction.
STB_INLINE std::uint32_t swap_red_blue(std::uint32_t w) {
    return (w & 0xFF00FF00u) | ((w & 0xFFu) << 16) | ((w >> 16) & 0xFFu);
}

// One row of n pixels: straight RGBA -> premultiplied ARGB32, or (Inverse) the other way.
// s == d is fine (each pixel is read before it is written); other overlaps are not.
//
// Rasterized images are mostly opaque, and for alpha 255 the arithmetic is wasted, so the row is
// taken 32 pixels at a time: a block whose alphas are all 255 (an AND over the 32 words) only
// swaps R and B, any other block runs the arithmetic. Both are plain constant-length loops, which
// is what the vectoriser wants; the arithmetic is branchless, so its speed does not depend on
// the alpha values. Same integers as the one-pixel-at-a-time loop.
template <premultiply_kind K>
STB_INLINE void premultiply_pixels(const std::uint8_t* s, std::uint8_t* d, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) {
        std::uint32_t w;
        std::memcpy(&w, s + 4 * i, 4);
        if (K == premultiply_kind::to_argb)
            w = rgba_word_to_premultiplied_argb(w);
        else if (K == premultiply_kind::from_argb)
            w = premultiplied_argb_to_rgba_word(w);
        else if (K == premultiply_kind::to_rgba)
            w = swap_red_blue(rgba_word_to_premultiplied_argb(w));
        else
            w = premultiplied_argb_to_rgba_word(swap_red_blue(w));
        std::memcpy(d + 4 * i, &w, 4);
    }
}

STB_INLINE void swap_red_blue_pixels(const std::uint8_t* s, std::uint8_t* d, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) {
        std::uint32_t w;
        std::memcpy(&w, s + 4 * i, 4);
        w = swap_red_blue(w);
        std::memcpy(d + 4 * i, &w, 4);
    }
}

template <premultiply_kind K>
STB_INLINE void premultiply_row(const std::uint8_t* s, std::uint8_t* d, std::size_t n) {
    constexpr std::size_t block = 32;
    std::size_t i = 0;
    for (; i + block <= n; i += block) {
        const std::uint8_t* sp = s + 4 * i;
        std::uint32_t all = ~0u;
        for (std::size_t k = 0; k < block; ++k) {
            std::uint32_t w;
            std::memcpy(&w, sp + 4 * k, 4);
            all &= w;
        }
        if ((all >> 24) != 255u)
            premultiply_pixels<K>(sp, d + 4 * i, block);
        else if (K == premultiply_kind::to_argb || K == premultiply_kind::from_argb)
            swap_red_blue_pixels(sp, d + 4 * i, block);
        else if (sp != d + 4 * i)
            std::memcpy(d + 4 * i, sp, 4 * block);  // opaque, same layout: nothing to compute
    }
    premultiply_pixels<K>(s + 4 * i, d + 4 * i, n - i);
}

// ---- permute: output channel k of a pixel is input channel spec.order[k] -----------------------------------
// The kernels behind stb::permute_channels. Every one reads a whole pixel before it writes it, so s == d is fine.

struct permute_spec {
    int sc = 0;  // channels of a source pixel, 1..4
    int dc = 0;  // channels of a destination pixel, 1..4
    std::uint8_t order[4] = {0, 0, 0, 0};
};
using permute_fn = void (*)(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const permute_spec& spec);

// Bit offset of byte k of a pixel that is loaded as one 32-bit word.
STB_INLINE std::uint32_t word_shift(unsigned k) {
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return 8u * (3u - k);
#else
    return 8u * k;
#endif
}

// 4 -> 4 channels, any order: a pixel is one word and the four source shifts are the same for every pixel, so the
// compiler turns the loop into SIMD shifts and masks on every backend (SSE2, AVX2, NEON), with no table of orders.
STB_INLINE void permute4_row(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const permute_spec& spec) {
    const std::uint32_t i0 = word_shift(spec.order[0]), i1 = word_shift(spec.order[1]);
    const std::uint32_t i2 = word_shift(spec.order[2]), i3 = word_shift(spec.order[3]);
    for (std::size_t i = 0; i < n; ++i) {
        std::uint32_t w;
        std::memcpy(&w, s + 4 * i, 4);
        const std::uint32_t o = (((w >> i0) & 0xFFu) << word_shift(0)) | (((w >> i1) & 0xFFu) << word_shift(1)) |
                                (((w >> i2) & 0xFFu) << word_shift(2)) | (((w >> i3) & 0xFFu) << word_shift(3));
        std::memcpy(d + 4 * i, &o, 4);
    }
}

// 3 -> 3 channels, the order known at compile time (the six of them are instantiated), which is what lets the
// compiler use byte shuffles for the stride-3 loads.
template <int A, int B, int C>
STB_INLINE void permute3_row(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const permute_spec&) {
    for (std::size_t i = 0; i < n; ++i, s += 3, d += 3) {
        const std::uint8_t p[3] = {s[0], s[1], s[2]};
        d[0] = p[A];
        d[1] = p[B];
        d[2] = p[C];
    }
}

// 4 -> 3 channels (BGR from RGBA and the like): the same word as permute4_row, written with a 4-byte store that the
// next pixel overwrites, so it is one store per pixel; the last pixel of the row stores just its 3 bytes.
STB_INLINE void permute4to3_row(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const permute_spec& spec) {
    if (n == 0) return;
    const std::uint32_t i0 = word_shift(spec.order[0]), i1 = word_shift(spec.order[1]), i2 = word_shift(spec.order[2]);
    auto word = [&](std::size_t i) {
        std::uint32_t w;
        std::memcpy(&w, s + 4 * i, 4);
        return (((w >> i0) & 0xFFu) << word_shift(0)) | (((w >> i1) & 0xFFu) << word_shift(1)) |
               (((w >> i2) & 0xFFu) << word_shift(2));
    };
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const std::uint32_t o = word(i);
        std::memcpy(d + 3 * i, &o, 4);
    }
    const std::uint32_t o = word(n - 1);
    std::memcpy(d + 3 * (n - 1), &o, 3);
}

// Every other case: SC channels in, DC out (1 to 4 each), repeats and drops allowed, the order read at run time.
template <int SC, int DC>
STB_INLINE void permute_any_row(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const permute_spec& spec) {
    for (std::size_t i = 0; i < n; ++i, s += SC, d += DC) {
        std::uint8_t p[SC];
        for (int c = 0; c < SC; ++c) p[c] = s[c];
        for (int c = 0; c < DC; ++c) d[c] = p[spec.order[c]];
    }
}

// K is one backend's set of the kernels above: K::p4, K::p43, K::template p3<A, B, C> and K::template any<SC, DC>
// (the same bodies, compiled the way that backend is: plain, with the AVX2 target attribute, or with
// auto-vectorisation off).
template <class K>
permute_fn pick_permute_kernel(const permute_spec& spec) {
    if (spec.sc == 4 && spec.dc == 4) return &K::p4;
    if (spec.sc == 4 && spec.dc == 3) return &K::p43;
    if (spec.sc == 3 && spec.dc == 3) {
        switch (spec.order[0] * 9 + spec.order[1] * 3 + spec.order[2]) {
            case 0 * 9 + 1 * 3 + 2: return &K::template p3<0, 1, 2>;
            case 0 * 9 + 2 * 3 + 1: return &K::template p3<0, 2, 1>;
            case 1 * 9 + 0 * 3 + 2: return &K::template p3<1, 0, 2>;
            case 1 * 9 + 2 * 3 + 0: return &K::template p3<1, 2, 0>;
            case 2 * 9 + 0 * 3 + 1: return &K::template p3<2, 0, 1>;
            case 2 * 9 + 1 * 3 + 0: return &K::template p3<2, 1, 0>;
            default: break;  // a repeat, e.g. {0, 0, 2}
        }
    }
#define STB_PERMUTE_ANY(SC, DC) \
    case SC * 10 + DC: return &K::template any<SC, DC>;
    switch (spec.sc * 10 + spec.dc) {
        STB_PERMUTE_ANY(1, 1) STB_PERMUTE_ANY(1, 2) STB_PERMUTE_ANY(1, 3) STB_PERMUTE_ANY(1, 4)
        STB_PERMUTE_ANY(2, 1) STB_PERMUTE_ANY(2, 2) STB_PERMUTE_ANY(2, 3) STB_PERMUTE_ANY(2, 4)
        STB_PERMUTE_ANY(3, 1) STB_PERMUTE_ANY(3, 2) STB_PERMUTE_ANY(3, 3) STB_PERMUTE_ANY(3, 4)
        STB_PERMUTE_ANY(4, 1) STB_PERMUTE_ANY(4, 2) STB_PERMUTE_ANY(4, 3) STB_PERMUTE_ANY(4, 4)
        default: return &K::template any<4, 4>;  // not reached: the channel counts are checked by the caller
    }
#undef STB_PERMUTE_ANY
}

// The (source channels, destination channels) pairs the pickers dispatch on, as case labels.
// PICK(FN, SC, DC) names the instantiation to return for FN in {convert, composite}.
#define STB_CONVERT_CASES(PICK) \
    case 12: return PICK(convert, 1, 2); \
    case 13: return PICK(convert, 1, 3); \
    case 14: return PICK(convert, 1, 4); \
    case 21: return PICK(convert, 2, 1); \
    case 23: return PICK(convert, 2, 3); \
    case 24: return PICK(convert, 2, 4); \
    case 31: return PICK(convert, 3, 1); \
    case 32: return PICK(convert, 3, 2); \
    case 34: return PICK(convert, 3, 4); \
    case 41: return PICK(convert, 4, 1); \
    case 42: return PICK(convert, 4, 2); \
    case 43: return PICK(convert, 4, 3);

#define STB_COMPOSITE_CASES(PICK) \
    case 21: return PICK(composite, 2, 1); \
    case 22: return PICK(composite, 2, 2); \
    case 23: return PICK(composite, 2, 3); \
    case 24: return PICK(composite, 2, 4); \
    case 41: return PICK(composite, 4, 1); \
    case 42: return PICK(composite, 4, 2); \
    case 43: return PICK(composite, 4, 3);

// The same kernels compiled with auto-vectorisation off (kernels_scalar.cpp).
row_fn pick_convert_scalar(int sc, int dc);
row_fn pick_composite_scalar(int sc, int dc);  // sc is 2 or 4
row_fn pick_premultiply_scalar(premultiply_kind kind);
permute_fn pick_permute_scalar(const permute_spec& spec);

// Hand-written SSE2 kernels (kernels_sse2.cpp) for the pairs the compiler does not
// vectorise well; nullptr when there is none for the pair (or no SSE2 in this build), and
// the caller then uses the compiler-vectorised loop.
row_fn pick_convert_sse2(int sc, int dc);
row_fn pick_composite_sse2(int sc, int dc);

}  // namespace detail
}  // namespace stb
