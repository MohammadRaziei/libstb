#pragma once

// Metrics: how far apart two pictures are. They work on every pixel type: the unsigned 8, 16 and 32 bits (mat8u, so image8u
// too, and mat<uint16_t>, mat<uint32_t>) and float and double (mat32f, which is image32f, and mat<double>); both pictures
// must have the same element type, size and number of channels, otherwise invalid_argument is thrown (so does an empty
// picture). Every channel counts, alpha included: this is arithmetic on the numbers, nothing here knows what a channel
// means (pass one channel at a time to look at a single one).
//
//   double e = stb::mae(a, b);        // mean absolute error, in levels of the type (0..255 for 8 bits), in value units for floats
//   double q = stb::psnr(a, b);       // dB; +infinity when the pictures are equal
//   double s = stb::ssim(a, b);       // 1 for equal pictures
//   auto   m = stb::ssim_map(a, b);   // the local values behind ssim(), (width - 10) x (height - 10)
//
// An unsigned level is read as level / max by ssim (and the peak of psnr is the max of the type: 255, 65535 or 4294967295);
// float and double are read as 0 to 1 (the peak of psnr is 1); a NaN makes the result NaN. On 8 bits the sums are exact
// integers; on every other type they are added in double in a fixed order, so the same call gives the same bits on every
// number of threads (stb::set_threads) and on every SIMD backend. ssim works in double and gives its map in
// traits::compute_t<T> (float up to 16 bits and for float, double for 32 bits and for double).

#include <type_traits>

#include "stb/export.hpp"
#include "stb/image.hpp"
#include "stb/mat.hpp"

namespace stb {

// ---- the work, for every pixel type (the functions below call these: they are not an API of their own)

namespace detail {
template <class T>
STB_API traits::if_pixel_value_t<T, double> mae_mat(const mat<T>& a, const mat<T>& b);
template <class T>
STB_API traits::if_pixel_value_t<T, double> mse_mat(const mat<T>& a, const mat<T>& b);
template <class T>
STB_API traits::if_pixel_value_t<T, double> psnr_mat(const mat<T>& a, const mat<T>& b);
template <class T>
STB_API traits::if_pixel_value_t<T, mat<traits::compute_t<T>>> ssim_map_mat(const mat<T>& a, const mat<T>& b);
template <class T>
STB_API traits::if_pixel_value_t<T, double> ssim_mat(const mat<T>& a, const mat<T>& b);
}  // namespace detail

// The mean of |a - b| over all the values.
template <class T>
traits::if_pixel_value_t<T, double> mae(const mat<T>& a, const mat<T>& b) {
    return detail::mae_mat<T>(a, b);
}

// The mean of (a - b)^2 over all the values.
template <class T>
traits::if_pixel_value_t<T, double> mse(const mat<T>& a, const mat<T>& b) {
    return detail::mse_mat<T>(a, b);
}

// 10 * log10(peak^2 / mse(a, b)) in decibels; peak is the largest level of an unsigned type (255 for 8 bits) and 1 for
// float and double. +infinity when mse is 0.
template <class T>
traits::if_pixel_value_t<T, double> psnr(const mat<T>& a, const mat<T>& b) {
    return detail::psnr_mat<T>(a, b);
}

// The structural similarity of Wang et al. (2004): a Gaussian window of 11 x 11 values with sigma 1.5, K1 = 0.01 and
// K2 = 0.03, as scikit-image's structural_similarity(gaussian_weights=True, use_sample_covariance=False) does. The
// map has one value per window that lies completely inside the picture, so it is (width - 10) x (height - 10) with
// the channels of the input; ssim() is its mean over all positions and channels. An unsigned level is read as
// level / max. Throws invalid_argument if the picture is smaller than 11 x 11.
template <class T>
traits::if_pixel_value_t<T, mat<traits::compute_t<T>>> ssim_map(const mat<T>& a, const mat<T>& b) {
    return detail::ssim_map_mat<T>(a, b);
}
template <class T>
traits::if_pixel_value_t<T, double> ssim(const mat<T>& a, const mat<T>& b) {
    return detail::ssim_mat<T>(a, b);
}

}  // namespace stb
