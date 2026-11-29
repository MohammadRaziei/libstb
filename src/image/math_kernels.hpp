#pragma once
// Internal: the numeric row kernels every filter is built from. A filter never loops over pixels
// itself: it asks for a row of the compute type F (float for 8 and 16 bits and for float, double for 32
// bits and for double: traits::compute_t), calls these, and stores the row. That keeps the SIMD in one
// place (here), the threading in another (util/parallel.hpp, used by the callers) and the algorithms
// in terms of both.
//
// Every kernel is a template, written once as an always-inline function over the types it works on: how
// many values go through a register is the compiler's choice from sizeof(F) (4 floats, 2 doubles per SSE
// register, twice that with AVX2). A backend is those templates built for one instruction set (math_ops.cpp:
// the platform baseline and AVX2 with the target attribute; math_scalar.cpp: auto-vectorisation off), and
// the three of them are the three backends of stb::set_simd(). A row kernel exists for each F, a conversion
// kernel for each (pixel type, F) pair: nothing is written for one type only.
//
// Every kernel computes each output value from its inputs in one fixed order, with no horizontal
// reduction across lanes and no fused multiply-add (the files are built with -ffp-contract=off), so
// all backends return the same bits, and so does any split of the work between threads.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

#include "image/kernels.hpp"  // STB_INLINE
#include "image/simd.hpp"
#include "stb/traits.hpp"

namespace stb {
namespace detail {

#if defined(__GNUC__) || defined(__clang__) || defined(_MSC_VER)
#define STB_RESTRICT __restrict
#else
#define STB_RESTRICT
#endif

// Outputs per block of the FIR kernels: 128 bytes of running sums that stay in registers while the taps
// stream past (32 floats, 16 doubles: 4 AVX2 registers either way, or 8 SSE ones).
template <class F>
constexpr std::size_t fir_block_v = 128 / sizeof(F);

// value / max as F: a level of an unsigned type is read as 0 to 1, a real division (not a multiply by 1/max) so that max
// lands on exactly 1. A floating type is only widened or narrowed.
template <class T, class F>
STB_INLINE void to_compute_row(const T* STB_RESTRICT s, F* STB_RESTRICT d, std::size_t n) {
    if constexpr (std::is_floating_point_v<T>) {
        for (std::size_t i = 0; i < n; ++i) d[i] = F(s[i]);
    } else {
        constexpr F top = F(std::numeric_limits<T>::max());
        for (std::size_t i = 0; i < n; ++i) d[i] = F(s[i]) / top;
    }
}

// round(clamp(v, 0, 1) * max) for an unsigned type. The first comparison is false for NaN, which therefore becomes 0 (a cast of
// NaN to an integer is undefined).
template <class F, class T>
STB_INLINE void from_compute_row(const F* STB_RESTRICT s, T* STB_RESTRICT d, std::size_t n) {
    if constexpr (std::is_floating_point_v<T>) {
        for (std::size_t i = 0; i < n; ++i) d[i] = T(s[i]);
    } else {
        constexpr F top = F(std::numeric_limits<T>::max());
        for (std::size_t i = 0; i < n; ++i) {
            F v = s[i];
            v = v > F(0) ? v : F(0);
            v = v < F(1) ? v : F(1);
            d[i] = static_cast<T>(v * top + F(0.5));
        }
    }
}

// d[i] = sum over k of taps[k] * p[i + k * stride], k ascending: a 1-D filter along a row of `stride`
// interleaved channels (stride = channel count, so the neighbour of a value in the same channel is
// `stride` values away). `p` is the row padded by (nt / 2) pixels on each side, so p has n + (nt - 1) *
// stride values. Value i of the output needs no knowledge of its neighbours: it vectorises over i.
template <class F>
STB_INLINE void fir_h_row(const F* STB_RESTRICT p, F* STB_RESTRICT d, std::size_t n, const F* STB_RESTRICT taps, int nt,
                          std::size_t stride) {
    constexpr std::size_t block = fir_block_v<F>;
    std::size_t i = 0;
    for (; i + block <= n; i += block) {
        F acc[block] = {};
        for (int k = 0; k < nt; ++k) {
            const F t = taps[k];
            const F* s = p + i + std::size_t(k) * stride;
            for (std::size_t j = 0; j < block; ++j) acc[j] += t * s[j];
        }
        for (std::size_t j = 0; j < block; ++j) d[i + j] = acc[j];
    }
    for (; i < n; ++i) {  // the tail runs the same additions in the same order
        F acc = F(0);
        for (int k = 0; k < nt; ++k) acc += taps[k] * p[i + std::size_t(k) * stride];
        d[i] = acc;
    }
}

// d[i] = sum over k of taps[k] * rows[k][i], k ascending: the same filter across nt rows.
template <class F>
STB_INLINE void fir_v_row(const F* const* STB_RESTRICT rows, F* STB_RESTRICT d, std::size_t n, const F* STB_RESTRICT taps, int nt) {
    constexpr std::size_t block = fir_block_v<F>;
    std::size_t i = 0;
    for (; i + block <= n; i += block) {
        F acc[block] = {};
        for (int k = 0; k < nt; ++k) {
            const F t = taps[k];
            const F* s = rows[k] + i;
            for (std::size_t j = 0; j < block; ++j) acc[j] += t * s[j];
        }
        for (std::size_t j = 0; j < block; ++j) d[i + j] = acc[j];
    }
    for (; i < n; ++i) {
        F acc = F(0);
        for (int k = 0; k < nt; ++k) acc += taps[k] * rows[k][i];
        d[i] = acc;
    }
}

// acc[i] += a[i]
template <class F>
STB_INLINE void add_row(const F* STB_RESTRICT a, F* STB_RESTRICT acc, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) acc[i] += a[i];
}

// sqrt(dx * dx + dy * dy): the square root is correctly rounded in every backend.
template <class F>
STB_INLINE void magnitude_row(const F* STB_RESTRICT dx, const F* STB_RESTRICT dy, F* STB_RESTRICT out, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) out[i] = std::sqrt(dx[i] * dx[i] + dy[i] * dy[i]);
}

