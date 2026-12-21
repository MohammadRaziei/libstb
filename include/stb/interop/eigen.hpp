#pragma once
// libstb <-> Eigen (ADR-0007). Optional: stb.h does not include it. A matrix is one channel, so only gray
// images cross: rows() is the height, cols() the width.
// ponytail: 8-bit gray only; for colour or float, add an Eigen::Tensor adapter over mat<T> when it is needed.
#include <cstdint>
#include <stdexcept>

#include <Eigen/Core>

#include "stb/image.hpp"

namespace stb::interop {

// image8u's layout: rows packed one after another.
using eigen_gray = Eigen::Matrix<std::uint8_t, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>;

namespace detail {
inline void check_gray(const image8u& img) {
    if (img.empty() || img.channels() != 1) throw std::invalid_argument("expected a non-empty gray image");
}
}  // namespace detail

// A copy of any 8-bit matrix or expression (column-major, row-major, a block).
template <class Derived>
image8u from_eigen(const Eigen::MatrixBase<Derived>& m) {
    if (m.size() == 0) throw std::invalid_argument("from_eigen needs a non-empty matrix");
    image8u out(static_cast<int>(m.cols()), static_cast<int>(m.rows()), pixel_format::gray);
    Eigen::Map<eigen_gray>(out.data(), m.rows(), m.cols()) = m;
    return out;
}

// A copy of a gray image.
inline eigen_gray to_eigen(const image8u& img) {
    detail::check_gray(img);
    return Eigen::Map<const eigen_gray>(img.data(), img.height(), img.width());
}

// A view of m: no copy. m must outlive the image and must not be resized.
inline image8u wrap_eigen(eigen_gray& m) {
    if (m.size() == 0) throw std::invalid_argument("wrap_eigen needs a non-empty matrix");
    return image8u::wrap(static_cast<int>(m.cols()), static_cast<int>(m.rows()), pixel_format::gray, m.data());
}

// A view of a gray image: no copy. img must outlive the returned map.
inline Eigen::Map<eigen_gray> view_eigen(image8u& img) {
    detail::check_gray(img);
    return Eigen::Map<eigen_gray>(img.data(), img.height(), img.width());
}

}  // namespace stb::interop
