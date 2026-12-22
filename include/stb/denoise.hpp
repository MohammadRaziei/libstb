#pragma once

// Denoising. bm3d() is the block-matching and 3-D filtering of Dabov et al. (2007), the "fast" profile: only the
// first (hard-threshold) stage, which gives most of the quality for about half the work; the Wiener stage is not
// there. It works on 8-bit data (mat8u, image8u), floats and every other pixel type, like the filters, and returns a
// new array of the same size and channels: an image8u for 8 bits, a mat<T> otherwise.
//
//   image8u noisy = ...;                                  // noise of standard deviation 25 (of 255)
//   image8u clean = stb::bm3d(noisy, 25.0f / 255.0f);
//
// The result is the same on every number of threads (stb::set_threads): the work is cut into fixed bands of rows and
// their sums are added in the same order.

#include <type_traits>

#include "stb/export.hpp"
#include "stb/filter.hpp"
#include "stb/image.hpp"
#include "stb/mat.hpp"

namespace stb {

namespace detail {
template <class T>
STB_API filter_out_t<T> bm3d_mat(const mat<T>& src, float sigma);
}

// Removes noise of standard deviation `sigma`, in units of the full range (0 to 1: 25 on 8 bits is 25 / 255, and a float
// image, whose white is 1, is read the same). Similar 8 x 8 blocks (searched in the 25 x 25 positions around every
// fourth block, at most 16 of them, those whose mean squared difference is under 3 sigma^2) are stacked, transformed (DCT of
// each block, Haar across the stack), cleared of coefficients under 2.7 sigma, and put back, each estimate weighted by
// 1 / (number of coefficients kept) and a Kaiser window; every pixel is the weighted mean of the estimates that cover it.
// A gray image (1 or 2 channels) or colour (3 or 4) is accepted; the alpha channel is copied. Colour is decorrelated by an
// orthonormal opponent transform, the blocks are matched on its first channel and the same stacks filter all three.
// Throws invalid_argument for a sigma that is not positive and finite, a picture smaller than 8 x 8, or more than 4
// channels; an empty input gives an empty result. sigma does not need to be exact: too small leaves noise, too large smooths
// texture. NaN is not handled (it spreads over the blocks that hold it). The arithmetic is done in float for every pixel type.
// ponytail: only the hard-threshold stage and fixed block size, step and window; the Wiener stage and a tuning struct
// are the next steps, if the benchmarks ask for them.
template <class M>
traits::if_pixel_mat_t<M, detail::filter_out_t<traits::mat_value_t<M>>> bm3d(const M& src, float sigma) {
    return detail::bm3d_mat<traits::mat_value_t<M>>(src, sigma);
}

}  // namespace stb