// One backend: the row kernels for F.
template <class F>
struct row_kernels {
    void (*fir_h)(const F*, F*, std::size_t, const F*, int, std::size_t);
    void (*fir_v)(const F* const*, F*, std::size_t, const F*, int);
    void (*add)(const F*, F*, std::size_t);
    void (*magnitude)(const F*, const F*, F*, std::size_t);
};

// One backend: the conversions between a pixel type T and F (T == F needs none).
template <class T, class F>
struct convert_kernels {
    void (*to)(const T*, F*, std::size_t);
    void (*from)(const F*, T*, std::size_t);
};

// The tables. row_math<F>() and convert_math<T, F>() give the ones for the backend the calling thread uses (stb::simd_name()).
// They exist for F = float and double and the pairs (uint8_t, float), (uint16_t, float) and (uint32_t, double).
template <class F>
const row_kernels<F>& row_math() noexcept;  // math_ops.cpp
template <class T, class F>
const convert_kernels<T, F>& convert_math() noexcept;  // math_ops.cpp
template <class F>
const row_kernels<F>& scalar_row_math() noexcept;  // math_scalar.cpp
template <class T, class F>
const convert_kernels<T, F>& scalar_convert_math() noexcept;  // math_scalar.cpp

// Builds a backend struct: the kernels above compiled with the attribute ATTR (the target of the instruction set; empty for the baseline).
// rows<F>() and convert<T, F>() are its tables.
#define STB_MATH_BACKEND(NAME, ATTR)                                                                                          \
    struct NAME {                                                                                                             \
        template <class F>                                                                                                    \
        ATTR static void fir_h(const F* p, F* d, std::size_t n, const F* t, int nt, std::size_t stride) {                     \
            ::stb::detail::fir_h_row<F>(p, d, n, t, nt, stride);                                                              \
        }                                                                                                                     \
        template <class F>                                                                                                    \
        ATTR static void fir_v(const F* const* rows, F* d, std::size_t n, const F* t, int nt) {                               \
            ::stb::detail::fir_v_row<F>(rows, d, n, t, nt);                                                                   \
        }                                                                                                                     \
        template <class F>                                                                                                    \
        ATTR static void add(const F* a, F* acc, std::size_t n) {                                                             \
            ::stb::detail::add_row<F>(a, acc, n);                                                                             \
        }                                                                                                                     \
        template <class F>                                                                                                    \
        ATTR static void magnitude(const F* dx, const F* dy, F* out, std::size_t n) {                                         \
            ::stb::detail::magnitude_row<F>(dx, dy, out, n);                                                                  \
        }                                                                                                                     \
        template <class T, class F>                                                                                           \
        ATTR static void to(const T* s, F* d, std::size_t n) {                                                                \
            ::stb::detail::to_compute_row<T, F>(s, d, n);                                                                     \
        }                                                                                                                     \
        template <class F, class T>                                                                                           \
        ATTR static void from(const F* s, T* d, std::size_t n) {                                                              \
            ::stb::detail::from_compute_row<F, T>(s, d, n);                                                                   \
        }                                                                                                                     \
        template <class F>                                                                                                    \
        static const ::stb::detail::row_kernels<F>& rows() noexcept {                                                         \
            static const ::stb::detail::row_kernels<F> k = {&fir_h<F>, &fir_v<F>, &add<F>, &magnitude<F>};                    \
            return k;                                                                                                         \
        }                                                                                                                     \
        template <class T, class F>                                                                                           \
        static const ::stb::detail::convert_kernels<T, F>& convert() noexcept {                                               \
            static const ::stb::detail::convert_kernels<T, F> k = {&to<T, F>, &from<F, T>};                                   \
            return k;                                                                                                         \
        }                                                                                                                     \
    };

}  // namespace detail
}  // namespace stb
