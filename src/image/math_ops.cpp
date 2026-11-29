#include <algorithm>
#include <cstddef>

#include "image/math_kernels.hpp"
#include "stb/image.hpp"
#include "stb/parallel.hpp"

// The instruction-set builds of the numeric kernels (math_kernels.hpp), the choice between them, and
// the conversions between 8 bits and floats. Built with -ffp-contract=off (see CMakeLists.txt).

namespace stb {
namespace detail {
namespace {

// ---- the platform baseline: the compiler vectorises the loops for SSE2 / NEON
STB_MATH_BACKEND(vector_backend, )

#ifdef STB_HAVE_AVX2_DISPATCH
// ---- the same loops with the AVX2 target attribute (chosen at run time if the CPU has it)
STB_MATH_BACKEND(avx2_backend, STB_TARGET_AVX2)
#endif

// Floors of what one core does per value (ns), so that a doubtful case stays on one thread, see stb/parallel.hpp.
constexpr double convert_ns = 0.15;

}  // namespace

template <class F>
const row_kernels<F>& row_math() noexcept {
    const backend be = current_backend();
    if (be == backend::scalar) return scalar_row_math<F>();
#ifdef STB_HAVE_AVX2_DISPATCH
    if (be == backend::avx2) return avx2_backend::rows<F>();
#endif
    return vector_backend::rows<F>();
}

template <class T, class F>
const convert_kernels<T, F>& convert_math() noexcept {
    const backend be = current_backend();
    if (be == backend::scalar) return scalar_convert_math<T, F>();
#ifdef STB_HAVE_AVX2_DISPATCH
    if (be == backend::avx2) return avx2_backend::convert<T, F>();
#endif
    return vector_backend::convert<T, F>();
}

template const row_kernels<float>& row_math<float>() noexcept;
template const row_kernels<double>& row_math<double>() noexcept;
template const convert_kernels<std::uint8_t, float>& convert_math<std::uint8_t, float>() noexcept;
template const convert_kernels<std::uint16_t, float>& convert_math<std::uint16_t, float>() noexcept;
template const convert_kernels<std::uint32_t, double>& convert_math<std::uint32_t, double>() noexcept;

}  // namespace detail

template <>
mat32f cast<float, std::uint8_t>(const mat8u& src) {
    if (src.empty()) return mat32f();
    mat32f out(src.width(), src.height(), src.channels());
    const std::uint8_t* s = src.data();
    float* d = out.data();
    const detail::convert_kernels<std::uint8_t, float>& k = detail::convert_math<std::uint8_t, float>();  // the calling thread's backend, for the workers too
    utils::parallel_for(src.size(), detail::convert_ns,
                         [&](std::size_t b, std::size_t e) { k.to(s + b, d + b, e - b); });
    return out;
}

template <>
image8u cast<std::uint8_t, float>(const mat32f& src) {
    if (src.empty()) return image8u();
    image8u out(src.width(), src.height(), pixel_format_from_channels(src.channels()));
    const float* s = src.data();
    std::uint8_t* d = out.data();
    const detail::convert_kernels<std::uint8_t, float>& k = detail::convert_math<std::uint8_t, float>();
    utils::parallel_for(src.size(), detail::convert_ns,
                         [&](std::size_t b, std::size_t e) { k.from(s + b, d + b, e - b); });
    return out;
}

template <>
mat32f cast<float, float>(const mat32f& src) {
    return src.copy();
}

template <>
image8u cast<std::uint8_t, std::uint8_t>(const mat8u& src) {
    if (src.empty()) return image8u();
    image8u out(src.width(), src.height(), pixel_format_from_channels(src.channels()));
    std::copy(src.data(), src.data() + src.size(), out.data());
    return out;
}

}  // namespace stb
