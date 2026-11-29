#include "image/math_kernels.hpp"

// The numeric kernels compiled with the compiler's auto-vectorisation switched off (CMake gives this
// file -fno-tree-vectorize / -fno-vectorize, like kernels_scalar.cpp): the plain one-value-at-a-time
// reference, and the "scalar" backend. The tests compare every other backend with it.

namespace stb::detail {
namespace {

STB_MATH_BACKEND(scalar_backend, )

}  // namespace

template <class F>
const row_kernels<F>& scalar_row_math() noexcept {
    return scalar_backend::rows<F>();
}
template <class T, class F>
const convert_kernels<T, F>& scalar_convert_math() noexcept {
    return scalar_backend::convert<T, F>();
}

template const row_kernels<float>& scalar_row_math<float>() noexcept;
template const row_kernels<double>& scalar_row_math<double>() noexcept;
template const convert_kernels<std::uint8_t, float>& scalar_convert_math<std::uint8_t, float>() noexcept;
template const convert_kernels<std::uint16_t, float>& scalar_convert_math<std::uint16_t, float>() noexcept;
template const convert_kernels<std::uint32_t, double>& scalar_convert_math<std::uint32_t, double>() noexcept;

}  // namespace stb::detail
